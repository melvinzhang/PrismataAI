#pragma once

#include "GUIState.h"
#include "Assets.h"
#include "GameSession.h"

#include <functional>

#include <vector>
#include <memory>
#include <SFML/Graphics.hpp>

namespace Prismata
{
class GUIEngine
{

protected:

    GameSession &                           m_session;
    std::function<void(const std::string &)> m_aiMoveHandler;
    std::vector<std::shared_ptr<GUIState>>  m_states;
    std::vector<std::shared_ptr<GUIState>>  m_statesToPush;
    sf::RenderWindow                        m_window;
    size_t                                  m_popStates = 0;
    bool                                    m_running = true;
    size_t                                  m_updates = 0;
	size_t									m_currentFrame = 0;

public:
    
    GUIEngine(GameSession & session);

    void init();
    void loadAssets(const std::string & path);

    void pushState(std::shared_ptr<GUIState> state);
    void popState();

    // shows the session's game, returning to the menu afterwards
    // the GUI only accepts input for local players, the others' actions go directly to the session
    // takeBackTurns lets undo go back past the other player's turn, to the last thing a local player did
    void showGame(bool playerOneLocal, bool playerTwoLocal, bool takeBackTurns);

    // called with the name of the AI chosen in the AI menu, in place of computing its move right away
    // whoever sets this has to apply the move to the session
    void setAIMoveHandler(const std::function<void(const std::string &)> & handler);
    const std::function<void(const std::string &)> & getAIMoveHandler() const;

    void quit();
    void run();
    void onFrame();

    GameSession & session();

    sf::RenderWindow & window();
    bool isRunning();
};
}