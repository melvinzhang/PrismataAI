#pragma once

#include "GameState.h"
#include "GUIState.h"
#include "WorldView.hpp"
#include "GUICard.h"
#include "GUICardBuyable.h"
#include "Timer.h"

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <chrono>
#include <iostream>
#include <deque>
#include <map>

namespace Prismata
{
class GUIState_Play : public GUIState
{   
    sf::Text m_text;

    GameState                   m_currentState;             // State that the GUI will be drawing
    bool                        m_local[2];                 // Whether each player uses this GUI
    bool                        m_takeBackTurns;            // Whether undo can go back past the other player's turn
    GUICard *                   m_mouseOverCard = nullptr;  // The card the mouse is over
    GUICardBuyable *            m_mouseOverCardBuyable = nullptr;  // The buyable card the mouse is over
    std::vector<GUICard>        m_guiCards;                 // Handles and draws each card in the state
    std::vector<GUICardBuyable> m_guiCardsBuyable;          // Handles and draws cardBuyable in the state
    bool                        m_drawBaseSetCards = true;  // Toggle drawing base set or dominion set
    std::deque<Action>          m_pendingActions;           // AI move being animated, one action at a time
    Timer                       m_actionTimer;              // time since the last action of the AI move
    bool                        m_drawAIMenu       = false; // Is the AI menu visible
    bool                        m_drawDebugInfo    = false; // whether to draw debug info
    bool                        m_drawMouseOver    = true;  // whether to draw mouseover panes
    bool                        m_hasPrediction    = false; // whether the next two are set
    uint64_t                    m_predictionHash   = 0;     // the state m_predictedAttack is for
    HealthType                  m_predictedAttack  = 0;     // see getPredictedAttack
    Vec2                        m_drag = { -1, -1 };
    WorldView                   m_view;
    Vec2                        m_mouseScreen;
    Vec2                        m_mouseGrid;
    sf::Vector2f                m_mouseWorld = { -10000, -10000 }; // not over anything until the mouse moves
    int                         m_selectedPlayer[2] = {0, 0};       // AI selected player index
    std::string                 m_selectedPlayerName[2];            // AI selected player name
    std::string                 m_aiDescription[2];
    std::map<std::string, PlayerPtr> m_players[2];  // AI players for each side

    void init();  
    void setState(const GameState & state);
    void setGUICards();
    void setCardPositions();
    void rewindToPreviousState();
    void activateWorkers();
    void endCurrentPhase();
    void buyCardByName(const std::string & name, bool shift);
    void loadPlayers();
    void handleAIMenu();
    void toggleBool(bool & value);
    
    void doGUIAction(const Action & action);
    void doGUIMove(const Move & move);
    void doPendingAction();

    bool isLocalTurn() const;
    PlayerID getSeat(const PlayerID player) const;  // 0 if the player is at the bottom of the screen, 1 if at the top

    void sUserInput();  
    void sRender();

    HealthType getPredictedAttack(const PlayerID player);

    void drawAttackAndDefense();
    void drawInformation();
    void drawInterface();
    void drawCards();
    void drawAIMenu();
    void drawDebugInfo();
    void drawTargetAbility();
    void drawMouseOverPanes();
    void drawWinner();

    GUICard * getClickedCard(const int x, const int y);
    GUICardBuyable * getClickedCardBuyable(const int x, const int y);

    
public:

    GUIState_Play(GUIEngine & game, bool playerOneLocal, bool playerTwoLocal, bool takeBackTurns);

    void onFrame();
};
}
