#pragma once

#include "PrismataAI.h"
#include "GameState.h"
#include "Move.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Prismata
{

// A game that can be rebuilt from its seed, starting state name and list of actions
class GameSession
{
    GameState               m_state;
    std::vector<GameState>  m_history;  // state before each action in m_actions
    std::vector<Action>     m_actions;
    bool                    m_started = false;

public:

    static void LoadConfig();

    // false if there is no starting state with that name
    bool newGame(uint32_t seed, const std::string & stateName);

    // like newGame, then applies a list of actions, one per line as in actionToString
    // false if that isn't possible, in which case nothing changes
    bool loadGame(uint32_t seed, const std::string & stateName, const std::string & actions);

    // safe to call with an action from another player
    // false if the action isn't legal, in which case nothing changes
    bool applyAction(const Action & action);

    // false if there is nothing to undo
    bool undo();

    // computes a move for the active player without applying it
    // move is left empty if the game is over or there is no AI with that name
    void getAIMove(const std::string & playerName, Move & move) const;

    // "player type id target shift", all as numbers
    static std::string actionToString(const Action & action);

    // false if the text isn't exactly what actionToString would write
    static bool actionFromString(const std::string & text, Action & action);

    const GameState & getState() const;
    const std::vector<Action> & getActions() const;
};

}
