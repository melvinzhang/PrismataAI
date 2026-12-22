#include "GameSession.h"
#include "Random.h"

#include <algorithm>
#include <sstream>

using namespace Prismata;

namespace
{
    bool contains(const std::vector<std::string> & names, const std::string & name)
    {
        return std::find(names.begin(), names.end(), name) != names.end();
    }

    // isLegal looks cards up by ID without checking that they exist
    bool cardsExist(const GameState & state, const Action & action)
    {
        switch (action.getType())
        {
            case ActionTypes::BUY:          // isLegal checks the card type
            case ActionTypes::END_PHASE:    return true;
            case ActionTypes::SNIPE:
            case ActionTypes::CHILL:        return state.hasCard(action.getID()) && state.hasCard(action.getTargetID());
            default:                        return action.getType() < ActionTypes::NUM_TYPES && state.hasCard(action.getID());
        }
    }
}

void GameSession::LoadConfig()
{
    Prismata::InitFromCardLibrary("asset/config/cardLibrary.jso");
    AIParameters::Instance().parseFile("asset/config/config.txt");
}

bool GameSession::newGame(uint32_t seed, const std::string & stateName)
{
    if (!contains(AIParameters::Instance().getStateNames(), stateName))
    {
        return false;
    }

    // the seed decides which cards a random starting state offers
    Random::Seed(seed);
    m_state = AIParameters::Instance().getState(stateName);
    m_history.clear();
    m_actions.clear();
    m_started = true;

    return true;
}

bool GameSession::loadGame(uint32_t seed, const std::string & stateName, const std::string & actions)
{
    GameSession game;
    if (!game.newGame(seed, stateName))
    {
        return false;
    }

    std::istringstream lines(actions);
    std::string line;
    while (std::getline(lines, line))
    {
        Action action;
        if (!actionFromString(line, action) || !game.applyAction(action))
        {
            return false;
        }
    }

    *this = game;
    return true;
}

bool GameSession::applyAction(const Action & action)
{
    if (!m_started || m_state.isGameOver() || !cardsExist(m_state, action) || !m_state.isLegal(action))
    {
        return false;
    }

    m_history.push_back(m_state);
    m_actions.push_back(action);
    m_state.doAction(action);

    return true;
}

bool GameSession::undo()
{
    if (m_history.empty())
    {
        return false;
    }

    m_state = m_history.back();
    m_history.pop_back();
    m_actions.pop_back();

    return true;
}

void GameSession::getAIMove(const std::string & playerName, Move & move) const
{
    move.clear();

    if (!m_started || m_state.isGameOver() || !contains(AIParameters::Instance().getPlayerNames(), playerName))
    {
        return;
    }

    AIParameters::Instance().getPlayer(m_state.getActivePlayer(), playerName)->getMove(m_state, move);
}

std::string GameSession::actionToString(const Action & action)
{
    return action.toHistoryString() + (action.getShift() ? " 1" : " 0");
}

bool GameSession::actionFromString(const std::string & text, Action & action)
{
    // >> would turn "-1" into a large number
    if (text.find('-') != std::string::npos)
    {
        return false;
    }

    std::istringstream in(text);
    unsigned int player, type, id, target, shift;
    if (!(in >> player >> type >> id >> target >> shift))
    {
        return false;
    }

    action = Action((PlayerID)player, (ActionID)type, id, target);
    action.setShift(shift == 1);

    // comparing with the original rejects values that don't fit and anything extra
    return actionToString(action) == text;
}

const GameState & GameSession::getState() const
{
    return m_state;
}

const std::vector<Action> & GameSession::getActions() const
{
    return m_actions;
}
