// Tests the WebAssembly engine and AI in Node: node source/web/test.js (after ./build_web.sh)
// Each job runs in its own worker thread, a few at a time so the time limits stay meaningful.

const { Worker, isMainThread, parentPort, workerData } = require('worker_threads');
const assert = require('assert');
const os = require('os');
const path = require('path');

const BUILD = path.join(__dirname, '../../build/cmake-web/web/prismata.js');
const MAX_TURNS = 300;

async function load() {
    const errors = [];
    const module = await require(BUILD)({ print() {}, printErr: text => errors.push(text) });
    const call = (name, type, ...args) =>
        module.ccall('prismata_' + name, type, args.map(a => typeof a === 'string' ? 'string' : 'number'), args);
    const engine = {
        init: () => call('init', null),
        stateNames: () => call('state_names', 'string').split('\n'),
        playerNames: () => call('player_names', 'string').split('\n'),
        newGame: (seed, state) => call('new_game', 'boolean', seed, state),
        apply: action => call('apply_action', 'boolean', ...action),
        undo: () => call('undo', 'boolean'),
        aiMove: name => call('ai_move', 'string', name).split('\n').filter(Boolean).map(l => l.split(' ').map(Number)),
        numActions: () => call('num_actions', 'number'),
        activePlayer: () => call('active_player', 'number'),
        turn: () => call('turn_number', 'number'),
        isOver: () => call('is_game_over', 'boolean'),
        winner: () => call('winner', 'number'),
        json: () => call('state_json', 'string'),
        // engine asserts only print, so check that nothing was printed
        checkNoErrors: () => assert.deepStrictEqual(errors, []),
    };
    engine.init();
    return engine;
}

const jobs = {
    async basics() {
        const a = await load(), b = await load();
        assert(a.stateNames().includes('Base + 8'));
        assert(a.playerNames().includes('HardestAI'));

        assert.strictEqual(a.newGame(1, 'No such state'), false);
        for (const state of a.stateNames()) {
            assert(a.newGame(7, state) && b.newGame(7, state));
            assert.strictEqual(a.json(), b.json(), 'same seed, same state');
        }

        a.newGame(1, 'Base + 8');
        b.newGame(2, 'Base + 8');
        assert.notStrictEqual(a.json(), b.json(), 'different seed, different cards');

        const start = a.json();
        assert.strictEqual(a.undo(), false);
        assert.strictEqual(a.apply([1, 2, 0, 0, 0]), false, 'only the active player can act');
        assert.strictEqual(a.json(), start);
        assert.deepStrictEqual(a.aiMove('No such AI'), []);

        const move = a.aiMove('Playout');
        assert.strictEqual(a.json(), start, 'computing a move changes nothing');
        const states = move.map(action => { const s = a.json(); assert(a.apply(action)); return s; });
        assert.strictEqual(a.activePlayer(), 1);
        while (states.length) { assert(a.undo()); assert.strictEqual(a.json(), states.pop()); }
        assert.strictEqual(a.numActions(), 0);
        a.checkNoErrors();
        b.checkNoErrors();
        return 'ok';
    },

    // plays AI vs AI (after some quick opening turns by the Playout AI), then replays the actions in a second engine
    async play({ ai, state, seed, opening = 0, maxTurns = MAX_TURNS, mustFinish = true }) {
        const engine = await load();
        assert(engine.newGame(seed, state));
        const actions = [], times = [];
        let turns = 0;
        for (; !engine.isOver() && turns < maxTurns; turns++) {
            const start = performance.now();
            const move = engine.aiMove(turns < opening ? 'Playout' : ai);
            if (turns >= opening) { times.push(performance.now() - start); }
            assert(move.length > 0, `empty move on turn ${turns}`);
            for (const action of move) {
                assert(engine.apply(action), `illegal action ${action} on turn ${turns}`);
                actions.push(action);
            }
        }
        if (mustFinish) { assert(engine.isOver(), `not over after ${turns} turns`); }
        if (engine.isOver()) { assert([0, 1].includes(engine.winner())); }
        engine.checkNoErrors();

        const replay = await load();
        assert(replay.newGame(seed, state));
        actions.forEach(action => assert(replay.apply(action)));
        assert.strictEqual(replay.json(), engine.json(), 'replay differs');
        assert.strictEqual(replay.turn(), engine.turn());
        replay.checkNoErrors();

        const mean = times.reduce((x, y) => x + y, 0) / times.length;
        return `${turns} turns, winner ${engine.isOver() ? engine.winner() : '-'}, `
             + `ms/turn mean ${mean.toFixed(1)} max ${Math.max(...times).toFixed(0)}`;
    },
};

const FAST = ['Playout', 'MediumAI', 'EasyAI', 'RandomAI'];
const SEARCH = ['ExpertAI', 'PGSAI', 'RobustAI'];
const SLOW = ['HardAI', 'HardAIUCT', 'RootParallelAI', 'HardestAI', 'HardestAIUCT'];
const list = [
    ...SEARCH.map(ai => ['play', { ai, state: 'Base + 8', seed: 11 }]),
    // the slow ones think for 3 or 7 seconds a turn, so try a few turns early on and in the middle of a game
    ...SLOW.flatMap(ai => [0, 16].map(opening =>
        ['play', { ai, state: 'Base + 8', seed: 12, opening, maxTurns: opening + 3, mustFinish: false }])),
    ['basics', {}],
    ...FAST.flatMap(ai => ['Base Set', 'Base + 8', 'Base + 10'].flatMap(state =>
        [1, 2, 3].map(seed => ['play', { ai, state, seed }]))),
];

if (!isMainThread) {
    jobs[workerData[0]](workerData[1]).then(r => parentPort.postMessage(r));
} else {
    let failed = 0;
    const next = async () => {
        while (list.length) {
            const job = list.shift();
            const name = job[0] + ' ' + Object.values(job[1]).join(' ');
            await new Promise(resolve => {
                const worker = new Worker(__filename, { workerData: job });
                worker.on('message', r => { console.log(`PASS ${name}: ${r}`); });
                worker.on('error', e => { failed++; console.log(`FAIL ${name}: ${e.message.slice(0, 600)}`); });
                worker.on('exit', resolve);
            });
        }
    };
    const workers = Math.max(1, Math.min(8, os.cpus().length >> 1));
    Promise.all(Array.from({ length: workers }, next)).then(() => {
        console.log(failed ? `${failed} failed` : 'All passed');
        process.exit(failed ? 1 : 0);
    });
}
