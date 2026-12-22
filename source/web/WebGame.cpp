#include "WebGame.h"
#include "Random.h"

#include <algorithm>

using namespace Prismata;

namespace
{
    bool contains(const std::vector<std::string> & names, const std::string & name)
    {
        return std::find(names.begin(), names.end(), name) != names.end();
    }
}

void WebGame::LoadConfig()
{
    Prismata::InitFromCardLibrary("asset/config/cardLibrary.jso");
    AIParameters::Instance().parseFile("asset/config/config.txt");
}

bool WebGame::newGame(uint32_t seed, const std::string & stateName)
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

bool WebGame::applyAction(const Action & action)
{
    if (!m_started || m_state.isGameOver() || !m_state.isLegal(action))
    {
        return false;
    }

    m_history.push_back(m_state);
    m_actions.push_back(action);
    m_state.doAction(action);

    return true;
}

bool WebGame::undo()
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

void WebGame::getAIMove(const std::string & playerName, Move & move) const
{
    move.clear();

    if (!m_started || m_state.isGameOver() || !contains(AIParameters::Instance().getPlayerNames(), playerName))
    {
        return;
    }

    AIParameters::Instance().getPlayer(m_state.getActivePlayer(), playerName)->getMove(m_state, move);
}

const GameState & WebGame::getState() const
{
    return m_state;
}

const std::vector<Action> & WebGame::getActions() const
{
    return m_actions;
}
