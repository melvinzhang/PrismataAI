// Computes AI moves in its own copy of the engine, so that the page keeps running meanwhile.
// Takes { id, seed, state, actions, ai } and answers { id, move } or { id, error }. move is a list of actions.

importScripts('prismata.js');

const loading = createPrismata({ print() {}, printErr: text => console.warn(text) }).then(engine => {
    engine._prismata_init();
    return engine;
});

onmessage = async ({ data: { id, seed, state, actions, ai } }) => {
    try {
        const engine = await loading;
        if (!engine.ccall('prismata_load_game', 'boolean', ['number', 'string', 'string'], [seed, state, actions])) {
            throw new Error('The AI could not load the game');
        }
        const move = engine.ccall('prismata_ai_move', 'string', ['string'], [ai]);
        postMessage({ id, move: move.split('\n').filter(Boolean) });
    } catch (e) {
        postMessage({ id, error: String(e) });
    }
};
