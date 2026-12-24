#include "GUIState_Play.h"
#include "GUIEngine.h"
#include "WorldView.hpp"
#include "GUITools.h"
#include "AITools.h"
#include "PrismataAI.h"

#include <fstream>
#include <iostream>
#include <sstream>
#include <algorithm>
#include <string>

using namespace Prismata;

namespace
{
    const double AIActionDelayMS = 200;
}

GUIState_Play::GUIState_Play(GUIEngine & game, bool playerOneLocal, bool playerTwoLocal, bool takeBackTurns)
    : GUIState(game)
    , m_text(Assets::Instance().getFont("Consolas"))
    , m_currentState(game.session().getState())
    , m_local{ playerOneLocal, playerTwoLocal }
    , m_takeBackTurns(takeBackTurns)
{
    m_view.setWindowSize(Vec2(m_game.window().getSize().x, m_game.window().getSize().y));
    m_view.setView(m_game.window().getView());
        
    m_text.setPosition({10, 5});
    m_text.setCharacterSize(10);

    loadPlayers();
}

void GUIState_Play::init()
{

}

void GUIState_Play::setState(const GameState & state)
{
    m_currentState = state;
    setGUICards();
    setCardPositions();

    // these point into the lists that were just rebuilt
    m_mouseOverCard = getClickedCard(m_mouseWorld.x, m_mouseWorld.y);
    m_mouseOverCardBuyable = getClickedCardBuyable(m_mouseWorld.x, m_mouseWorld.y);
}

void GUIState_Play::loadPlayers()
{
    const std::vector<std::string> & playerNames = AIParameters::Instance().getPlayerNames();
    for (size_t i(0); i < playerNames.size(); ++i)
    {
        for (PlayerID p(0); p < 2; ++p)
        {
            m_players[p][playerNames[i]] = AIParameters::Instance().getPlayer(p, playerNames[i]);
        }
    }
}

void GUIState_Play::onFrame()
{
    m_view.update();
    doPendingAction();
    // the session also changes when a player that isn't local acts
    setState(m_game.session().getState());
    sRender(); 
    sUserInput();
    m_currentFrame++;
}

void GUIState_Play::setGUICards()
{
    m_guiCards.clear();
    m_guiCardsBuyable.clear();

    for (PlayerID player=0; player<2; ++player)
    {
        for (const auto & cardID : m_currentState.getCardIDs(player))
        {
            const Card & card = const_cast<const GameState &>(m_currentState).getCardByID(cardID);
            m_guiCards.push_back(GUICard(card, {-1, -1}, m_game.window()));
        }

        for (const auto & cardID : m_currentState.getKilledCardIDs(player))
        {
            const Card & card = const_cast<const GameState &>(m_currentState).getCardByID(cardID);

            if (card.getAliveStatus() == AliveStatus::KilledThisTurn)
            {
                m_guiCards.push_back(GUICard(card, {-1, -1}, m_game.window()));
            }
        }
    }

    for (CardID cb(0); cb < m_currentState.numCardsBuyable(); ++cb)
    {
        const CardBuyable & cardBuyable = const_cast<const GameState &>(m_currentState).getCardBuyableByIndex(cb);
        m_guiCardsBuyable.push_back(GUICardBuyable(cardBuyable, sf::Vector2f(-1,-1), m_game.window()));
    }

    std::sort(m_guiCards.begin(), m_guiCards.end());
}

void GUIState_Play::setCardPositions()
{
    auto CardSize = GUICard::GetCardSize();sf::Vector2f StatusIconSize(CardSize.x / 5, CardSize.y / 5);
    const sf::Vector2f BuyablePaneSize(200, 0);
    const sf::Vector2f BuyableCardSize(200, 60);

    sf::Vector2f buffer = StatusIconSize;
    sf::Vector2f sameBuffer(- 4*CardSize.x/5 , 10);
    sf::Vector2f droneBuffer(- 4.7*CardSize.x/5 , 10);
    sf::Vector2f origin[3][2];

    double droneDiff = sameBuffer.x - droneBuffer.x;
    double droneDiffDelta = droneDiff / 15.0;

    float midX = BuyablePaneSize.x + ((m_game.window().getSize().x - BuyablePaneSize.x) / 2);
    sf::Vector2f mid[2] = { sf::Vector2f(midX, m_game.window().getSize().y/4), sf::Vector2f(sf::Vector2f(midX, 3*m_game.window().getSize().y/4)) };

    float bottomBufferHeight = 60; // how many pixels card bottom will be from bottom of screen
    float playerAreaHeight = m_game.window().getSize().y/2;
    float laneVerticalBuffer = (playerAreaHeight - bottomBufferHeight - 3*CardSize.y) / 4;

    origin[0][0] = sf::Vector2f(0, mid[0].y + CardSize.y );

    for (int i=0; i < 3; ++i)
    {
        origin[i][1] = BuyablePaneSize + sf::Vector2f(0, (m_game.window().getSize().y/2) - (i+1)*laneVerticalBuffer - (i+1)*CardSize.y);
        origin[i][0] = BuyablePaneSize + sf::Vector2f(0, (m_game.window().getSize().y/2) + (i+1)*laneVerticalBuffer + i*CardSize.y);
    }

    CardType lastType;
    
    for (PlayerID player=0; player < 2; ++player)
    {
        sf::Vector2f currentPos[3] = {origin[0][getSeat(player)], origin[1][getSeat(player)], origin[2][getSeat(player)]};
        bool first[3] = {true, true, true};

        for (CardID c(0); c<m_guiCards.size(); ++c)
        {
            int lane = m_guiCards[c].getLane();
            
            if (m_guiCards[c].getCard()->getPlayer() == player)
            {
                bool sameType = (m_guiCards[c].getCard()->getType() == lastType);
                bool droneSame = sameType && lastType.getUIName() == "Drone";
                GUICard * _mouseOverCard = nullptr;
                bool mouseOverType = _mouseOverCard ? (_mouseOverCard->getCard()->getType() == lastType) : false;
                sf::Vector2f buf = sameType ? sameBuffer : buffer;
                if (!first[lane]) { currentPos[lane]  = currentPos[lane] + sf::Vector2f(CardSize.x + buf.x, 0); } 
                m_guiCards[c].setPosition(currentPos[lane]);
                lastType = m_guiCards[c].getCard()->getType();
                first[lane] = false;
            }
        }

        lastType = CardType();

        // fix the lanes to be centered
        float laneMids[3];
        for (int i=0; i < 3; ++i)
        {
            laneMids[i] = origin[i][getSeat(player)].x + (currentPos[i].x - origin[i][getSeat(player)].x + CardSize.x)/2;
        }

        for (CardID c(0); c < m_guiCards.size(); ++c)
        {
            if (m_guiCards[c].getCard()->getPlayer() == player)
            {
                m_guiCards[c].setPosition(m_guiCards[c].pos() + sf::Vector2f(mid[1].x - laneMids[m_guiCards[c].getLane()], 0));
            }
        }
    }

    sf::Vector2f buyableOrigin = sf::Vector2f(0,0);

    sf::Vector2f currentPos = buyableOrigin;
    
    for (CardID c(0); c<m_guiCardsBuyable.size(); ++c)
    {
        if (!m_drawBaseSetCards && CardTypes::IsBaseSet(m_guiCardsBuyable[c].getType())) { continue; }
        if (m_drawBaseSetCards && !CardTypes::IsBaseSet(m_guiCardsBuyable[c].getType())) { continue; }

        m_guiCardsBuyable[c].setPosition(currentPos);

        currentPos = currentPos + sf::Vector2f(0, BuyableCardSize.y);
    }
}

bool GUIState_Play::isLocalTurn() const
{
    return m_local[m_currentState.getActivePlayer()];
}

PlayerID GUIState_Play::getSeat(const PlayerID player) const
{
    const bool flip = m_local[Players::Player_Two] && !m_local[Players::Player_One];
    return flip ? 1 - player : player;
}

void GUIState_Play::doGUIMove(const Move & move)
{
    for (size_t i(0); i < move.size(); ++i)
    {
        m_pendingActions.push_back(move.getAction(i));
    }

    m_actionTimer.start();
}

void GUIState_Play::doPendingAction()
{
    if (m_pendingActions.empty() || m_actionTimer.getElapsedTimeInMilliSec() < AIActionDelayMS) { return; }

    doGUIAction(m_pendingActions.front());
    m_pendingActions.pop_front();
    m_actionTimer.start();
}

void GUIState_Play::doGUIAction(const Action & action)
{
    if (isLocalTurn() && m_game.session().applyAction(action))
    {
        setState(m_game.session().getState());
    }
}

void GUIState_Play::rewindToPreviousState()
{
    const auto & actions = m_game.session().getActions();
    const auto isLocal = [&](const Action & action) { return m_local[action.getPlayer()]; };

    if (m_takeBackTurns)
    {
        // nothing to take back if only the other player has acted
        if (std::none_of(actions.begin(), actions.end(), isLocal)) { return; }
        while (!isLocal(actions.back())) { m_game.session().undo(); }
    }
    // otherwise a player can only take back their own actions, during their own turn
    else if (actions.empty() || !isLocalTurn() || !isLocal(actions.back()))
    {
        return;
    }

    m_game.session().undo();
    setState(m_game.session().getState());
}

void GUIState_Play::endCurrentPhase()
{
    const Action space(m_currentState.getActivePlayer(), ActionTypes::END_PHASE, 0);
    if (m_currentState.isLegal(space))
    doGUIAction(space); 
}

void GUIState_Play::activateWorkers()
{
    for (CardID gc(0); gc < m_guiCards.size(); ++gc)
    {
        GUICard & guiCard = m_guiCards[gc];
        const Card * card = guiCard.getCard();
        bool isDrone = (card->getType().getUIName() == "Drone" || card->getType().getUIName() == "Doomed Drone");
        if (card->getPlayer() == m_currentState.getActivePlayer() && isDrone && (card->getStatus() != CardStatus::Assigned) && !card->isUnderConstruction())
        {
            Action a = guiCard.onClick(m_currentState);
            doGUIAction(a);
        }
    }
            
    setState(m_currentState); 
}


void GUIState_Play::sUserInput()
{
    // if an AI move is being carried out, don't allow any input
    if (!m_pendingActions.empty()) { return; }

    int menuIndexChange = 0;
    PlayerID player = m_currentState.getActivePlayer();
    while (const auto event = m_game.window().pollEvent())
    {
        // this event triggers when the window is closed
        if (event->is<sf::Event::Closed>()) { m_game.quit(); }

        // this event is triggered when a key is pressed
        if (const auto * keyPressed = event->getIf<sf::Event::KeyPressed>())
        {
            bool shift = sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift);
            switch (keyPressed->code)
            {
                case sf::Keyboard::Key::Escape:  { m_game.popState(); break; }
                case sf::Keyboard::Key::Tab:     { toggleBool(m_drawBaseSetCards); break; }
                case sf::Keyboard::Key::Q:       { activateWorkers(); break; }
                case sf::Keyboard::Key::Space:   { endCurrentPhase(); break; }
                case sf::Keyboard::Key::A:       { buyCardByName("Animus", shift); break; }
                case sf::Keyboard::Key::D:       { buyCardByName("Drone", shift); break; }
                case sf::Keyboard::Key::E:       { buyCardByName("Engineer", shift); break; }
                case sf::Keyboard::Key::B:       { buyCardByName("Blastforge", shift); break; }
                case sf::Keyboard::Key::C:       { buyCardByName("Conduit", shift); break; }
                case sf::Keyboard::Key::F:       { buyCardByName("Forcefield", shift); break; }
                case sf::Keyboard::Key::G:       { buyCardByName("Gauss Cannon", shift); break; }
                case sf::Keyboard::Key::S:       { buyCardByName("Steelsplitter", shift); menuIndexChange = 1; break; }
                case sf::Keyboard::Key::T:       { buyCardByName("Tarsier", shift); break; }
                case sf::Keyboard::Key::R:       { buyCardByName("Rhino", shift); break; }
                case sf::Keyboard::Key::W:       { buyCardByName("Wall", shift); menuIndexChange = -1; break; }
                case sf::Keyboard::Key::Z:       { rewindToPreviousState(); break; }
                case sf::Keyboard::Key::M:       { toggleBool(m_drawMouseOver); break; }
                case sf::Keyboard::Key::Grave:   { toggleBool(m_drawDebugInfo); break; }
                case sf::Keyboard::Key::Enter:   { handleAIMenu(); break; }
                case sf::Keyboard::Key::Up:      { menuIndexChange = -1; break; }
                case sf::Keyboard::Key::Down:    { menuIndexChange =  1; break; }

                default:                    { break; }
            }

            // change the ai menu selected item based on the input above
            m_selectedPlayer[player] = (m_selectedPlayer[player] + (m_drawAIMenu ? menuIndexChange : 0));
            if (m_selectedPlayer[player] < 0) { m_selectedPlayer[player] += m_players[player].size(); }
            else { m_selectedPlayer[player] = m_selectedPlayer[player] % m_players[player].size(); }
        }

        if (const auto * mouseButton = event->getIf<sf::Event::MouseButtonPressed>())
        {
            auto mouse = m_view.windowToWorld(Vec2(mouseButton->position.x, mouseButton->position.y));

            // happens when the left mouse button is pressed
            if (mouseButton->button == sf::Mouse::Button::Left)
            {
                m_view.stopScroll();

                // determine which element of the gui was clicked, if any
                GUICard * guiCard = getClickedCard(mouse.x, mouse.y);
                GUICardBuyable * cardBuyable = guiCard ? NULL : getClickedCardBuyable(mouse.x, mouse.y);
                bool shift = sf::Keyboard::isKeyPressed(sf::Keyboard::Key::LShift);

                // if a card was clicked
                if (guiCard)
                {
                    Action a = guiCard->onClick(m_currentState);
                    a.setShift(shift);
                    if (m_currentState.isLegal(a)) { doGUIAction(a); }
                }
                // if a buyable card pane was clicked
                else if (cardBuyable != NULL)
                {
                    Action a = cardBuyable->onClick(m_currentState.getActivePlayer(), m_currentState.getActivePhase());
                    a.setShift(shift);
                    if (m_currentState.isLegal(a)) { doGUIAction(a); }
                }
            }

            // happens when the right mouse button is pressed
            if (mouseButton->button == sf::Mouse::Button::Right)
            {
                m_drag = { mouseButton->position.x, mouseButton->position.y };
                m_view.stopScroll();
            }
        }

        // happens when the mouse button is released
        if (const auto * mouseButton = event->getIf<sf::Event::MouseButtonReleased>())
        {
            if (mouseButton->button == sf::Mouse::Button::Left)  { }
            if (mouseButton->button == sf::Mouse::Button::Right) { m_drag = { -1, -1 }; }
        }

        if (const auto * mouseWheel = event->getIf<sf::Event::MouseWheelScrolled>())
        {
            double zoom = 1.0 - (0.2 * mouseWheel->delta);
            m_view.zoomTo(zoom, Vec2(mouseWheel->position.x, mouseWheel->position.y));
        }

        // happens whenever the mouse is being moved
        if (const auto * mouseMove = event->getIf<sf::Event::MouseMoved>())
        {
            auto world = m_view.windowToWorld(Vec2(mouseMove->position.x, mouseMove->position.y));
            m_mouseWorld = sf::Vector2f(world.x, world.y);

            // dragging with rmb
            if (m_drag.x != -1)
            {
                auto prev = m_view.windowToWorld(m_drag);
                auto curr = m_view.windowToWorld({ mouseMove->position.x, mouseMove->position.y });
                auto scroll = prev - curr;
                m_view.scroll(prev - curr);
                m_drag = { mouseMove->position.x, mouseMove->position.y };
            }

        }
    }
}

void GUIState_Play::toggleBool(bool & val)
{
    val = !val;
}

void GUIState_Play::buyCardByName(const std::string & name, bool shift)
{
    if (CardTypes::CardTypeExists(name))
    {
        Action buy(m_currentState.getActivePlayer(), ActionTypes::BUY, CardTypes::GetCardType(name).getID());
        buy.setShift(shift);
        doGUIAction(buy);
    }
}

GUICard * GUIState_Play::getClickedCard(const int x, const int y)
{
    GUICard * clicked = nullptr;
    int maxCardLayer = -1;
    for (CardID c(0); c<m_guiCards.size(); ++c)
    {
        // later cards are drawn on top
        if (m_guiCards[c].isClicked(x, y) && (!clicked || m_guiCards[c].getLayer() >= maxCardLayer))
        {
            clicked = &m_guiCards[c];
            maxCardLayer = m_guiCards[c].getLayer();
        }
    }
    
    return clicked;
}

GUICardBuyable * GUIState_Play::getClickedCardBuyable(const int x, const int y)
{
    GUICardBuyable * clicked = nullptr;
    int maxCardLayer = -1;
    for (CardID c(0); c<m_guiCardsBuyable.size(); ++c)
    {
        if (m_guiCardsBuyable[c].isClicked(x, y) && (!clicked || m_guiCardsBuyable[c].getLayer() > maxCardLayer))
        {
            clicked = &m_guiCardsBuyable[c];
            maxCardLayer = m_guiCardsBuyable[c].getLayer();
        }
    }

    return clicked;
}

// draws the large scale interface elements
void GUIState_Play::drawInterface()
{
    const sf::Vector2f BuyablePaneSize(200, 0);
    GUITools::DrawTexturedRect({0, 0}, sf::Vector2f(m_game.window().getSize()), "TexBG", sf::Color::White, &m_game.window()); // board bg
    GUITools::DrawRect(sf::Vector2f(0,0), sf::Vector2f(BuyablePaneSize.x, m_game.window().getSize().y), sf::Color::Black, &m_game.window()); // buy pane bg
    sf::Vector2f p1Origin = BuyablePaneSize;
    sf::Vector2f p2Origin(BuyablePaneSize.x, m_game.window().getSize().y/2);
    GUITools::DrawRect(p2Origin, sf::Vector2f(m_game.window().getSize().x-BuyablePaneSize.x, 3), sf::Color(127, 127, 127, 127), &m_game.window()); // horizontal board sep
    GUITools::DrawRect(p1Origin, sf::Vector2f(3, m_game.window().getSize().y), sf::Color(127, 127, 127, 64), &m_game.window()); // vertical buy sep
}

// draws resources, attack amounts, phase, etc
void GUIState_Play::drawInformation()
{
    // draw resource
    const sf::Vector2f BuyablePaneSize(200, 0);
    sf::Vector2f iconSize(32, 32);
    sf::Vector2f bigIconSize(64, 64);
    sf::Vector2f numberSize(iconSize.x/2, iconSize.y/2);
    sf::Vector2f diffSize((iconSize.x - numberSize.x) / 2, (iconSize.y - numberSize.y) / 2);
    sf::Vector2f buffer(10,-10);
    sf::Vector2f p1Origin = BuyablePaneSize;
    sf::Vector2f p2Origin(BuyablePaneSize.x, m_game.window().getSize().y/2);
    sf::Vector2f origin[2] = {BuyablePaneSize + sf::Vector2f(10, -10) + sf::Vector2f(0, m_game.window().getSize().y - iconSize.y), BuyablePaneSize + sf::Vector2f(10, 10)};

    int iconNum = 0;
    sf::Color white(255, 255, 255, 255);
    sf::Color white2(255, 255, 255, 127);
    sf::Color bg(0, 0, 0, 127);

    for (PlayerID player=0; player<2; ++player)
    {
        GUITools::DrawMana(m_currentState.getResources(player), origin[getSeat(player)], iconSize, numberSize, sf::Vector2f(10, 0), true, &m_game.window());
    }

    int phase = m_currentState.getActivePhase();
    PlayerID player = m_currentState.getActivePlayer();
    sf::Vector2f attackSize(300, 300);
    sf::Vector2f numSize(80, 80);
    sf::Vector2f midPoint(m_game.window().getSize().x/2 + BuyablePaneSize.x/2, m_game.window().getSize().y/2);
    if (phase == Phases::Breach || phase == Phases::Defense)
    {        
        HealthType attack = m_currentState.getAttack(player);
        if (phase == Phases::Defense)
        {
            midPoint = midPoint + sf::Vector2f(0, getSeat(player) ? midPoint.y/2 : -midPoint.y/2);
            attack = m_currentState.getAttack(m_currentState.getEnemy(player));
            GUITools::DrawTexturedRect(midPoint - sf::Vector2f(attackSize.x/2, attackSize.y/2), sf::Vector2f(attackSize.x, attackSize.y), "TexAttackBig", white, &m_game.window());
        }
        else
        {
            midPoint = midPoint + sf::Vector2f(0, getSeat(player) ? -midPoint.y/2 : midPoint.y/2);
            GUITools::DrawTexturedRect(midPoint - sf::Vector2f(attackSize.x/2, attackSize.y/2), sf::Vector2f(attackSize.x, attackSize.y), "TexAttackBigRed", white, &m_game.window());
        }

        const float numHeight = numSize.y/2;
        GUITools::DrawNumber(midPoint - sf::Vector2f(numSize.x/4 + GUITools::NumberWidth(attack, numHeight)/2, numHeight), numHeight, attack, white, &m_game.window());
    }

    // print status message
    sf::Vector2f space = getSeat(m_currentState.getActivePlayer()) != 0 ? sf::Vector2f(m_game.window().getSize().x/2 - 200, 8) : sf::Vector2f(m_game.window().getSize().x/2 - 200, m_game.window().getSize().y - 24);
    std::string status = "";

    if (m_currentState.isGameOver())
    {
        status = "GAME OVER";
    }
    else if (!isLocalTurn())
    {
        status = "OPPONENT'S TURN";
    }
    else if (m_currentState.isLegal(Action(m_currentState.getActivePlayer(), ActionTypes::END_PHASE, 0)))
    {
        status = m_currentState.getActivePhase() == Phases::Action ? "ACTION PHASE - PRESS SPACE TO END PHASE" : "PRESS SPACE TO CONFIRM END PHASE";
    }
    else
    {
        switch (m_currentState.getActivePhase())
        {
            case Phases::Defense: { status = "DEFENSE PHASE - ASSIGN BLOCKERS"; break; }
            case Phases::Breach:  { status = "BREACH PHASE - ASSIGN BREACH"; break; }
        }
    }

    GUITools::DrawString(space, status, sf::Color::White, &m_game.window(), 16);
    int spacing = 15;
    int top = 125;

    GUITools::DrawString(sf::Vector2f(5, m_game.window().getSize().y - top), "Enter: AI Menu" , sf::Color(127, 127, 127), &m_game.window());
    GUITools::DrawString(sf::Vector2f(5, m_game.window().getSize().y - top + 1*spacing),  "ESC:   Main Menu", sf::Color(127, 127, 127), &m_game.window());
    GUITools::DrawString(sf::Vector2f(5, m_game.window().getSize().y - top + 2*spacing),  "TAB:   Buy Pane", sf::Color(127, 127, 127), &m_game.window());
    GUITools::DrawString(sf::Vector2f(5, m_game.window().getSize().y - top + 3*spacing),  "Q:     Tap Drones", sf::Color(127, 127, 127), &m_game.window());
    GUITools::DrawString(sf::Vector2f(5, m_game.window().getSize().y - top + 4*spacing),  "Z:     Undo Action", sf::Color(127, 127, 127), &m_game.window());
    GUITools::DrawString(sf::Vector2f(5, m_game.window().getSize().y - top + 5*spacing),  "M:     Toggle Mouseover", sf::Color(127, 127, 127), &m_game.window());
    GUITools::DrawString(sf::Vector2f(5, m_game.window().getSize().y - top + 6*spacing),  "Tilde: Toggle Debug", sf::Color(127, 127, 127), &m_game.window());
}

// the attack the player will have on their next turn if the active player ends their turn now
HealthType GUIState_Play::getPredictedAttack(const PlayerID player)
{
    // this is slow, so only do it when the game has changed
    const uint64_t hash = m_currentState.getHash();
    if (!m_hasPrediction || m_predictionHash != hash)
    {
        GameState state(m_currentState);
        if (state.isTargetAbilityCardClicked())
        {
            // the turn can't end while a target is being chosen
            state.doAction(Action(state.getActivePlayer(), ActionTypes::UNDO_USE_ABILITY, state.getTargetAbilityCardClicked().getID()));
        }

        AITools::PredictEnemyNextTurn(state);
        m_predictedAttack = state.getAttack(player);
        m_predictionHash = hash;
        m_hasPrediction = true;
    }

    return m_predictedAttack;
}

// draws each player's attack across from the defense it has to get through
void GUIState_Play::drawAttackAndDefense()
{
    const float size = 84;
    const float numHeight = 30;
    const float gap = 14;
    const float left = 200 + 16;
    const float right = m_game.window().getSize().x - 16 - size;
    const float midY = m_game.window().getSize().y/2;
    const sf::Color white(255, 255, 255, 255);

    const auto draw = [&](const sf::Vector2f & pos, const std::string & texture, const int number, const bool predicted)
    {
        GUITools::DrawTexturedRect(pos, sf::Vector2f(size, size), texture, white, &m_game.window());

        const float width = GUITools::NumberWidth(number, numHeight);
        const sf::Vector2f numPos = pos + sf::Vector2f((size - width)/2, (size - numHeight)/2);
        GUITools::DrawNumber(numPos, numHeight, number, white, &m_game.window());

        if (predicted)
        {
            const float bracketWidth = GUITools::TextWidth("[", (int)numHeight);
            GUITools::DrawString(numPos - sf::Vector2f(bracketWidth, 4), "[", white, &m_game.window(), (int)numHeight);
            GUITools::DrawString(numPos + sf::Vector2f(width, -4), "]", white, &m_game.window(), (int)numHeight);
        }
    };

    for (PlayerID p(0); p < 2; ++p)
    {
        const bool top = getSeat(p) != 0;
        const float y = top ? midY - gap - size : midY + gap;

        // the attack is already known for the active player, and for the attacker while the other player defends
        const bool predicted = p != m_currentState.getActivePlayer() && m_currentState.getActivePhase() != Phases::Defense && !m_currentState.isGameOver();
        const HealthType attack = predicted ? getPredictedAttack(p) : m_currentState.getAttack(p);

        draw(sf::Vector2f(top ? left : right, y), "TexAttackBig", attack, predicted);
        draw(sf::Vector2f(top ? right : left, y), "TexDefenseBig", m_currentState.getTotalAvailableDefense(p), false);
    }
}

// draws all cards and buyable cards
void GUIState_Play::drawCards()
{
    // draw the live cards
    for (size_t i=0; i<m_guiCards.size(); i++)
    {
        m_guiCards[i].draw(i, m_currentState, false);
    }
    // draw the buyable cards
    for (CardID i(0); i<m_guiCardsBuyable.size(); ++i)
    {
        if (m_drawBaseSetCards && CardTypes::IsBaseSet(m_guiCardsBuyable[i].getType()))
        {
            m_guiCardsBuyable[i].draw(i, m_currentState, getSeat(0));
        }

        if (!m_drawBaseSetCards && !CardTypes::IsBaseSet(m_guiCardsBuyable[i].getType()))
        {
            m_guiCardsBuyable[i].draw(i, m_currentState, getSeat(0));
        }
    }
}

// draws debug info output from ai players
void GUIState_Play::drawDebugInfo()
{
    if (!m_drawDebugInfo) { return; }
    sf::Vector2f origins[2] = { sf::Vector2f(m_game.window().getSize().x - 300, (m_game.window().getSize().y / 2) + 20), sf::Vector2f(m_game.window().getSize().x - 300, 20)};

    std::stringstream ss[2];

    for (PlayerID p(0); p<2; ++p)
    {
        ss[p] << "Will Score : " << Eval::WillScoreSum(m_currentState, p) << "\n\n";
        ss[p] << m_aiDescription[p];

        GUITools::DrawString(origins[getSeat(p)], ss[p].str(), sf::Color::White, &m_game.window());
    }

    if (m_mouseOverCard)
    {
        const Card & card = *m_mouseOverCard->getCard();
        GUITools::DrawString({ 220, 20 }, "ID: " + std::to_string(card.getID()) + " " + card.toJSONString(true), sf::Color::White, &m_game.window());
    }
}

void GUIState_Play::drawTargetAbility()
{
    if (m_currentState.isTargetAbilityCardClicked() && m_pendingActions.empty() && isLocalTurn())
    {   
        GUICard * targetAbilityCard = NULL;

        // find the guicard corresponding to the target ability card that was clicked
        for (size_t i(0); i < m_guiCards.size(); ++i)
        {
            CardID guiCardID = m_guiCards[i].getCard()->getID();
            CardID targetAbilityCardID = m_currentState.getTargetAbilityCardClicked().getID();
            if (guiCardID == targetAbilityCardID)
            {
                targetAbilityCard = &m_guiCards[i];
                break;
            }
        }

        if (targetAbilityCard)
        {
            GUITools::DrawLine(targetAbilityCard->pos() + sf::Vector2f(55, 55), m_mouseWorld, sf::Color::Red, &m_game.window());
        }
    }
}

void GUIState_Play::drawMouseOverPanes()
{
    if (!m_drawMouseOver || m_drawAIMenu) { return; }

    // draw mouseover box
    if (m_mouseOverCard)
    {
        GUITools::DrawMouseOverPane(m_mouseOverCard->getCard()->getType(), m_mouseOverCard->pos(), GUICard::GetCardSize(), m_mouseOverCard->getCard(), &m_game.window());
    }
    else if (m_mouseOverCardBuyable)
    {
        GUITools::DrawMouseOverPane(m_mouseOverCardBuyable->getType(), m_mouseOverCardBuyable->pos(), sf::Vector2f(200, 60), nullptr, &m_game.window());
    }
}

void GUIState_Play::handleAIMenu()
{
    if (!m_drawAIMenu && (!isLocalTurn() || m_currentState.isGameOver())) { return; }

    // ai menu button clicked, so toggle it
    m_drawAIMenu = !m_drawAIMenu;
    // the selected name is set when the menu is drawn
    if (m_drawAIMenu || m_selectedPlayerName[m_currentState.getActivePlayer()].empty()) { return; }

    if (m_game.getAIMoveHandler())
    {
        m_game.getAIMoveHandler()(m_selectedPlayerName[m_currentState.getActivePlayer()]);
        return;
    }

    // do ai move: get the PlayerPtr associated with the currently highlighted player
    PlayerPtr ptr = AIParameters::Instance().getPlayer(m_currentState.getActivePlayer(), m_selectedPlayerName[m_currentState.getActivePlayer()]);
    Move move;
    ptr->getMove(m_currentState, move);
    m_aiDescription[m_currentState.getActivePlayer()] = ptr->getDescription();

    // test code I wanna leave here
    //bool shouldResign = shouldResign = AITools::PlayerShouldResign(m_currentState, player);
    //std::cout << move.toString() << "\n";
    //std::cout << "Player Resign: " << (shouldResign ? "true" : "false") << "\n";
    // get the click string associated with that move & convert that click string back to a move to test (used by old ai for testing)
    //const std::string moveClickString = AITools::GetClickString(move, m_currentState);
    //const Move & convertedMove = AITools::GetMoveFromClickString(moveClickString, m_currentState.getActivePlayer(), m_currentState);
    //std::cout << AITools::GetClickString(convertedMove, m_currentState);

    doGUIMove(move);
}

void GUIState_Play::drawAIMenu()
{
    if (!m_drawAIMenu) { return; }

    int fontSize = 18;
    int fontVertSpacing = 20;
    sf::Vector2f size(700, 40 + m_players[0].size() * fontVertSpacing + 100);
    auto windowSize = m_game.window().getSize();

    sf::Vector2f pos(windowSize.x/2 - size.x/2, windowSize.y/2 - size.y/2);
    const PlayerID player(m_currentState.getActivePlayer());
    GUITools::DrawRect(pos, size, sf::Color(0, 0, 0, 230), &m_game.window());
    std::stringstream ss;
    ss << "Select AI to Move for Player ID " << (int)m_currentState.getActivePlayer() << "  " << (getSeat(player) ? "(Top)" : "(Bottom)");
    GUITools::DrawString(pos + sf::Vector2f(25, 20), ss.str(), sf::Color::Yellow, &m_game.window(), fontSize);

    size_t index = 0;
    std::map<std::string, PlayerPtr>::iterator it;
    for (it = m_players[player].begin(); it != m_players[player].end(); it++)
    {
        std::stringstream ss;
        ss << (index < 10 ? "0" : "") << (index)<< ": " << (*it).first;

        if (index == m_selectedPlayer[player])
        {
            GUITools::DrawString(pos + sf::Vector2f(25, 60 + index * fontVertSpacing), ss.str(), player ? sf::Color::Red : sf::Color::Green, &m_game.window(), fontSize);
            m_selectedPlayerName[player] = (*it).first;
                
            std::string header = it->first + " Description:\n";
            GUITools::DrawString(pos + sf::Vector2f(330, 60), header, player ? sf::Color::Red : sf::Color::Green, &m_game.window(), fontSize);
            GUITools::DrawString(pos + sf::Vector2f(330, 80), it->second->getDescription(), sf::Color::White, &m_game.window(), fontSize);
        }
        else
        {
            GUITools::DrawString(pos + sf::Vector2f(25, 60 + index * fontVertSpacing), ss.str(), sf::Color::White, &m_game.window(), fontSize);
        }

        ++index;
    }
}

void GUIState_Play::drawWinner()
{
    if (!m_currentState.isGameOver()) { return; }

    const PlayerID winner = m_currentState.winner();
    std::string text = "DRAW";
    if (winner < 2)
    {
        const bool hotSeat = m_local[0] == m_local[1];
        text = hotSeat ? "PLAYER " + std::to_string(winner + 1) + " WINS" : (m_local[winner] ? "YOU WIN" : "YOU LOSE");
    }

    const auto windowSize = m_game.window().getSize();
    const int fontSize = 64;
    const sf::Vector2f textSize(GUITools::TextWidth(text, fontSize), fontSize * 1.2f);
    const sf::Vector2f mid(windowSize.x/2 + 100, windowSize.y/2);
    GUITools::DrawRect(mid - sf::Vector2f(textSize.x/2 + 40, textSize.y/2 + 20), textSize + sf::Vector2f(80, 40), sf::Color(0, 0, 0, 230), &m_game.window());
    GUITools::DrawString(mid - sf::Vector2f(textSize.x/2, textSize.y/2), text, sf::Color::Yellow, &m_game.window(), fontSize);
}

// renders the scene
void GUIState_Play::sRender()
{
    // switch to world view to draw things in world coordinates
    m_game.window().clear();
    m_game.window().setView(m_view.getSFMLView());
        
    // render all the relevant game information
    drawInterface();
    drawCards();
    drawAttackAndDefense();
    drawInformation();
    drawAIMenu();
    drawDebugInfo();
    drawTargetAbility();
    drawWinner();
    drawMouseOverPanes();

    // swap the buffers and draw the frame
    m_game.window().display();
}
