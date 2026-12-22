#include "GUIState_Menu.h"

#include "Prismata.h"
#include "PrismataAI.h"
#include "Assets.h"
#include "GUIEngine.h"

#include <random>

using namespace Prismata;

GUIState_Menu::GUIState_Menu(GUIEngine & game)
    : GUIState(game)
    , m_menuText(Assets::Instance().getFont("Consolas"))
{
    init("");
}

void GUIState_Menu::init(const std::string & menuConfig)
{
    m_title = "Prismata AI: Select Starting State";

    for (auto & stateName : AIParameters::Instance().getStateNames())
    {
        m_menuStrings.push_back(stateName);
    }

    m_menuText.setCharacterSize(16);
}

void GUIState_Menu::onFrame()
{
    sUserInput();
    sRender();
}

void GUIState_Menu::startGame()
{
    if (m_game.session().newGame(std::random_device{}(), m_menuStrings[m_selectedMenuIndex]))
    {
        m_game.showGame(true, true, false);
    }
}

sf::Vector2f GUIState_Menu::itemPosition(size_t index) const
{
    const size_t itemsPerColumn = 38;
    return sf::Vector2f(32.0f + (float)(index/itemsPerColumn)*450, 50.0f + (index%itemsPerColumn) * (float)m_menuText.getCharacterSize()+2);
}

void GUIState_Menu::sUserInput()
{
    while (const auto event = m_game.window().pollEvent())
    {
        if (event->is<sf::Event::Closed>())
        {
            m_game.quit();
        }

        // this event is triggered when a key is pressed
        if (const auto * keyPressed = event->getIf<sf::Event::KeyPressed>())
        {
            switch (keyPressed->code)
            {
#ifndef __EMSCRIPTEN__ // there is nothing to quit to on a web page
                case sf::Keyboard::Key::Escape: 
                { 
                    m_game.quit(); 
                    break; 
                }
#endif
                case sf::Keyboard::Key::W: 
                case sf::Keyboard::Key::Up:
                {
                    if (m_selectedMenuIndex > 0) { m_selectedMenuIndex--; }
                    else { m_selectedMenuIndex = m_menuStrings.size() - 1; }
                    break;
                }
                case sf::Keyboard::Key::S: 
                case sf::Keyboard::Key::Down:
                { 
                    m_selectedMenuIndex = (m_selectedMenuIndex + 1) % m_menuStrings.size(); 
                    break; 
                }
                case sf::Keyboard::Key::D: 
                case sf::Keyboard::Key::Enter:
                { 
                    startGame();
                    break; 
                }
                default: break;
            }
        }

        // clicking a menu item starts it
        if (const auto * mouseButton = event->getIf<sf::Event::MouseButtonPressed>())
        {
            for (size_t i(0); i < m_menuStrings.size(); ++i)
            {
                const sf::Vector2f pos = itemPosition(i);
                const sf::Vector2f mouse(mouseButton->position);
                if (mouse.x >= pos.x && mouse.x < pos.x + 418 && mouse.y >= pos.y && mouse.y < pos.y + m_menuText.getCharacterSize())
                {
                    m_selectedMenuIndex = i;
                    startGame();
                    break;
                }
            }
        }
    }
}

void GUIState_Menu::sRender()
{
    // clear the window to a blue
    m_game.window().setView(m_game.window().getDefaultView());
    m_game.window().clear(sf::Color(0, 0, 0));

    // draw the game title in the top-left of the screen
    m_menuText.setCharacterSize(32);
    m_menuText.setString(m_title);
    m_menuText.setFillColor(sf::Color::White);
    m_menuText.setPosition(sf::Vector2f(12, 5));
    m_game.window().draw(m_menuText);
    
    m_menuText.setCharacterSize(32);
    // draw all of the menu options
    for (size_t i = 0; i < m_menuStrings.size(); i++)
    {
        m_menuText.setString(m_menuStrings[i]);
        m_menuText.setFillColor(i == m_selectedMenuIndex ? sf::Color::Yellow : sf::Color(127, 127, 127));
        m_menuText.setPosition(itemPosition(i));
        m_game.window().draw(m_menuText);
    }

    // draw the controls in the bottom-left
    m_menuText.setCharacterSize(32);
    m_menuText.setFillColor(sf::Color::Yellow);
    m_menuText.setString("up: w/up   down: s/down   run: d/enter/click   back: esc");
    m_menuText.setPosition(sf::Vector2f(15, m_game.window().getSize().y - 50));
    m_game.window().draw(m_menuText);

    m_game.window().display();
}
