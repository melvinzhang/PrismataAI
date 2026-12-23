#pragma once

// The part of SFML 3 that source/gui uses, drawing to an HTML canvas.
// This lets the desktop GUI compile unchanged for the web.

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace sf
{

template <class T>
struct Vector2
{
    T x = 0;
    T y = 0;

    constexpr Vector2() { }
    constexpr Vector2(T xIn, T yIn) : x(xIn), y(yIn) { }

    template <class U>
    constexpr explicit Vector2(const Vector2<U> & v) : x((T)v.x), y((T)v.y) { }

    constexpr Vector2 operator + (const Vector2 & rhs) const { return { (T)(x + rhs.x), (T)(y + rhs.y) }; }
    constexpr Vector2 operator - (const Vector2 & rhs) const { return { (T)(x - rhs.x), (T)(y - rhs.y) }; }
    constexpr bool operator == (const Vector2 & rhs) const { return x == rhs.x && y == rhs.y; }
    constexpr bool operator != (const Vector2 & rhs) const { return !(*this == rhs); }
};

using Vector2f = Vector2<float>;
using Vector2i = Vector2<int>;
using Vector2u = Vector2<unsigned int>;

struct Color
{
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;

    constexpr Color() { }
    constexpr Color(uint8_t rIn, uint8_t gIn, uint8_t bIn, uint8_t aIn = 255) : r(rIn), g(gIn), b(bIn), a(aIn) { }

    static const Color Black;
    static const Color White;
    static const Color Red;
    static const Color Green;
    static const Color Yellow;
};

inline constexpr Color Color::Black(0, 0, 0);
inline constexpr Color Color::White(255, 255, 255);
inline constexpr Color Color::Red(255, 0, 0);
inline constexpr Color Color::Green(0, 255, 0);
inline constexpr Color Color::Yellow(255, 255, 0);

struct FloatRect
{
    Vector2f position;
    Vector2f size;

    FloatRect(Vector2f p, Vector2f s) : position(p), size(s) { }
};

class View
{
    Vector2f m_center;
    Vector2f m_size;

public:

    View() { }
    explicit View(const FloatRect & r) : m_center(r.position.x + r.size.x / 2, r.position.y + r.size.y / 2), m_size(r.size) { }

    Vector2f getCenter() const { return m_center; }
    Vector2f getSize() const   { return m_size; }
};

// the image is fetched the first time it is drawn
class Texture
{
    int m_id = -1;

public:

    bool loadFromFile(const std::string & path);
    void setSmooth(bool) { }
    int  getID() const { return m_id; }
};

class Font
{
public:
    bool openFromFile(const std::string & path);
};

class RectangleShape
{
    friend class RenderWindow;

    Vector2f        m_position;
    Vector2f        m_size;
    Color           m_color   = Color::White;
    const Texture * m_texture = nullptr;

public:

    void setPosition(Vector2f position)      { m_position = position; }
    void setSize(Vector2f size)              { m_size = size; }
    void setFillColor(Color color)           { m_color = color; }
    void setTexture(const Texture * texture) { m_texture = texture; }
};

class Text
{
    friend class RenderWindow;

    std::string  m_string;
    Vector2f     m_position;
    Color        m_color = Color::White;
    unsigned int m_size  = 30;

public:

    explicit Text(const Font &) { }

    void setString(const std::string & string) { m_string = string; }
    void setPosition(Vector2f position)        { m_position = position; }
    void setFillColor(Color color)             { m_color = color; }
    void setCharacterSize(unsigned int size)   { m_size = size; }
    unsigned int getCharacterSize() const      { return m_size; }
    // only for text on one line
    Vector2f findCharacterPos(std::size_t index) const;
};

struct Vertex
{
    Vector2f position;
    Color    color = Color::White;
};

enum class PrimitiveType { LineStrip };

class VertexArray
{
    std::vector<Vertex> m_vertices;

public:

    VertexArray(PrimitiveType, size_t count) : m_vertices(count) { }

    Vertex &       operator [] (size_t i)       { return m_vertices[i]; }
    const Vertex & operator [] (size_t i) const { return m_vertices[i]; }
    size_t         getVertexCount() const       { return m_vertices.size(); }
};

namespace Keyboard
{
    // sfml.cpp relies on this order
    enum class Key
    {
        Escape, Tab, Space, Enter, LShift, Grave, Up, Down,
        A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z
    };

    // only works for LShift
    bool isKeyPressed(Key key);
}

namespace Mouse
{
    enum class Button { Left, Right };
}

class Event
{
public:

    struct Closed              { };
    struct KeyPressed          { Keyboard::Key code; };
    struct MouseButtonPressed  { Mouse::Button button; Vector2i position; };
    struct MouseButtonReleased { Mouse::Button button; Vector2i position; };
    struct MouseWheelScrolled  { float delta; Vector2i position; };
    struct MouseMoved          { Vector2i position; };

private:

    std::variant<Closed, KeyPressed, MouseButtonPressed, MouseButtonReleased, MouseWheelScrolled, MouseMoved> m_data;

public:

    template <class T>
    Event(const T & data) : m_data(data) { }

    template <class T> bool      is() const    { return std::holds_alternative<T>(m_data); }
    template <class T> const T * getIf() const { return std::get_if<T>(&m_data); }
};

struct VideoMode
{
    Vector2u size;

    explicit VideoMode(Vector2u s) : size(s) { }
};

// Draws to Module.canvas. The canvas can be any size on the page: everything is scaled to fit it.
class RenderWindow
{
    Vector2u m_size;
    View     m_view;

public:

    void create(VideoMode mode, const std::string & title);
    void setFramerateLimit(unsigned int) { }
    bool isOpen() const { return m_size.x > 0; }

    Vector2u     getSize() const { return m_size; }
    const View & getView() const { return m_view; }
    View         getDefaultView() const { return View(FloatRect({ 0, 0 }, Vector2f(m_size))); }
    void         setView(const View & view);

    std::optional<Event> pollEvent();

    void clear(Color color = Color::Black);
    void draw(const RectangleShape & rect);
    void draw(const Text & text);
    void draw(const VertexArray & lines);
    void display() { }
};

}
