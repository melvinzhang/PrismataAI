// Playing a friend by link, over WebRTC. Shares its globals with main.js.
//
// The host's browser holds the game. The guest loads it from an "init" message, then both sides send
// a "change" for what their own player does and check what they receive: it must be legal, made by the
// other player, and lead to the same state. If anything is wrong, the host sends "init" again.
// epoch counts the inits, so that messages about an older one can be told apart.

const PROTOCOL = 1;     // increase when the messages change
const APP_ID = 'prismata-ai-web';
const SLOW_MS = 20000;  // when to explain why connecting takes long
const RETRY_MS = 30000; // how often a guest joins the room again after losing the host
const KEEP_MS = 30 * 24 * 3600 * 1000; // how long to keep games in local storage

const linkDialog = $('link');

// { roomId, hostId, isHost, identity, player, room, channel, peer, epoch, actions, hash, early, unlock }
// peer is the connection to the other player, or null. actions and hash are what both sides agreed on last.
let link = null;
let buildID = null; // both players need the same rules

const actionList = () => call('actions', 'string').split('\n').filter(Boolean);
const linkURL = kind => `${location.href.split('#')[0]}#${kind}=${link.roomId}.${link.hostId}`;
const linkKey = l => `prismata-${l.isHost ? 'host' : 'guest'}-${l.roomId}`;

function loadTrystero() {
    if (!isSecureContext) { throw new Error('Playing a friend only works on an https address.'); }
    return import('./vendor/trystero.js');
}

async function hostGame({ state, first }) {
    try {
        const trystero = await loadTrystero();
        const identity = await trystero.createUserIdentity();
        const roomId = Array.from(crypto.getRandomValues(new Uint8Array(16)), b => b.toString(16).padStart(2, '0')).join('');
        const seed = randomSeed();
        const player = choosePlayer(first, seed);

        closeLink();
        startGame({ seed, state, ai: null, local: player });
        link = { roomId, hostId: identity.userId, isHost: true, identity: trystero.exportUserIdentity(identity), player };
        history.pushState(null, '', linkURL('host'));
        saveGame();
        dialog.close();
        await connect(link);
    } catch (e) {
        linkFailed(e);
    }
}

// opens a #host= or #join= address
async function openLink(kind, roomId, hostId) {
    try {
        const trystero = await loadTrystero();
        const host = { roomId, hostId, isHost: true };
        const saved = kind === 'host' ? load(linkKey(host)) : null;
        if (saved) {
            if (!startGame({ ...saved.game, local: saved.player }, saved.actions)) {
                throw new Error('This game was saved by another version and can no longer be opened.');
            }
            link = { ...host, identity: saved.identity, player: saved.player };
        } else {
            // also when someone was sent the host's own address by mistake
            link = { roomId, hostId, isHost: false };
            link.identity = load(linkKey(link))?.identity ?? trystero.exportUserIdentity(await trystero.createUserIdentity());
            save(linkKey(link), { identity: link.identity }); // to keep the seat after a refresh
        }
        await connect(link);
    } catch (e) {
        linkFailed(e);
    }
}

async function connect(l) {
    l.peer = null;
    l.epoch = Date.now(); // more than before, also after the host refreshes
    l.actions = l.isHost ? actionList() : [];
    l.hash = l.isHost ? call('hash', 'string') : '';
    l.early = [];
    showLinkStatus(l.isHost ? 'Send this link to your friend. The game starts when they open it. Keep this page open.'
                            : 'Connecting to your friend…');

    // waits a little because a refreshed page may still hold it
    const locked = await new Promise(resolve => navigator.locks.request(linkKey(l), { signal: AbortSignal.timeout(3000) }, () => {
        resolve(true);
        return new Promise(unlock => { l.unlock = unlock; });
    }).catch(() => resolve(false)));
    if (link !== l) { l.unlock?.(); return; }
    if (!locked) { throw new Error('This game is already open in another tab.'); }

    await joinRoom(l);
    if (!l.isHost) {
        l.slow = setTimeout(() => {
            if (!l.peer) { showLinkStatus('Still connecting. Your friend needs to have the game open.'); }
        }, SLOW_MS);
    }
}

async function joinRoom(l) {
    const trystero = await loadTrystero();
    const identity = await trystero.importUserIdentity(l.identity);
    if (link !== l) { return; }

    const room = trystero.joinRoom({ appId: APP_ID, identity, relayConfig: { warnOnRelayFailure: false } }, l.roomId);
    const isCurrent = () => link === l && l.room === room;
    l.room = room;
    l.channel = room.makeAction('game');
    l.channel.onMessage((message, from) => { if (isCurrent()) { receive(l, message, from); } });

    room.onPeerJoin(({ userId, peerId }) => {
        if (isCurrent() && !l.isHost && userId === l.hostId) { send(l, { type: 'hello', build: buildID }, peerId); }
    }, { replay: true });

    room.onPeerLeave(({ peerId }) => {
        if (!isCurrent() || peerId !== l.peer) { return; }
        l.peer = null;
        if (l.isHost) {
            showLinkStatus('Your friend disconnected. They can come back with the same link.');
        } else {
            showLinkStatus('Connection lost. Trying to reconnect…');
            rejoin(l, 2000);
        }
    });

    room.onError(e => {
        console.warn(e.code, e.message);
        if (isCurrent() && !l.peer && e.code === 'peer-connect-failed') {
            showLinkStatus('Your friend was found, but your networks don\'t allow a direct connection. Still trying. Another network, such as a phone hotspot, may work.');
        }
    });
}

// joining again looks for the host right away, instead of at the next announcement up to a minute later
function rejoin(l, delay) {
    clearTimeout(l.retry);
    l.retry = setTimeout(async () => {
        if (link !== l || l.peer) { return; }
        try {
            await l.room.leave();
            await joinRoom(l);
        } catch (e) {
            console.warn(e);
        }
        rejoin(l, RETRY_MS);
    }, delay);
}

function closeLink() {
    if (!link) { return; }
    const l = link;
    link = null;
    clearTimeout(l.slow);
    clearTimeout(l.retry);
    l.room?.leave().catch(console.warn);
    l.unlock?.();
    linkDialog.close();
    history.pushState(null, '', location.pathname + location.search); // the back button returns to the game
}

function linkFailed(e) {
    console.error(e);
    const l = link;
    if (l) {
        l.failed = true;
        clearTimeout(l.slow);
        clearTimeout(l.retry);
        l.room?.leave().catch(console.warn);
        l.room = l.peer = null;
    }
    showLinkStatus(e.message);
}

// covers the board, because nobody should act while the players can't reach each other
function showLinkStatus(text) {
    if (game && call('is_game_over', 'boolean')) { return; }
    $('link-text').textContent = text;
    $('link-share').hidden = !link?.isHost || link.failed;
    if (link?.isHost) { $('link-url').value = linkURL('join'); }
    if (!linkDialog.open) { linkDialog.showModal(); }
}

function send(l, message, peer = l.peer) {
    // a failure means that the connection is gone, which onPeerLeave handles
    l.channel.send(message, { target: peer }).catch(e => console.warn(e.message));
}

function receive(l, message, { userId, peerId }) {
    if (typeof message !== 'object' || !message) { return; }
    const { type } = message;

    if (l.isHost) {
        if (type === 'hello') { seat(l, message, peerId); }
        else if (peerId !== l.peer) { return; }
        else if (type === 'resync') { sendInit(l); }
        else if (type === 'change' && message.epoch === l.epoch && !applyChange(l, message)) { sendInit(l); }
        return;
    }

    if (userId !== l.hostId) { return; }
    if (type === 'full') { linkFailed(new Error('Two people are already playing this game.')); }
    else if (type === 'version') { linkFailed(new Error('You and your friend have different versions of the game. Both of you need to reload the page.')); }
    else if (type === 'init') { applyInit(l, message, peerId); }
    else if (type === 'change' && message.epoch > l.epoch) { l.early.push(message); } // overtook its init
    else if (type === 'change' && message.epoch === l.epoch && !applyChange(l, message)) { send(l, { type: 'resync' }); }
}

// one guest at a time. Someone else can take the seat while the guest is away.
function seat(l, { build }, peerId) {
    const guest = l.peer && l.room.getPeers()[l.peer]?.userId;
    if (guest && guest !== l.room.getPeers()[peerId]?.userId) { send(l, { type: 'full' }, peerId); return; }
    if (build !== buildID) {
        send(l, { type: 'version' }, peerId);
        if (!guest) { showLinkStatus('Your friend has a different version of the game. Both of you need to reload the page.'); }
        return;
    }
    l.peer = peerId;
    sendInit(l);
    linkDialog.close();
}

function sendInit(l) {
    sendChange(l); // so that l.actions is up to date
    send(l, { type: 'init', epoch: ++l.epoch, seed: game.seed, state: game.state, actions: l.actions, player: 1 - l.player });
}

function applyInit(l, { epoch, seed, state, actions, player }, peerId) {
    if (!startGame({ seed, state, ai: null, local: player }, actions.join('\n'))) {
        linkFailed(new Error('The game could not be loaded.'));
        return;
    }
    l.peer = peerId;
    l.player = player;
    l.epoch = epoch;
    l.actions = actions;
    l.hash = call('hash', 'string');
    clearTimeout(l.slow);
    clearTimeout(l.retry);
    linkDialog.close();

    const early = l.early;
    l.early = [];
    for (const message of early) { receive(l, message, { userId: l.hostId, peerId }); }
}

// sends what the local player did since the last time
function sendChange(l) {
    const hash = call('hash', 'string');
    if (hash === l.hash && call('num_actions', 'number') === l.actions.length) { return; }

    const actions = actionList();
    let keep = 0;
    while (keep < actions.length && actions[keep] === l.actions[keep]) { keep++; }
    if (l.peer) { send(l, { type: 'change', epoch: l.epoch, from: l.actions.length, keep, add: actions.slice(keep), hash }); }
    l.actions = actions;
    l.hash = hash;
}

// takes back the other player's actions after the first keep ones, then applies the ones in add
// returns false and changes nothing if that isn't allowed
function applyChange(l, { from, keep, add, hash }) {
    sendChange(l);
    const before = l.actions;
    if (from !== before.length || !Number.isInteger(keep) || keep < 0 || keep > from || !Array.isArray(add)) { return false; }

    const player = 1 - l.player;
    const isTheirTurn = () => call('active_player', 'number') === player;
    const isValid = before.slice(keep).reverse().every(a => isTheirTurn() && a.startsWith(player + ' ') && call('undo', 'boolean'))
        && add.every(a => typeof a === 'string' && isTheirTurn() && call('apply_action', 'boolean', a))
        && call('hash', 'string') === hash;

    if (!isValid) {
        console.warn('Rejected a change from the other player');
        call('load_game', 'boolean', game.seed, game.state, before.join('\n'));
        return false;
    }
    l.actions = before.slice(0, keep).concat(add);
    l.hash = hash;
    return true;
}

function setUpLink() {
    $('link-copy').addEventListener('click', async () => {
        $('link-url').select();
        await navigator.clipboard.writeText($('link-url').value);
        $('link-copy').textContent = 'Copied';
        setTimeout(() => { $('link-copy').textContent = 'Copy'; }, 2000);
    });
    const showMenu = () => {
        if (!link) { linkDialog.close(); } // it failed before there was a room
        showStart();
    };
    $('link-menu').addEventListener('click', showMenu);
    // Escape closes the dialog, but the players still can't reach each other
    linkDialog.addEventListener('cancel', e => { e.preventDefault(); showMenu(); });
    linkDialog.addEventListener('close', () => {
        if (link && !link.peer && !(game && call('is_game_over', 'boolean'))) { linkDialog.showModal(); }
        else if (!link && !game) { showStart(); }
        else if (!dialog.open) { canvas.focus(); }
    });
    // a link pasted into an open page
    window.addEventListener('hashchange', () => location.reload());
}
