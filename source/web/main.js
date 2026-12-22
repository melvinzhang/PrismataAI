// The page around the game: start screen, buttons and AI opponent

const ACTION_DELAY_MS = 200; // between the actions of an AI move

const $ = id => document.getElementById(id);
const canvas = $('canvas');
const dialog = $('start');
const form = dialog.querySelector('form');

let engine;         // the wasm module
let game = null;    // { seed, state, ai }, where ai is { name, player } or null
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

function newGame({ opponent, state, first }) {
    const seed = crypto.getRandomValues(new Uint32Array(1))[0];
    const human = first === '' ? seed & 1 : Number(first);
    cancelJob();
    if (!call('new_game', 'boolean', seed, state)) { throw new Error('No such state: ' + state); }

    game = { seed, state, ai: opponent ? { name: opponent, player: 1 - human } : null };
    const isLocal = p => p !== game.ai?.player;
    call('gui_show_game', null, isLocal(0), isLocal(1), true);
    canvas.style.visibility = ''; // hidden until now, because the desktop menu is behind the first start screen
}

function showStart() {
    $('resume').hidden = !game;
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

    form.addEventListener('submit', () => newGame({
        opponent: form.elements.opponent.value,
        state: form.elements.state.value,
        first: form.elements.first.value,
    }));
    $('resume').addEventListener('click', () => dialog.close());
    // Escape closes the dialog, but there has to be a game to go back to
    dialog.addEventListener('close', () => game ? canvas.focus() : showStart());
}

function setUpControls() {
    // runs before the game's own listener
    window.addEventListener('keydown', e => {
        if (dialog.open) {
            e.stopPropagation();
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
window.addEventListener('unhandledrejection', e => fail(e.reason));

createPrismata({ canvas, onAIMove: requestMove, print() {}, printErr: text => console.warn(text) }).then(module => {
    engine = module;
    engine._prismata_init();
    startWorker();
    setUpStart();
    setUpControls();
    engine._prismata_gui_start();
    $('message').textContent = '';
    showStart();
    // not requestAnimationFrame, which stops while the page is in the background
    setInterval(update, 50);
});
