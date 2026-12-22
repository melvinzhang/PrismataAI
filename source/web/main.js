// The page around the game: start screen, buttons and AI opponent. link.js is for playing a friend.

const ACTION_DELAY_MS = 200; // between the actions of an AI move

const $ = id => document.getElementById(id);
const canvas = $('canvas');
const dialog = $('start');
const form = dialog.querySelector('form');

let engine;         // the wasm module
let game = null;    // { seed, state, ai, local }, where ai is { name, player } or null. See startGame.
let savedHash = ''; // state of the game when it was last saved
let job = null;     // the AI move being computed or played: { id, hash, move, next }, where move is null until it is known
let worker = null;
let lastJobId = 0;

const call = (name, type, ...args) =>
    engine.ccall('prismata_' + name, type, args.map(a => typeof a === 'string' ? 'string' : 'number'), args);

function fail(e) {
    console.error(e);
    $('message').textContent = 'Something went wrong. Reload the page to try again.';
}

function startWorker() {
    worker = new Worker('ai-worker.js');
    worker.onerror = e => stopAI(e.message);
    worker.onmessage = ({ data }) => {
        if (data.id !== job?.id) { return; }
        if (data.error) { stopAI(data.error); return; }
        job.move = data.move;
        job.next = performance.now() + ACTION_DELAY_MS;
    };
}

function stopAI(e) {
    fail(e);
    game = null;
    cancelJob();
}

function cancelJob() {
    // a search can't be interrupted, so replace the worker
    if (job && !job.move) {
        worker.terminate();
        startWorker();
    }
    job = null;
}

// has the AI play the rest of the active player's turn
function requestMove(ai) {
    if (!game || job) { return; }
    job = { id: ++lastJobId, hash: call('hash', 'string'), move: null };
    worker.postMessage({ id: job.id, seed: game.seed, state: game.state, actions: call('actions', 'string'), ai });
}

function update() {
    if (game) {
        // the player took something back, or acted before the AI did
        if (job && job.hash !== call('hash', 'string')) { cancelJob(); }

        if (job?.move && performance.now() >= job.next) { playNextAction(); }

        if (link) { sendChange(link); }
        if (savedHash !== call('hash', 'string')) { saveGame(); }

        const isAITurn = game?.ai?.player === call('active_player', 'number') && !call('is_game_over', 'boolean');
        if (isAITurn && !job) { requestMove(game.ai.name); }
    }
    const thinking = job && !job.move ? 'AI is thinking…' : '';
    if ($('thinking').textContent !== thinking) { $('thinking').textContent = thinking; }
}

function playNextAction() {
    const isOpponent = game.ai?.player === call('active_player', 'number');
    const action = job.move.shift();
    if (action !== undefined && call('apply_action', 'boolean', action)) {
        job.hash = call('hash', 'string');
        job.next = performance.now() + ACTION_DELAY_MS;
        if (!job.move.length) { job = null; }
    } else if (isOpponent) {
        stopAI('The AI has no legal move: ' + action); // asking again would give the same answer
    } else {
        job = null; // "Human" in the AI menu has no moves
    }
}

const randomSeed = () => crypto.getRandomValues(new Uint32Array(1))[0];

// which player to be, from the "first turn" setting
const choosePlayer = (first, seed) => first === '' ? seed & 1 : Number(first);

function newGame({ opponent, state, first }) {
    const seed = randomSeed();
    const local = opponent ? choosePlayer(first, seed) : null;
    closeLink();
    startGame({ seed, state, ai: opponent ? { name: opponent, player: 1 - local } : null, local });
    saveGame();
}

// local is the player on this page, or null for both. actions continues an earlier game.
// false if the actions don't fit, in which case nothing changes
function startGame({ seed, state, ai, local }, actions = '') {
    if (!call('load_game', 'boolean', seed, state, actions)) { return false; }

    cancelJob();
    game = { seed, state, ai, local };
    // taking back a turn is only for games without another person
    call('gui_show_game', null, local !== 1, local !== 0, !isFriendGame());
    $('ai-move').hidden = isFriendGame();
    canvas.style.visibility = ''; // hidden until now, because the desktop menu is behind the first start screen
    return true;
}

const isFriendGame = () => game !== null && !game.ai && game.local !== null;

// local storage can be full or turned off, and then a refresh loses the game
function save(key, value) {
    try { localStorage.setItem(key, JSON.stringify({ ...value, time: Date.now() })); } catch (e) { console.warn(e); }
}

function load(key) {
    try { return JSON.parse(localStorage.getItem(key)); } catch (e) { console.warn(e); return null; }
}

function removeOldGames() {
    try {
        for (const key of Object.keys(localStorage)) {
            if (key.startsWith('prismata-') && !(load(key)?.time > Date.now() - KEEP_MS)) { localStorage.removeItem(key); }
        }
    } catch (e) { console.warn(e); }
}

function saveGame() {
    savedHash = call('hash', 'string');
    const actions = call('actions', 'string');
    if (!link) { save('prismata-game', { game, actions }); }
    // the guest gets the game from the host
    else if (link.isHost) { save(linkKey(link), { game, actions, identity: link.identity, player: link.player }); }
}

function showStart() {
    $('resume').hidden = !game && !link;
    if (!dialog.open) { dialog.showModal(); }
}

function setUpStart() {
    for (const name of call('state_names', 'string').split('\n')) {
        const extra = name.match(/^Base \+ (\d+)$/)?.[1];
        const label = extra ? `Base set and ${extra} random units` : name;
        form.elements.state.add(new Option(label, name, name === 'Base + 8', name === 'Base + 8'));
    }

    const showFirst = () => { form.elements.first.disabled = !form.elements.opponent.value; };
    form.elements.opponent.addEventListener('change', showFirst);
    showFirst();

    form.addEventListener('submit', e => {
        const settings = {
            opponent: form.elements.opponent.value,
            state: form.elements.state.value,
            first: form.elements.first.value,
        };
        if (settings.opponent === 'friend') {
            e.preventDefault(); // takes a moment, and closes the dialog itself
            hostGame(settings);
        } else {
            newGame(settings);
        }
    });
    $('resume').addEventListener('click', () => dialog.close());
    // Escape closes the dialog, but there has to be a game to go back to
    dialog.addEventListener('close', () => {
        if (!game && !link) { showStart(); }
        else if (!linkDialog.open) { canvas.focus(); }
    });
}

function setUpControls() {
    // runs before the game's own listener
    window.addEventListener('keydown', e => {
        if (dialog.open || linkDialog.open || e.key === 'Enter' && isFriendGame()) {
            e.stopPropagation(); // no AI menu against a friend
        } else if (e.key === 'Escape') {
            e.preventDefault();
            e.stopPropagation();
            showStart();
        }
    }, { capture: true });

    $('menu').addEventListener('click', showStart);

    // the numbers are positions in sf::Keyboard::Key
    for (const button of document.querySelectorAll('[data-key]')) {
        button.addEventListener('click', e => {
            engine._sfml_push_event(0, Number(button.dataset.key), 0, 0, e.shiftKey);
            canvas.focus(); // so that keys go to the game again
        });
    }
}

window.addEventListener('error', e => fail(e.error ?? e.message));

async function start() {
    const response = await fetch('prismata.wasm');
    if (!response.ok) { throw new Error('Could not load the game: ' + response.status); }
    const wasmBinary = await response.arrayBuffer();
    if (isSecureContext) {
        const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', wasmBinary));
        buildID = PROTOCOL + '-' + Array.from(digest.slice(0, 8), b => b.toString(16).padStart(2, '0')).join('');
    }

    engine = await createPrismata({ canvas, wasmBinary, onAIMove: requestMove, print() {}, printErr: text => console.warn(text) });
    engine._prismata_init();
    startWorker();
    setUpStart();
    setUpControls();
    setUpLink();
    removeOldGames();
    engine._prismata_gui_start();
    $('message').textContent = '';
    // not requestAnimationFrame, which stops while the page is in the background
    setInterval(update, 50);

    const address = location.hash.match(/^#(host|join)=(\w+)\.(\w+)$/);
    const saved = load('prismata-game');
    if (address) {
        openLink(...address.slice(1));
    } else if (!saved || !startGame(saved.game, saved.actions) || call('is_game_over', 'boolean')) {
        showStart();
    }
}

// once link.js is loaded too
window.addEventListener('DOMContentLoaded', () => start().catch(fail));
