// The functions JavaScript can call. Call prismata_init once before the others.
// Returned strings stay valid until the next call that returns a string.

#include "GameSession.h"
#include "GUIEngine.h"

#include <cstdio>
#include <emscripten/emscripten.h>

using namespace Prismata;

namespace
{
    GameSession g_game;
    GUIEngine * g_gui = nullptr;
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
}

extern "C"
{
    EMSCRIPTEN_KEEPALIVE void prismata_init()
    {
        GameSession::LoadConfig();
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

    // rebuilds a game from the result of prismata_actions. If that fails, the current game is kept.
    EMSCRIPTEN_KEEPALIVE bool prismata_load_game(uint32_t seed, const char * stateName, const char * actions)
    {
        return g_game.loadGame(seed, stateName, actions);
    }

    // takes one line of prismata_ai_move or prismata_actions. Safe to call with text from another player.
    EMSCRIPTEN_KEEPALIVE bool prismata_apply_action(const char * text)
    {
        Action action;
        return GameSession::actionFromString(text, action) && g_game.applyAction(action);
    }

    EMSCRIPTEN_KEEPALIVE bool prismata_undo()
    {
        return g_game.undo();
    }

    // one action per line, in the format of GameSession::actionToString. The move isn't applied.
    EMSCRIPTEN_KEEPALIVE const char * prismata_ai_move(const char * playerName)
    {
        Move move;
        g_game.getAIMove(playerName, move);

        std::vector<std::string> actions;
        for (size_t a(0); a < move.size(); ++a)
        {
            actions.push_back(GameSession::actionToString(move.getAction(a)));
        }

        return lines(actions);
    }

    // every action so far, one per line, without the undone ones
    EMSCRIPTEN_KEEPALIVE const char * prismata_actions()
    {
        std::vector<std::string> actions;
        for (const auto & action : g_game.getActions())
        {
            actions.push_back(GameSession::actionToString(action));
        }

        return lines(actions);
    }

    // as hex, because JavaScript numbers can't hold 64 bits
    EMSCRIPTEN_KEEPALIVE const char * prismata_hash()
    {
        char hex[17];
        snprintf(hex, sizeof(hex), "%016llx", (unsigned long long)g_game.getState().getHash());
        return result(hex);
    }

    EMSCRIPTEN_KEEPALIVE int  prismata_num_actions()    { return (int)g_game.getActions().size(); }
    EMSCRIPTEN_KEEPALIVE int  prismata_active_player()  { return g_game.getState().getActivePlayer(); }
    EMSCRIPTEN_KEEPALIVE int  prismata_turn_number()    { return g_game.getState().getTurnNumber(); }
    EMSCRIPTEN_KEEPALIVE bool prismata_is_game_over()   { return g_game.getState().isGameOver(); }
    EMSCRIPTEN_KEEPALIVE int  prismata_winner()         { return g_game.getState().winner(); }

    // starts drawing on Module.canvas and handling input. Only for web pages.
    // choosing an AI in the AI menu calls Module.onAIMove(name)
    EMSCRIPTEN_KEEPALIVE void prismata_gui_start()
    {
        if (!g_gui)
        {
            g_gui = new GUIEngine(g_game);
            g_gui->setAIMoveHandler([](const std::string & name)
            {
                EM_ASM({ Module['onAIMove'](UTF8ToString($0)); }, name.c_str());
            });
            emscripten_set_main_loop([]() { g_gui->onFrame(); }, 0, false);
        }
    }

    // shows the current game. Players that aren't local are controlled with prismata_apply_action.
    // takeBackTurns lets undo go back past the other player's turn
    EMSCRIPTEN_KEEPALIVE void prismata_gui_show_game(bool playerOneLocal, bool playerTwoLocal, bool takeBackTurns)
    {
        g_gui->showGame(playerOneLocal, playerTwoLocal, takeBackTurns);
    }

    // for display and debugging. It can't restore a game: it has no card IDs or turn number.
    EMSCRIPTEN_KEEPALIVE const char * prismata_state_json()
    {
        return result(g_game.getState().toJSONString());
    }
}
