#include "PrismataAI.h"
#include "GUIEngine.h"

using namespace Prismata;

int main(int argc, char *argv[])
{
    // Initialize the Prismata Card Library and AI Parameters from their config files
    GameSession::LoadConfig();

    // Construct the GUIEngine object and run the game
    GameSession session;
    GUIEngine g(session);
    g.run();

    return 0;
}
