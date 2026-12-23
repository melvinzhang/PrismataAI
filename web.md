# Plan: play in the browser against the AI or a friend (share link)

## Goal
- **Against the AI:** open the site, pick a difficulty and play. The AI replies on its own.
- **Against a friend:** the host shares a link like `site/#room=abc123` and the friend joins over WebRTC. Both browsers run the same engine and send each other only their actions.
- **Reuse the existing code:** compile `source/engine`, `source/ai` and `source/gui` to WebAssembly rather than rewriting them.

## Design
- **One code path for opponents.** The AI and a remote friend are both a source of actions for one player. The AI runs in a Web Worker, the friend is on a data channel.
- **Sync by replay, not by state JSON.** A game is `{seed, state name, action list}`. Each side seeds `Random`, calls `getState(name)` and applies the actions in order. The worker, a joining friend and a reconnecting friend all use this.
  - `toJSONString()` -> `initFromJSON()` can't be used for this. The JSON leaves out card IDs, the turn number and a half-finished target ability, and loading it re-runs the start of the phase. Actions refer to cards by ID, so the two sides could disagree after a resync.
- **Keep `source/gui`.** It uses a small part of SFML: rectangles, text, textures, one line, a view, and keyboard/mouse events. A small set of replacement `SFML/*.hpp` headers that draw to a canvas should let most of it compile unchanged. This replaces the raylib/SDL2 port and the TypeScript rewrite considered earlier.

## Phase 1: engine and AI in WebAssembly (no graphics) - done
- Install Emscripten (`apt install emscripten`), then `./build_web.sh` writes `prismata.js` and `prismata.wasm` to `build/cmake-web/web`. Single-threaded, with C++ exceptions on because the searches throw to stop at a time or node limit.
- The config and starting states are embedded in the wasm file.
- `source/ai/GameSession` holds a game (seed, state name, actions, undo). `source/web/bindings.cpp` is the API JavaScript calls: new game, apply action, undo, get AI move.
- `RootParallelAI` runs its searches one after another on the web and splits its time limit between them.
- `node source/web/test.js` plays full AI vs AI games and replays each one in a fresh engine.
- Search speed is about the same as the native build. The AI can pick a different one of several equivalent cards than the native build does, because `std::sort` orders ties differently. This doesn't affect replay between browsers, which all run the same wasm file.

## Phase 2: replay and sync - done
- An action is sent as the text `player type id target shift`. `prismata_actions` returns the whole game this way, and `prismata_load_game` rebuilds it from the seed, state name and actions.
- `prismata_hash` covers everything that affects the rest of the game, including card IDs, the turn number and a half-finished target ability.
- `prismata_apply_action` is safe to call with text from another player. It rejects malformed text and card IDs that don't exist, then checks `isLegal`.
- It accepts any legal action for the active player, whoever sent it. Phase 5 must check that a friend only sends actions for their own side.
- Engine bugs fixed along the way:
  - `Random::Seed` gave different numbers the first time it was used, so the same seed could give different cards.
  - Shift-clicking an ability that creates cards read freed memory.
  - A player could undo the opponent's abilities, chills and breaches, or attack a frontline card that was already dead.
- `node source/web/test.js` also sends random actions and undos to two engines and compares their hashes after each one.

## Phase 3: interface in the browser - done
- Run `./build_web.sh`, then `python3 -m http.server -d build/cmake-web/web` and open http://localhost:8000. That folder is the whole site.
- `source/web/sfml` holds the replacement for the parts of SFML that `source/gui` uses, drawing to a canvas. The desktop and web versions share all the GUI code. Images load the first time they are drawn.
- Text uses the visitor's own fonts: Consolas if they have it, otherwise the browser's monospace font. Widths differ, so measure text with `GUITools::TextWidth`.
- The board is always 1600x900 and scaled to fit the page. The buttons in `index.html` send the same key presses as the keyboard.
- `prismata_gui_show_game` shows the current game and is told which players are local. The GUI ignores input during a turn that isn't local, and draws the local player at the bottom. The other player's actions go in through `prismata_apply_action`, and the GUI picks them up on the next frame.
- AI moves from the AI menu play one action at a time on a timer.
- Hovering over a unit explains it in words. `DrawMouseOverPane` in `source/gui/GUITools.cpp` writes the text from the card library, so it follows changes to the cards. The layout follows the cards on prismata.net/units. M turns it off.
- The GUI shows the winner, and numbers above 20, which used to be shown wrong or crash.

## Phase 4: play against the AI - done
- The start screen in `index.html` replaces the desktop menu: opponent, units and who goes first. Playing both sides is still possible.
- The difficulties are `EasyAI`, `MediumAI`, `ExpertAI`, `HardAI` and `HardestAI`. The last three think for up to 1, 3 and 7 seconds.
- `source/web/ai-worker.js` computes moves in a Web Worker with its own copy of the engine. It gets the seed, state name and actions, and rebuilds the game from them.
- `source/web/main.js` asks for a move when the AI's turn starts, then applies it one action at a time.
- Undo goes back to the player's last action, skipping the AI's turn (`takeBackTurns` in `prismata_gui_show_game`). Phase 5 must pass false.
- If the game changes while the AI is thinking, its move is dropped and the worker is replaced, because a search can't be interrupted.
- The AI menu (Enter) uses the same worker. Phase 5 should decide whether it is allowed against a friend.

## Phase 5: play a friend by link - done
- Choose "A friend, by link" on the start screen and send the link. `source/web/link.js` has the protocol, described at the top.
- Trystero connects the players. It finds the other player through public Nostr relays, which only see encrypted connection details. The game itself goes directly between the browsers. It is only loaded for games against a friend.
- `source/web/vendor/trystero.js` is a fixed version, so building doesn't need npm. `trystero.txt` says how to update it.
- The link has a random room ID and the host's ID. Trystero verifies IDs, so nobody else can act as the host.
- The host's browser holds the game and saves it in local storage. Either player can refresh, and the host can return with the back button. Games are kept for 30 days.
- Each side checks what it receives: the right player, legal, and leading to the same state hash. If not, the host sends the whole game again.
- A room has one guest. Others are told it is full, but can take the seat once the guest has left.
- Both sides must have the same `prismata.wasm`, compared by its hash. Increase `PROTOCOL` in `link.js` when the messages change.
- Undo only works during your own turn, and the AI menu is turned off.
- The board is covered while the players aren't connected.
- Browsers only allow this on https addresses and on localhost.
- Games against the AI are saved too, and continue after a refresh.

## Phase 6: hosting and polish
- Hosting on GitHub Pages. `.github/workflows/web.yml` builds, tests and publishes the site on every push to `web`. The link only works for a friend once the site is hosted.
- A TURN relay (Cloudflare or metered.ca) for strict networks, passed as `turnConfig` in `joinRoom`. Its passwords should be short-lived, which needs a small server function.
- The license is CC BY-NC-SA: keep the site non-commercial. Both dialogs in `index.html` show the attribution, and `licenses.html` has all the licenses. The build writes it with `source/web/licenses.py`, which reads the license texts from the libraries. Libraries in `source/web/vendor` are listed from their `.txt` file, which needs a `<name> license:` line, the link and the license text. Update the script for other libraries.
- Optional: touch and small-screen layout, turn timer, chat, rematch.

## Risks
- The AI thinks for a fixed time, so it plays weaker on slower devices such as phones.
- Without a TURN server, some players won't be able to connect: about 10-15% of networks, according to Trystero.
- The public Nostr relays are run by volunteers. Trystero uses 5 at once, from a built-in list that can go out of date.
