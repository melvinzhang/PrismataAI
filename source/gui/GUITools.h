#pragma once

#include "Common.h"

#include "Resources.h"
#include "Card.h"
#include <SFML/Graphics.hpp>

namespace Prismata
{
    namespace GUITools
    {
        void DrawRect(sf::Vector2f tl, sf::Vector2f size, sf::Color color, sf::RenderWindow * window);
        void DrawTexturedRect(sf::Vector2f tl, sf::Vector2f size, const std::string & tex, sf::Color color, sf::RenderWindow * window);
        void DrawString(sf::Vector2f p, const std::string & str, sf::Color color, sf::RenderWindow * window, int size = 12);
        // how wide DrawString draws a single line of text
        float TextWidth(const std::string & str, int size);
        // Draws a number without squeezing it: more digits are wider.
        void DrawNumber(const sf::Vector2f & tl, float height, int number, sf::Color color, sf::RenderWindow * window);
        // how wide DrawNumber draws a number
        float NumberWidth(int number, float height);
        void DrawIconAndNumber(const sf::Vector2f & tl, const sf::Vector2f & size, const std::string & tex, int number, sf::Color color, sf::RenderWindow * window);
        void DrawMana(const Resources & resource, const sf::Vector2f & origin, const sf::Vector2f & iconSize, const sf::Vector2f & numberSize, const sf::Vector2f & buffer, bool drawZeros, sf::RenderWindow * window);
        // Draws what a unit costs. Gold has a number, and small amounts of the others repeat the icon.
        void DrawBuyCost(const CardType type, const sf::Vector2f & pos, float iconSize, sf::RenderWindow * window);
        // how wide DrawBuyCost draws the cost
        float BuyCostWidth(const CardType type, float iconSize);
        void DrawLine(const sf::Vector2f & p1, const sf::Vector2f & p2, sf::Color color, sf::RenderWindow * window);
        // Explains a unit in words, next to the card at anchor. The card is null for a unit in the buy list.
        void DrawMouseOverPane(const CardType type, const sf::Vector2f & anchor, const sf::Vector2f & anchorSize, const Card * card, sf::RenderWindow * window);
    }
}
