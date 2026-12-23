#include "GUITools.h"
#include "Assets.h"
#include "Action.h"

#include <algorithm>
#include <functional>
#include <sstream>

namespace Prismata
{
namespace GUITools
{
    void DrawRect(sf::Vector2f tl, sf::Vector2f size, sf::Color color, sf::RenderWindow * window)
    {
        sf::RectangleShape rect;
        rect.setPosition(tl);
        rect.setSize(size);
        rect.setFillColor(color);
        window->draw(rect);
    }

    void DrawTexturedRect(sf::Vector2f tl, sf::Vector2f size, const std::string & tex, sf::Color color, sf::RenderWindow * window)
    {
        // there are only number textures up to 20 and charge textures up to 3
        if (!Assets::Instance().hasTexture(tex))
        {
            if (tex.find("TexStatusCharge") == 0)
            {
                DrawTexturedRect(tl, size, "TexStatusCharge3", color, window);
            }
            else
            {
                DrawString(tl, tex, color, window, (int)(size.y * 0.8f));
            }

            return;
        }

        sf::RectangleShape rect;
        rect.setPosition(tl);
        rect.setSize(size);
        rect.setTexture(&Assets::Instance().getTexture(tex));
        rect.setFillColor(color);
        window->draw(rect);
    }

    void DrawString(sf::Vector2f p, const std::string & str, sf::Color color, sf::RenderWindow * window, int size)
    {
        sf::Text text(Assets::Instance().getFont("Consolas"));
        text.setString(str);
        text.setCharacterSize(size);
        text.setFillColor(color);
        text.setPosition(p);
        window->draw(text);
    }

    float TextWidth(const std::string & str, int size)
    {
        sf::Text text(Assets::Instance().getFont("Consolas"));
        text.setString(str);
        text.setCharacterSize(size);
        return text.findCharacterPos(str.size()).x;
    }

    void DrawIconAndText(const sf::Vector2f & tl, const sf::Vector2f & size, const std::string & tex1, const std::string & tex2, sf::Color color, sf::RenderWindow * window)
    {
        sf::Vector2f statusNumPos = tl + sf::Vector2f(-size.x*0.15, size.y*0.4);
        DrawTexturedRect(tl, size, tex1, color, window);
        DrawTexturedRect(statusNumPos, sf::Vector2f(size.x*0.65, size.y*0.65), tex2, color, window); 
    }

    void DrawLine(const sf::Vector2f & p1, const sf::Vector2f & p2, sf::Color color, sf::RenderWindow * window)
    {
        sf::VertexArray lines(sf::PrimitiveType::LineStrip, 2);
        lines[0].position = p1; lines[0].color = color;
        lines[1].position = p2; lines[1].color = color;
        window->draw(lines);
    }

    void DrawMana(const Resources & resource, const sf::Vector2f & origin, const sf::Vector2f & iconSize, const sf::Vector2f & numberSize, const sf::Vector2f & buffer, bool drawZeros, sf::RenderWindow * window)
    {
        sf::Vector2f diffSize((iconSize.x - numberSize.x) / 3, (iconSize.y - numberSize.y) / 3);

        int iconNum = 0;
        sf::Color white(255, 255, 255, 255);
        
        sf::Vector2f iconDiff(0, 0);

        static std::vector<std::string> ManaStrings = { "TexGold", "TexEnergy", "TexBlue", "TexRed", "TexGreen", "TexAttack" };
        for (size_t m(0); m < Resources::NumTypes; ++m)
        {
            if (drawZeros || (!drawZeros && resource.amountOf(m) > 0))
            {
                DrawTexturedRect(origin + iconDiff, iconSize, ManaStrings[m], white, window); 
                DrawTexturedRect(origin + iconDiff + diffSize + sf::Vector2f(12, 12), numberSize + diffSize, std::to_string(resource.amountOf(m)), white, window); 
                iconDiff = iconDiff + sf::Vector2f(iconSize.x + buffer.x, 0);
            }
        }
    }

    void DrawBuyCost(const CardType cardType, const sf::Vector2f & origin, const sf::Vector2f & iconSize, const sf::Vector2f & numberSize, const sf::Vector2f & buffer, bool drawZeros, sf::RenderWindow * window)
    {
        sf::Vector2f diffSize((iconSize.x - numberSize.x) / 2, (iconSize.y - numberSize.y) / 2);
        Resources cost = cardType.getBuyCost();

        int iconNum = 0;
        sf::Color white(255, 255, 255, 255);
        int resourceTextureOffset = 221;
        int numberTextureOffset = 200;

        sf::Vector2f iconDiff(0, 0);

        static std::vector<std::string> ManaStrings = { "TexGold", "TexEnergy", "TexBlue", "TexRed", "TexGreen", "TexAttack" };
        for (size_t m(0); m < Resources::NumTypes; ++m)
        {
            if (drawZeros || (!drawZeros && cost.amountOf(m) > 0))
            {
                GUITools::DrawTexturedRect(origin + iconDiff, iconSize, ManaStrings[m], white, window); 
                GUITools::DrawTexturedRect(origin + iconDiff + diffSize, numberSize + diffSize, std::to_string((cost.amountOf(m))), white, window); 
                iconDiff = iconDiff + sf::Vector2f(iconSize.x + buffer.x, 0);
            }
        }

        for (size_t i(0); i<cardType.getBuySac().size(); ++i)
        {
            CardType sacType = cardType.getBuySac()[i].getType();
            GUITools::DrawIconAndText(origin + iconDiff, iconSize, sacType.getUIName(), std::to_string(cardType.getBuySac()[i].getMultiple()), white, window); 
            iconDiff = iconDiff + sf::Vector2f(iconSize.x + buffer.x, 0);
        }
    }

    namespace
    {
        const sf::Color TextWhite(235, 235, 235);
        const sf::Color TextDim(150, 155, 165);
        const sf::Color TextKeyword(240, 200, 80);  // properties such as Fragile
        const sf::Color TextTrigger(80, 220, 130);  // when an effect happens, such as Click
        const sf::Color TextUnit(175, 165, 240);    // names of units
        const sf::Color TextStatus(120, 200, 255);  // what is happening to this card now

        const int   InfoFontSize   = 14;
        const float InfoLineHeight = 22;
        const float InfoLineGap    = 5;  // between one rule and the next
        const float InfoIconSize   = 24;

        const std::vector<std::string> ResourceTextures = { "TexGold", "TexEnergy", "TexBlue", "TexRed", "TexGreen", "TexAttack" };

        // the shields are drawn in the corner of an image that covers a whole card
        void DrawShield(const sf::Vector2f & pos, float size, const std::string & texture, sf::RenderWindow * window)
        {
            const float scale = size / 40.0f;
            DrawTexturedRect(pos - sf::Vector2f(0 * scale, 1 * scale), sf::Vector2f(148 * scale, 148 * scale), texture, sf::Color::White, window);
        }

        // an icon with an optional number over its bottom right corner
        void DrawNumberedIcon(const sf::Vector2f & pos, float size, const std::string & texture, int number, sf::RenderWindow * window)
        {
            if (texture.find("Shield") != std::string::npos) { DrawShield(pos, size, texture, window); }
            else { DrawTexturedRect(pos, sf::Vector2f(size, size), texture, sf::Color::White, window); }

            if (number < 0) { return; }
            // the number images are 36 high and 29 wide for each digit
            const float height = size * 0.68f;
            const float width  = height * 29 / 36 * (number < 10 ? 1 : 2);
            const float right  = number < 10 ? size * 1.08f : size * 1.2f;
            // the number on a coin is in the middle
            const sf::Vector2f corner = texture == "TexGold" ? sf::Vector2f((size + width)/2, (size + height)/2) : sf::Vector2f(right, size * 1.05f);
            DrawTexturedRect(pos + corner - sf::Vector2f(width, height), sf::Vector2f(width, height), std::to_string(number), sf::Color::White, window);
        }

        struct InfoIcon
        {
            std::string texture;
            int         number; // -1 for none
        };

        // gold and attack have a number, and the others are repeated
        std::vector<InfoIcon> GetIcons(const Resources & resources)
        {
            std::vector<InfoIcon> icons;
            for (size_t r(0); r < Resources::NumTypes; ++r)
            {
                const int amount = resources.amountOf(r);
                if (amount == 0) { continue; }
                if (r == Resources::Gold || r == Resources::Attack || amount > 5) { icons.push_back({ ResourceTextures[r], amount }); }
                else { icons.insert(icons.end(), amount, { ResourceTextures[r], -1 }); }
            }
            return icons;
        }

        // a word, or an icon if it has a texture
        struct InfoToken
        {
            std::string text;
            sf::Color   color;
            InfoIcon    icon;
            bool        joined; // no space before it

            bool  isIcon() const { return !icon.texture.empty(); }
            float width() const  { return isIcon() ? InfoIconSize : TextWidth(text, InfoFontSize); }
            float space() const  { return joined ? 0 : TextWidth(" ", InfoFontSize) * 0.8f; }
        };

        // text with colours and icons, which wraps between words
        class InfoText
        {
            std::vector<InfoToken> m_tokens;

        public:

            InfoText & text(const std::string & words, sf::Color color = TextWhite)
            {
                std::stringstream ss(words);
                std::string word;
                while (ss >> word) { m_tokens.push_back({ word, color, { "", -1 }, false }); }
                return *this;
            }

            InfoText & icon(const std::string & texture, int number = -1)
            {
                m_tokens.push_back({ "", sf::Color::White, { texture, number }, false });
                return *this;
            }

            InfoText & icons(const Resources & resources)
            {
                bool joined = false;
                for (const InfoIcon & i : GetIcons(resources))
                {
                    m_tokens.push_back({ "", sf::Color::White, i, joined });
                    joined = true;
                }
                return *this;
            }

            // returns the size. Only measures if there is no window.
            sf::Vector2f draw(const sf::Vector2f & pos, float maxWidth, sf::RenderWindow * window) const
            {
                float x = 0;
                float y = 0;
                float width = 0;
                for (const InfoToken & token : m_tokens)
                {
                    if (x > 0) { x += token.space(); }
                    if (x > 0 && x + token.width() > maxWidth)
                    {
                        x = 0;
                        y += InfoLineHeight;
                    }

                    const sf::Vector2f p = pos + sf::Vector2f(x, y);
                    if (window && token.isIcon())
                    {
                        DrawNumberedIcon(p - sf::Vector2f(0, 1), InfoIconSize - 1, token.icon.texture, token.icon.number, window);
                    }
                    else if (window)
                    {
                        DrawString(p + sf::Vector2f(1, 4), token.text, sf::Color::Black, window, InfoFontSize);
                        DrawString(p + sf::Vector2f(0, 3), token.text, token.color, window, InfoFontSize);
                    }

                    x += token.width();
                    width = std::max(width, x);
                }

                return sf::Vector2f(width, y + InfoLineHeight);
            }
        };

        typedef std::vector<InfoText> InfoSection;

        std::string Count(int n, const std::string & singular)
        {
            return std::to_string(n) + " " + singular + (n == 1 ? "" : "s");
        }

        std::string Times(int n)
        {
            return n == 1 ? "once" : n == 2 ? "twice" : std::to_string(n) + " times";
        }

        // such as "a Drone" or "3 prompt Drones"
        void AddUnits(InfoText & info, int n, const CardType type, const std::string & adjective = "")
        {
            std::string name = type.getUIName();
            const std::string & next = adjective.empty() ? name : adjective;
            const bool vowel = std::string("AEIOU").find(next[0]) != std::string::npos;
            info.text(n == 1 ? (vowel ? "an" : "a") : std::to_string(n)).text(adjective);
            if (n != 1) { name += name.back() == 's' || name.back() == 'x' ? "es" : "s"; }
            info.text(name, TextUnit);
        }

        void AddSacrifices(InfoText & info, const std::vector<SacDescription> & sacrifices)
        {
            for (size_t i(0); i < sacrifices.size(); ++i)
            {
                if (i > 0) { info.text("and"); }
                AddUnits(info, sacrifices[i].getMultiple(), sacrifices[i].getType());
            }
        }

        void AddList(InfoText & info, const std::vector<std::function<void()>> & parts)
        {
            for (size_t i(0); i < parts.size(); ++i)
            {
                if (i > 0) { info.text("and"); }
                parts[i]();
            }
        }

        void AddCondition(InfoText & info, const Condition & condition)
        {
            info.text(condition.isNotBlocking() ? "a non-blocking enemy" : "an enemy");
            if (condition.isTech())             { info.text("Animus, Blastforge or Conduit", TextUnit); }
            else if (condition.hasCardType())   { info.text(condition.getType().getUIName(), TextUnit); }
            else                                { info.text("unit"); }
            if (condition.hasHealthCondition()) { info.text("with " + std::to_string((int)condition.getHealthAtMost()) + " or less health"); }
        }

        // describes what a script costs and does, such as "Click: pay 1 energy to gain 1 gold"
        InfoText DescribeScript(const std::string & trigger, const CardType type, const Script & script, int scriptType)
        {
            InfoText info;
            info.text(trigger, TextTrigger);

            const ScriptEffect & effect = script.getEffect();
            const bool isAbility = scriptType == ScriptTypes::AbilityScript;
            std::vector<std::function<void()>> costs, effects;

            if (script.hasManaCost()) { costs.push_back([&]() { info.text("pay").icons(script.getManaCost()); }); }
            if (isAbility && type.getHealthUsed() > 0)
            {
                costs.push_back([&]() { info.text("pay").icon("TexStatusHP", type.getHealthUsed()); });
            }
            if (script.hasSacCost()) { costs.push_back([&]() { info.text("consume"); AddSacrifices(info, script.getSacCost()); }); }
            // every spell is used up when it is bought, which has its own line
            if (script.isSelfSac() && !type.isSpell()) { costs.push_back([&]() { info.text("sacrifice").text(type.getUIName(), TextUnit); }); }

            if (!effect.getReceive().empty()) { effects.push_back([&]() { info.text("gain").icons(effect.getReceive()); }); }
            if (script.hasResonate())
            {
                effects.push_back([&]()
                {
                    info.text("gain").icons(script.getResonateEffect().getReceive());
                    info.text("for each").text(script.getResonateEffect().getResonateType().getUIName(), TextUnit).text("you have ready");
                });
            }
            if (scriptType == ScriptTypes::BeginTurnScript && type.getHealthGained() > 0)
            {
                effects.push_back([&]()
                {
                    info.text("restore").icon("TexStatusHP", type.getHealthGained());
                    info.text("(up to a maximum of " + std::to_string((int)type.getHealthMax()) + ")");
                });
            }
            for (const CreateDescription & create : effect.getCreate())
            {
                effects.push_back([&]()
                {
                    info.text("construct");
                    AddUnits(info, create.getMultiple(), create.getType(), create.getBuildTime() == 0 ? "prompt" : "");
                    if (create.getBuildTime() > 1) { info.text("with").icon("TexClock", create.getBuildTime()); }
                    if (create.getLifespan() > 0)  { info.text(create.getBuildTime() > 1 ? "and" : "with").icon("TexStatusDoom", create.getLifespan()); }
                    if (!create.getOwn())          { info.text("for your opponent"); }
                });
            }
            if (!effect.getGive().empty()) { effects.push_back([&]() { info.text("give your opponent").icons(effect.getGive()); }); }
            for (const DestroyDescription & destroy : effect.getDestroy())
            {
                effects.push_back([&]()
                {
                    info.text("destroy");
                    if (destroy.getMultiple() > 1) { info.text(std::to_string((int)destroy.getMultiple()) + " times:"); }
                    if (destroy.getCondition().isNotBlocking()) { info.text("a non-blocking"); }
                    info.text(destroy.getOwn() ? "friendly" : "enemy").text(destroy.getType().getUIName(), TextUnit);
                });
            }
            if (isAbility && type.hasTargetAbility() && type.getTargetAbilityType() == ActionTypes::SNIPE)
            {
                effects.push_back([&]() { info.text("destroy"); AddCondition(info, type.getTargetAbilityCondition()); });
            }
            if (isAbility && type.hasTargetAbility() && type.getTargetAbilityType() == ActionTypes::CHILL)
            {
                effects.push_back([&]()
                {
                    const std::string amount = std::to_string((int)type.getTargetAbilityAmount());
                    info.icon("TexStatusTap", type.getTargetAbilityAmount()).text("(Chill " + amount + ":", TextKeyword);
                    info.text("add " + amount).text("Chill", TextKeyword).text("to target until next turn. Units can't block if their");
                    info.text("Chill", TextKeyword).text("equals or exceeds their health)");
                });
            }

            if (script.getDelay() > 0)
            {
                effects.push_back([&]()
                {
                    const std::string delay = std::to_string((int)script.getDelay());
                    info.icon("TexStatusDelay", script.getDelay()).text("(Exhaust " + delay + ":", TextKeyword);
                    info.text("cannot do anything until " + delay + " turns later)");
                });
            }

            AddList(info, costs);
            if (!costs.empty() && !effects.empty()) { info.text("to"); }
            AddList(info, effects);

            return info;
        }

        InfoSection DescribeProperties(const CardType type)
        {
            InfoSection lines;

            if (type.usesBuySac())
            {
                lines.push_back(InfoText().text("Additional cost:", TextTrigger).text("consume"));
                AddSacrifices(lines.back(), type.getBuySac());
            }
            if (type.isPromptBlocker())
            {
                lines.push_back(InfoText().icon("TexStatusGoldShield").text("Prompt:", TextKeyword).text("blocks immediately"));
            }
            if (type.getConstructionTime() > 1)
            {
                const int turns = type.getConstructionTime();
                lines.push_back(InfoText().icon("TexClock", turns).text("Buildtime", TextKeyword).text("of " + Count(turns, "turn")));
            }
            if (type.getLifespan() > 0)
            {
                const int turns = type.getLifespan();
                lines.push_back(InfoText().icon("TexStatusDoom", turns).text("Lifespan " + std::to_string(turns) + ":", TextKeyword).text("dies after " + Count(turns, "turn")));
            }
            if (type.isFrontline())
            {
                lines.push_back(InfoText().icon("TexStatusUndefendable").text("Frontline:", TextKeyword).text("can be attacked directly"));
            }
            if (type.isFragile())
            {
                lines.push_back(InfoText().icon("TexStatusHP").text("Fragile:", TextKeyword).text("can be damaged"));
            }
            if (type.usesCharges())
            {
                const int uses = type.getStartingCharge() / type.getChargeUsed();
                lines.push_back(InfoText().icon("TexStatusCharge3", uses).text("Stamina " + std::to_string(uses) + ":", TextKeyword).text("only clickable " + Times(uses)));
            }

            return lines;
        }

        InfoSection DescribeActions(const CardType type)
        {
            InfoSection lines;
            const bool clickable = type.hasAbility() || type.hasTargetAbility();

            if (type.getBuyScript().getEffect().hasEffect())
            {
                lines.push_back(DescribeScript(type.isSpell() ? "Effect:" : "When bought:", type, type.getBuyScript(), ScriptTypes::BuyScript));
            }
            if (type.hasBeginOwnTurnScript() || type.getHealthGained() > 0)
            {
                lines.push_back(DescribeScript("Start of turn:", type, type.getBeginOwnTurnScript(), ScriptTypes::BeginTurnScript));
            }
            if (clickable)
            {
                lines.push_back(DescribeScript("Click:", type, type.getAbilityScript(), ScriptTypes::AbilityScript));
            }
            // the engine has no rules for the other units that have a description
            else if (!type.getDescription().empty())
            {
                lines.push_back(InfoText().text(type.getDescription()).text("(Not implemented)", TextDim));
            }

            return lines;
        }

        // what is different about this card from a new one
        InfoSection DescribeStatus(const Card & card)
        {
            InfoSection lines;
            const CardType type = card.getType();

            if (card.isDead())
            {
                lines.push_back(InfoText().text("Destroyed this turn", TextStatus));
                return lines;
            }
            if (card.isUnderConstruction())
            {
                lines.push_back(InfoText().icon("TexClock").text("Ready in " + Count(card.getConstructionTime(), "turn"), TextStatus));
            }
            if (card.isDelayed())
            {
                lines.push_back(InfoText().icon("TexStatusDelay").text("Exhausted for " + Count(card.getCurrentDelay(), "more turn"), TextStatus));
            }
            if (card.currentChill() > 0)
            {
                const std::string chill = std::to_string((int)card.currentChill()) + " chill";
                lines.push_back(InfoText().icon("TexStatusTap").text(card.isFrozen() ? "Frozen by " + chill + ": can't block" : "Has " + chill, TextStatus));
            }
            if (type.usesCharges())
            {
                lines.push_back(InfoText().icon("TexStatusCharge1").text(Count(card.getCurrentCharges() / type.getChargeUsed(), "click") + " left", TextStatus));
            }
            if (card.getCurrentLifespan() > 0)
            {
                lines.push_back(InfoText().icon("TexStatusDoom").text(Count(card.getCurrentLifespan(), "turn") + " to live", TextStatus));
            }

            return lines;
        }

        // from one colour at the top to another at the bottom
        void DrawGradient(const sf::Vector2f & pos, const sf::Vector2f & size, sf::Color top, sf::Color bottom, sf::RenderWindow * window)
        {
            const int steps = 24;
            const auto mix = [](int a, int b, int i) { return (uint8_t)(a + (b - a) * i / (steps - 1)); };
            for (int i(0); i < steps; ++i)
            {
                // each step reaches the bottom, so that there are no gaps between them when the board is scaled
                const float y = size.y * i / steps;
                DrawRect(pos + sf::Vector2f(0, y), sf::Vector2f(size.x, size.y - y), sf::Color(mix(top.r, bottom.r, i), mix(top.g, bottom.g, i), mix(top.b, bottom.b, i)), window);
            }
        }

        // the blue plates over the edges of the frame
        void DrawBadge(const sf::Vector2f & pos, const sf::Vector2f & size, sf::Color top, sf::Color bottom, sf::RenderWindow * window)
        {
            DrawRect(pos - sf::Vector2f(2, 2), size + sf::Vector2f(4, 5), sf::Color::Black, window);
            DrawRect(pos, size, sf::Color(150, 215, 240), window);
            DrawGradient(pos + sf::Vector2f(1, 2), size - sf::Vector2f(2, 3), top, bottom, window);
            DrawRect(pos + sf::Vector2f(0, size.y - 2), sf::Vector2f(size.x, 2), sf::Color(50, 45, 120), window);
        }

        // a panel with a metal frame around it
        void DrawFramedPanel(const sf::Vector2f & pos, const sf::Vector2f & size, sf::RenderWindow * window)
        {
            const auto inset = [&](float n) { return sf::Vector2f(n, n); };
            DrawRect(pos, size, sf::Color(30, 72, 80), window);
            DrawGradient(pos + inset(1), size - inset(2), sf::Color(130, 185, 180), sf::Color(75, 125, 150), window);
            DrawGradient(pos + inset(3), size - inset(6), sf::Color(62, 118, 122), sf::Color(48, 82, 105), window);
            DrawRect(pos + inset(5), size - inset(10), sf::Color(8, 12, 16), window);
            DrawRect(pos + inset(7), size - inset(14), sf::Color(98, 104, 106), window);
            DrawGradient(pos + inset(8), size - inset(16), sf::Color(50, 53, 58), sf::Color(31, 26, 36), window);
        }
    }

    // laid out like the unit cards of the original game
    void DrawMouseOverPane(const CardType type, const sf::Vector2f & anchor, const sf::Vector2f & anchorSize, const Card * card, sf::RenderWindow * window)
    {
        const float width       = 566;
        const float minHeight   = 271;
        const float gap         = 8;   // from the card the mouse is over
        const float frameTop    = 22;  // the badges stick out of the frame by this much
        const float frameSide   = 10;
        const float frameBottom = 18;
        const float artWidth    = 226; // the left panel, including its frame
        const float frameRight  = 24;
        const float textMargin  = 18;
        const float sectionGap  = 13;
        const float textTop     = 46;  // below the badges
        const float textBottom  = 52;  // above the health badge

        const float textX     = frameSide + artWidth + textMargin;
        const float textWidth = width - frameRight - textMargin - textX;

        std::vector<InfoSection> sections = { DescribeProperties(type), DescribeActions(type) };
        if (card) { sections.push_back(DescribeStatus(*card)); }

        sf::Vector2f textSize(0, 0);
        for (const InfoSection & section : sections)
        {
            if (section.empty()) { continue; }
            if (textSize.y > 0) { textSize.y += sectionGap; }
            for (const InfoText & line : section)
            {
                const sf::Vector2f size = line.draw({ 0, 0 }, textWidth, nullptr);
                textSize = sf::Vector2f(std::max(textSize.x, size.x), textSize.y + size.y + InfoLineGap);
            }
        }

        const float height = std::max(minHeight, textTop + textSize.y + textBottom);

        // beside the card, on whichever side has room, and inside the visible part of the board
        const sf::Vector2f viewSize = window->getView().getSize();
        const sf::Vector2f viewPos  = window->getView().getCenter() - sf::Vector2f(viewSize.x/2, viewSize.y/2);
        sf::Vector2f pos(anchor.x + anchorSize.x + gap, anchor.y);
        if (pos.x + width > viewPos.x + viewSize.x) { pos.x = anchor.x - gap - width; }
        pos.y = std::max(viewPos.y, std::min(pos.y, viewPos.y + viewSize.y - height));

        // the two panels share the frame between them
        const float frameHeight = height - frameTop - frameBottom;
        const sf::Vector2f artPos = pos + sf::Vector2f(frameSide, frameTop);
        DrawRect(pos, sf::Vector2f(width, height), sf::Color(0, 0, 0, 235), window);
        DrawFramedPanel(artPos + sf::Vector2f(artWidth - 5, 0), sf::Vector2f(width - frameSide - frameRight - artWidth + 5, frameHeight), window);
        DrawFramedPanel(artPos, sf::Vector2f(artWidth, frameHeight), window);
        const float artSize = artWidth - 16;
        DrawTexturedRect(artPos + sf::Vector2f(8, frameHeight - 8 - artSize), sf::Vector2f(artSize, artSize), type.getUIName(), sf::Color::White, window);

        // in the middle of the right panel, with lines between the sections
        const float textLeft = textX + (textWidth - textSize.x) / 2;
        float y = std::max(textTop, frameTop + (frameHeight - textSize.y) / 2);
        if (y + textSize.y > height - textBottom) { y = height - textBottom - textSize.y; }
        bool first = true;
        for (const InfoSection & section : sections)
        {
            if (section.empty()) { continue; }
            if (!first)
            {
                DrawRect(pos + sf::Vector2f(textLeft - 8, y + sectionGap/2 - 1), sf::Vector2f(textSize.x + 16, 1), sf::Color(225, 225, 225), window);
                y += sectionGap;
            }
            for (const InfoText & line : section) { y += line.draw(pos + sf::Vector2f(textLeft, y), textWidth, window).y + InfoLineGap; }
            first = false;
        }

        const sf::Color badgeTop(105, 170, 215), badgeBottom(45, 85, 150);

        // name, over the bottom of the picture
        const int nameSize = 22;
        const float nameWidth = TextWidth(type.getUIName(), nameSize);
        const sf::Vector2f namePlate(nameWidth + 24, 36);
        const sf::Vector2f namePos = pos + sf::Vector2f(std::max(4.0f, frameSide + (artWidth - namePlate.x) / 2), height - namePlate.y - 4);
        DrawBadge(namePos, namePlate, sf::Color(70, 135, 195), sf::Color(30, 45, 115), window);
        DrawString(namePos + sf::Vector2f(13, 6), type.getUIName(), sf::Color::Black, window, nameSize);
        DrawString(namePos + sf::Vector2f(12, 5), type.getUIName(), sf::Color::White, window, nameSize);

        // over the top of the line between the panels
        if (type.canBlock(false))
        {
            const sf::Vector2f blockerPos = pos + sf::Vector2f(frameSide + artWidth - 2 - 30, 3);
            DrawBadge(blockerPos, sf::Vector2f(134, 36), badgeTop, badgeBottom, window);
            DrawShield(blockerPos + sf::Vector2f(13, 2), 33, "TexStatusBlueShield", window);
            DrawString(blockerPos + sf::Vector2f(56, 8), "Blocker", sf::Color::Black, window, 17);
            DrawString(blockerPos + sf::Vector2f(55, 7), "Blocker", sf::Color::White, window, 17);
        }

        // cost, in the top right corner
        std::vector<InfoIcon> cost = GetIcons(type.getBuyCost());
        for (const SacDescription & sac : type.getBuySac()) { cost.push_back({ sac.getType().getUIName(), (int)sac.getMultiple() }); }
        if (cost.empty()) { cost.push_back({ "TexGold", 0 }); }
        const float costIcon = 25;
        const float costStep = 21; // the icons overlap a little
        const sf::Vector2f costPlate((cost.size() - 1) * costStep + costIcon + 20, 36);
        const sf::Vector2f costPos = pos + sf::Vector2f(width - costPlate.x - 3, 3);
        DrawBadge(costPos, costPlate, badgeTop, badgeBottom, window);
        for (size_t i(0); i < cost.size(); ++i)
        {
            DrawNumberedIcon(costPos + sf::Vector2f(9 + i * costStep, 5), costIcon, cost[i].texture, cost[i].number, window);
        }

        // health, in the bottom right corner. Spells are gone once they are bought.
        if (!type.isSpell())
        {
            const sf::Vector2f healthPlate(54, 50);
            const sf::Vector2f healthPos = pos + sf::Vector2f(width - healthPlate.x - 3, height - healthPlate.y - 4);
            DrawBadge(healthPos, healthPlate, badgeTop, badgeBottom, window);
            DrawNumberedIcon(healthPos + sf::Vector2f(8, 5), 38, type.isFragile() ? "TexStatusHP" : "TexDefense", card ? card->currentHealth() : type.getStartingHealth(), window);
        }

        if (!card)
        {
            const std::string supply = "Supply " + std::to_string((int)type.getSupply());
            DrawString(pos + sf::Vector2f(width - 70 - TextWidth(supply, 12), height - 16), supply, TextDim, window, 12);
        }
    }
}
}
