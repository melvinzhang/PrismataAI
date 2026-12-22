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
        loadGame: (seed, state, actions) => call('load_game', 'boolean', seed, state, actions),
        apply: action => call('apply_action', 'boolean', action),
        undo: () => call('undo', 'boolean'),
        aiMove: name => call('ai_move', 'string', name).split('\n').filter(Boolean),
        actions: () => call('actions', 'string'),
        hash: () => call('hash', 'string'),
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

        a.newGame(5, 'Base + 8');
        const first = a.hash();
        a.aiMove('MediumAI');
        a.newGame(5, 'Base + 8');
        assert.strictEqual(a.hash(), first, 'the seed alone decides the cards');

        a.newGame(1, 'Base + 8');
        b.newGame(2, 'Base + 8');
        assert.notStrictEqual(a.json(), b.json(), 'different seed, different cards');

        const start = a.json();
        assert.strictEqual(a.undo(), false);
        assert.strictEqual(a.apply('1 2 0 0 0'), false, 'only the active player can act');
        assert.strictEqual(a.json(), start);
        assert.deepStrictEqual(a.aiMove('No such AI'), []);

        const move = a.aiMove('Playout');
        assert.strictEqual(a.json(), start, 'computing a move changes nothing');
        const states = move.map(action => { const s = a.hash(); assert(a.apply(action)); return s; });
        assert.strictEqual(a.activePlayer(), 1);
        while (states.length) { assert(a.undo()); assert.strictEqual(a.hash(), states.pop()); }
        assert.strictEqual(a.numActions(), 0);
        a.checkNoErrors();
        b.checkNoErrors();
        return 'ok';
    },

    // plays AI vs AI (after some quick opening turns by the Playout AI), then replays the actions in a second engine
    async play({ ai, state, seed, opening = 0, maxTurns = MAX_TURNS, mustFinish = true }) {
        const engine = await load();
        assert(engine.newGame(seed, state));
        const times = [];
        let turns = 0;
        for (; !engine.isOver() && turns < maxTurns; turns++) {
            const start = performance.now();
            const move = engine.aiMove(turns < opening ? 'Playout' : ai);
            if (turns >= opening) { times.push(performance.now() - start); }
            assert(move.length > 0, `empty move on turn ${turns}`);
            for (const action of move) {
                assert(engine.apply(action), `illegal action ${action} on turn ${turns}`);
            }
        }
        if (mustFinish) { assert(engine.isOver(), `not over after ${turns} turns`); }
        if (engine.isOver()) { assert([0, 1].includes(engine.winner())); }
        engine.checkNoErrors();

        const replay = await load();
        assert(replay.loadGame(seed, state, engine.actions()));
        assert.strictEqual(replay.hash(), engine.hash(), 'replay differs');
        replay.checkNoErrors();

        const mean = times.reduce((x, y) => x + y, 0) / times.length;
        return `${turns} turns, winner ${engine.isOver() ? engine.winner() : '-'}, `
             + `ms/turn mean ${mean.toFixed(1)} max ${Math.max(...times).toFixed(0)}`;
    },

    // text that a broken or cheating player could send
    async badInput() {
        const engine = await load();
        engine.newGame(1, 'Base + 8');
        const drone = engine.aiMove('Playout').find(a => a.startsWith('0 0 '));
        assert(engine.apply(drone));
        const hash = engine.hash(), actions = engine.actions();

        const bad = ['', ' ', 'x', '0', '0 2', '0 2 0 0', '0 2 0 0 0 0', '0 2 0 0 0 ', ' 0 2 0 0 0', '0 2 0 0 0\n', '0  2 0 0 0',
            '0 2 0 0 2', '-1 2 0 0 0', '256 2 0 0 0', '0 258 0 0 0', '00 2 0 0 0', '0 2 0 0 1e0', '0x0 2 0 0 0', '2 2 0 0 0',
            '4294967296 2 0 0 0', '1 2 0 0 0'];
        for (const id of [1000, 65536, 2147483647, 4294967295, -1]) {
            for (let type = 0; type < 20; type++) { if (type !== 2) { bad.push(`0 ${type} ${id} 0 0`, `0 ${type} 0 ${id} 0`); } }
        }
        for (const text of bad) {
            // some of these are legal actions with an unused target, which does no harm
            if (engine.apply(text)) { assert(/^0 \d+ 0 \d+ 0$/.test(text), text); engine.undo(); }
            assert.strictEqual(engine.hash(), hash, text);
        }

        assert.strictEqual(engine.loadGame(1, 'Base + 8', actions + '\n0 0 9999 0 0'), false);
        assert.strictEqual(engine.loadGame(1, 'No such state', actions), false);
        assert.strictEqual(engine.hash(), hash, 'a failed load keeps the current game');

        // the opponent's cards can't be untapped
        while (engine.activePlayer() === 0) { assert(engine.apply('0 2 0 0 0')); }
        assert.strictEqual(engine.apply(drone.replace(/^0 0/, '1 9')), false);
        engine.checkNoErrors();
        return `${bad.length} rejected or harmless`;
    },

    // sends random actions and undos to two engines, which must agree after every one
    async fuzz({ seed, games }) {
        const a = await load(), b = await load();
        let state = seed, sent = 0, applied = 0, undone = 0, finished = 0;
        const random = n => (state = (Math.imul(state, 1103515245) + 12345) >>> 0, (state >>> 8) % n);

        for (let game = 0; game < games; game++) {
            const name = game % 2 ? 'Base + 10' : 'Base + 8';
            assert(a.newGame(seed * 1000 + game, name) && b.newGame(seed * 1000 + game, name));
            for (let step = 0; step < 15000 && !a.isOver(); step++) {
                if (random(400) === 0) {
                    assert.strictEqual(a.undo(), b.undo());
                    undone++;
                } else {
                    const type = random(60) === 0 ? 2 : random(13);
                    const player = random(20) === 0 ? 1 - a.activePlayer() : a.activePlayer();
                    const action = `${player} ${type} ${random(type === 1 ? 130 : 60)} ${random(60)} ${random(3) ? 0 : 1}`;
                    const legal = a.apply(action);
                    assert.strictEqual(b.apply(action), legal, action);
                    sent++;
                    applied += legal;
                    if (!legal) { continue; }
                }
                assert.strictEqual(a.hash(), b.hash());
            }
            finished += a.isOver();
            const hash = a.hash();
            assert(b.loadGame(seed * 1000 + game, name, a.actions()));
            assert.strictEqual(b.hash(), hash, 'replay differs');
        }
        a.checkNoErrors();
        b.checkNoErrors();
        return `${sent} sent, ${applied} applied, ${undone} undone, ${finished}/${games} games finished`;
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
    ['badInput', {}],
    ...[1, 2, 3, 4].map(seed => ['fuzz', { seed, games: 20 }]),
    ...FAST.flatMap(ai => ['Base Set', 'Base + 8', 'Base + 10'].flatMap(state =>
        // random play can reach a position where neither side makes progress
        [1, 2, 3].map(seed => ['play', { ai, state, seed, mustFinish: ai !== 'RandomAI' }]))),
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
