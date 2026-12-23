#include <SFML/Graphics.hpp>

#include <deque>
#include <emscripten/emscripten.h>

namespace
{
    enum { KeyDown, MouseDown, MouseUp, MouseWheel, MouseMove };

    struct QueuedEvent
    {
        sf::Event event;
        bool      shift;
    };

    std::deque<QueuedEvent> g_events;
    bool                    g_shift = false;
}

EM_JS(void, sfml_create, (int width, int height), {
    const canvas = Module['canvas'];
    const ctx = canvas.getContext('2d');
    Module.sfml = { canvas, ctx, width, images: Module.sfml?.images ?? [] };

    const push = Module['_sfml_push_event'];
    // the page can be zoomed or the canvas scaled, so convert to window coordinates
    const mouse = (type, value, e) => {
        const box = canvas.getBoundingClientRect();
        push(type, value, (e.clientX - box.left) * width / box.width, (e.clientY - box.top) * height / box.height, e.shiftKey);
        e.preventDefault();
    };
    const button = e => e.button === 2 ? 1 : 0;

    canvas.addEventListener('pointerdown', e => {
        if (e.button !== 0 && e.button !== 2) { return; }
        canvas.focus();
        mouse(4, 0, e); // touch has no movement before the press
        mouse(1, button(e), e);
    });
    // on window, so that letting go outside the canvas ends a drag
    window.addEventListener('pointerup', e => push(2, button(e), 0, 0, e.shiftKey));
    canvas.addEventListener('pointermove', e => mouse(4, 0, e));
    // so that nothing stays highlighted. A touch leaves when it ends, but should keep showing what was touched.
    canvas.addEventListener('pointerleave', e => { if (e.pointerType === 'mouse' && !e.buttons) { push(4, 0, -10000, -10000, e.shiftKey); } });
    canvas.addEventListener('wheel', e => mouse(3, -Math.sign(e.deltaY), e), { passive: false });
    canvas.addEventListener('contextmenu', e => e.preventDefault());

    const keys = ({ Escape: 0, Tab: 1, Space: 2, Enter: 3, NumpadEnter: 3, Backquote: 5, ArrowUp: 6, ArrowDown: 7 });
    window.addEventListener('keydown', e => {
        if (e.ctrlKey || e.metaKey || e.altKey || e.target.closest?.('input, select, textarea, button, a')) { return; }
        const letter = /^[a-z]$/i.test(e.key) ? 8 + e.key.toUpperCase().charCodeAt(0) - 65 : undefined;
        const key = keys[e.code] ?? letter;
        if (key === undefined) { return; }
        e.preventDefault();
        // holding a key shouldn't buy a whole row of units or end several phases
        if (!e.repeat || key >= 6 && key <= 7) { push(0, key, 0, 0, e.shiftKey); }
    });
})

EM_JS(int, sfml_load_image, (const char * path), {
    Module.sfml ??= { images: [] };
    return Module.sfml.images.push({ path: UTF8ToString(path) }) - 1;
})

EM_JS(float, sfml_text_width, (const char * text, int size), {
    const ctx = Module.sfml.ctx;
    ctx.font = size + 'px Consolas, monospace';
    return ctx.measureText(UTF8ToString(text)).width;
})

EM_JS(void, sfml_clear, (const char * color), {
    const { canvas, ctx } = Module.sfml;
    const scale = window.devicePixelRatio || 1;
    const width = Math.round(canvas.clientWidth * scale), height = Math.round(canvas.clientHeight * scale);
    if (canvas.width !== width || canvas.height !== height) { canvas.width = width; canvas.height = height; }
    ctx.imageSmoothingQuality = 'high';
    ctx.save();
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    ctx.fillStyle = UTF8ToString(color);
    ctx.fillRect(0, 0, width, height);
    ctx.restore();
})

EM_JS(void, sfml_set_view, (float x, float y, float width), {
    const { canvas, ctx } = Module.sfml;
    const scale = canvas.width / width;
    ctx.setTransform(scale, 0, 0, scale, -x * scale, -y * scale);
})

EM_JS(void, sfml_draw_rect, (float x, float y, float width, float height, const char * color), {
    const ctx = Module.sfml.ctx;
    ctx.fillStyle = UTF8ToString(color);
    ctx.fillRect(x, y, width, height);
})

EM_JS(void, sfml_draw_image, (int id, float x, float y, float width, float height, float alpha), {
    const { ctx, images } = Module.sfml;
    const entry = images[id];
    if (!entry) { return; }
    if (!entry.image) {
        entry.image = new Image();
        entry.image.src = encodeURI(entry.path);
    }
    if (!entry.image.complete || !entry.image.naturalWidth) { return; }
    ctx.globalAlpha = alpha;
    ctx.drawImage(entry.image, x, y, width, height);
    ctx.globalAlpha = 1;
})

EM_JS(void, sfml_draw_text, (const char * text, float x, float y, int size, const char * color), {
    const ctx = Module.sfml.ctx;
    ctx.font = size + 'px Consolas, monospace';
    ctx.fillStyle = UTF8ToString(color);
    // SFML puts the first baseline one character size down, and Consolas lines are 1.17 sizes apart
    UTF8ToString(text).split('\n').forEach((line, i) => ctx.fillText(line, x, y + size * (1 + 1.17 * i)));
})

EM_JS(void, sfml_draw_line, (float x1, float y1, float x2, float y2, const char * color), {
    const ctx = Module.sfml.ctx;
    ctx.strokeStyle = UTF8ToString(color);
    ctx.lineWidth = 2;
    ctx.beginPath();
    ctx.moveTo(x1, y1);
    ctx.lineTo(x2, y2);
    ctx.stroke();
})

extern "C" EMSCRIPTEN_KEEPALIVE void sfml_push_event(int type, int value, int x, int y, bool shift)
{
    const sf::Vector2i position(x, y);
    const sf::Mouse::Button button = value == 1 ? sf::Mouse::Button::Right : sf::Mouse::Button::Left;

    switch (type)
    {
        case KeyDown:    g_events.push_back({ sf::Event::KeyPressed{ (sf::Keyboard::Key)value }, shift }); break;
        case MouseDown:  g_events.push_back({ sf::Event::MouseButtonPressed{ button, position }, shift }); break;
        case MouseUp:    g_events.push_back({ sf::Event::MouseButtonReleased{ button, position }, shift }); break;
        case MouseWheel: g_events.push_back({ sf::Event::MouseWheelScrolled{ (float)value, position }, shift }); break;
        case MouseMove:  g_events.push_back({ sf::Event::MouseMoved{ position }, shift }); break;
    }
}

namespace sf
{

static std::string css(const Color & c)
{
    return "rgba(" + std::to_string(c.r) + "," + std::to_string(c.g) + "," + std::to_string(c.b) + "," + std::to_string(c.a / 255.0) + ")";
}

bool Texture::loadFromFile(const std::string & path)
{
    m_id = sfml_load_image(path.c_str());
    return true;
}

bool Font::openFromFile(const std::string &)
{
    return true; // the page uses the visitor's own fonts, see sfml_draw_text
}

Vector2f Text::findCharacterPos(std::size_t index) const
{
    return m_position + Vector2f(sfml_text_width(m_string.substr(0, index).c_str(), m_size), 0);
}

bool Keyboard::isKeyPressed(Key key)
{
    // as it was at the last event returned by pollEvent
    return key == Key::LShift && g_shift;
}

void RenderWindow::create(VideoMode mode, const std::string &)
{
    m_size = mode.size;
    m_view = getDefaultView();
    sfml_create(m_size.x, m_size.y);
}

void RenderWindow::setView(const View & view)
{
    m_view = view;
    const Vector2f size = view.getSize();
    sfml_set_view(view.getCenter().x - size.x / 2, view.getCenter().y - size.y / 2, size.x);
}

std::optional<Event> RenderWindow::pollEvent()
{
    if (g_events.empty())
    {
        return std::nullopt;
    }

    const QueuedEvent queued = g_events.front();
    g_events.pop_front();
    g_shift = queued.shift;

    return queued.event;
}

void RenderWindow::clear(Color color)
{
    sfml_clear(css(color).c_str());
    setView(m_view); // resizing the canvas resets it
}

void RenderWindow::draw(const RectangleShape & rect)
{
    if (rect.m_texture)
    {
        // SFML also tints images, but the GUI only uses white and light grey, so transparency is enough
        sfml_draw_image(rect.m_texture->getID(), rect.m_position.x, rect.m_position.y, rect.m_size.x, rect.m_size.y, rect.m_color.a / 255.0f);
    }
    else
    {
        sfml_draw_rect(rect.m_position.x, rect.m_position.y, rect.m_size.x, rect.m_size.y, css(rect.m_color).c_str());
    }
}

void RenderWindow::draw(const Text & text)
{
    sfml_draw_text(text.m_string.c_str(), text.m_position.x, text.m_position.y, text.m_size, css(text.m_color).c_str());
}

void RenderWindow::draw(const VertexArray & lines)
{
    for (size_t i(1); i < lines.getVertexCount(); ++i)
    {
        sfml_draw_line(lines[i-1].position.x, lines[i-1].position.y, lines[i].position.x, lines[i].position.y, css(lines[i].color).c_str());
    }
}

}
