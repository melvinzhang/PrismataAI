// The functions JavaScript can call. Call prismata_init once before the others.
// Returned strings stay valid until the next call that returns a string.

#include "WebGame.h"

#include <emscripten/emscripten.h>

using namespace Prismata;

namespace
{
    WebGame     g_game;
    std::string g_result;

    const char * result(const std::string & str)
    {
        g_result = str;
        return g_result.c_str();
    }

    const char * lines(const std::vector<std::string> & strings)
    {
        std::string joined;
        for (const auto & str : strings)
        {
            joined += (joined.empty() ? "" : "\n") + str;
        }

        return result(joined);
    }

    // "player type id target shift", the arguments of prismata_apply_action
    std::string actionString(const Action & action)
    {
        return action.toHistoryString() + (action.getShift() ? " 1" : " 0");
    }
}

extern "C"
{
    EMSCRIPTEN_KEEPALIVE void prismata_init()
    {
        WebGame::LoadConfig();
    }

    EMSCRIPTEN_KEEPALIVE const char * prismata_state_names()
    {
        return lines(AIParameters::Instance().getStateNames());
    }

    EMSCRIPTEN_KEEPALIVE const char * prismata_player_names()
    {
        return lines(AIParameters::Instance().getPlayerNames());
    }

    EMSCRIPTEN_KEEPALIVE bool prismata_new_game(uint32_t seed, const char * stateName)
    {
        return g_game.newGame(seed, stateName);
    }

    // the IDs must exist in the current state: isLegal doesn't check them
    EMSCRIPTEN_KEEPALIVE bool prismata_apply_action(int player, int type, int id, int target, bool shift)
    {
        Action action((PlayerID)player, (ActionID)type, (CardID)id, (CardID)target);
        action.setShift(shift);
        return g_game.applyAction(action);
    }

    EMSCRIPTEN_KEEPALIVE bool prismata_undo()
    {
        return g_game.undo();
    }

    // one action per line, in the format of actionString. The move isn't applied.
    EMSCRIPTEN_KEEPALIVE const char * prismata_ai_move(const char * playerName)
    {
        Move move;
        g_game.getAIMove(playerName, move);

        std::vector<std::string> actions;
        for (size_t a(0); a < move.size(); ++a)
        {
            actions.push_back(actionString(move.getAction(a)));
        }

        return lines(actions);
    }

    EMSCRIPTEN_KEEPALIVE int  prismata_num_actions()    { return (int)g_game.getActions().size(); }
    EMSCRIPTEN_KEEPALIVE int  prismata_active_player()  { return g_game.getState().getActivePlayer(); }
    EMSCRIPTEN_KEEPALIVE int  prismata_turn_number()    { return g_game.getState().getTurnNumber(); }
    EMSCRIPTEN_KEEPALIVE bool prismata_is_game_over()   { return g_game.getState().isGameOver(); }
    EMSCRIPTEN_KEEPALIVE int  prismata_winner()         { return g_game.getState().winner(); }

    // for display and debugging. It can't restore a game: it has no card IDs or turn number.
    EMSCRIPTEN_KEEPALIVE const char * prismata_state_json()
    {
        return result(g_game.getState().toJSONString());
    }
}
