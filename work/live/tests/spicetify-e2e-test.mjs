// End to end through Spicetify: the real request helper (spotify.mjs) and the real Upcast
// extension (spicetify-extension.js, with its pairing key written in as the installer does),
// run here against a pretend Spotify app (window.Spicetify). Nothing reaches Spotify.
// Run: node tests/spicetify-e2e-test.mjs
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { readFileSync } from 'node:fs';
import path from 'node:path';
import vm from 'node:vm';
import WebSocket from 'ws';

const live = path.join(import.meta.dirname, '..');
const key = 'e2'.repeat(16);
const T = (ch, title, artist) => ({ uri: 'spotify:track:' + ch.repeat(22), name: title, artists: { items: [{ profile: { name: artist } }] },
    duration: { totalMilliseconds: 200000 }, contentRating: { label: 'NONE' } });
const songs = { hello: T('h', 'Hello', 'Adele'), world: T('w', 'World', 'Five'), third: T('t', 'Third', 'Band') };

// ---- The pretend Spotify app, as the extension sees it.
const app = { item: { uri: 'spotify:track:' + 'o'.repeat(22) }, progress: 30000, playing: true, queue: [], nexts: 0 };
const Spicetify = {
    Player: {
        get data() { return { item: app.item }; },
        getProgress: () => app.progress, getDuration: () => 200000, isPlaying: () => app.playing,
        next: () => { app.nexts++; },
    },
    Platform: { UserAPI: { getUser: async () => ({ displayName: 'Tester' }) } },
    CosmosAsync: { get: async () => ({}) },
    addToQueue: async list => { app.queue.push(...list.map(x => x.uri)); },
    GraphQL: {
        Definitions: { searchTracks: {}, getTrack: {} },
        Request: async (def, vars) => {
            const hit = songs[String(vars.searchTerm || '').toLowerCase()];
            return { data: { searchV2: { tracksV2: { items: hit ? [{ item: { data: hit } }] : [] } } } };
        },
    },
};

// ---- The real request helper, as Upcast runs it.
const helper = spawn(process.execPath, ['spotify.mjs'], { cwd: live, stdio: ['pipe', 'pipe', 'inherit'] });
const lines = []; let buf = '';
helper.stdout.on('data', d => { buf += d; let i; while ((i = buf.indexOf('\n')) >= 0) { lines.push(buf.slice(0, i).split('\t')); buf = buf.slice(i + 1); } });
const send = (...f) => helper.stdin.write(f.join('\t') + '\n');
const sleep = ms => new Promise(r => setTimeout(r, ms));
const until = async (test, ms = 6000, what = 'condition') => {
    const end = Date.now() + ms;
    while (Date.now() < end) { const hit = typeof test === 'function' && test.length ? lines.find(test) : (test() || null); if (hit) return hit; await sleep(25); }
    throw new Error('timed out waiting for ' + what + '; last lines ' + JSON.stringify(lines.slice(-4)));
};
const latestList = () => { const s = lines.map((f, i) => f[0] === 'list' ? i : -1).filter(i => i >= 0).pop(); const out = []; for (let i = s + 1; i < lines.length && lines[i][0] !== 'end'; i++) out.push(lines[i]); return out; };

try {
    send('config', '', '', '1', '0', 'spicetify', key);
    await until(f => f[0] === 'status' && f[1] === 'noapp', 6000, 'bridge listening');

    // The real extension, loaded the way Spotify would, with the key written in.
    const code = readFileSync(path.join(live, 'spicetify-extension.js'), 'utf8').replace('__UPCAST_KEY__', key);
    vm.runInNewContext(code, { window: { Spicetify }, WebSocket, setTimeout, URLSearchParams, JSON, String, Number, Math, Error });
    await until(f => f[0] === 'status' && f[1] === 'connected' && f[2] === 'Tester', 8000, 'extension connected');

    // 1. A request goes into the app's queue right away, mid-song.
    send('request', 'u1', 'Ann', 'hello');
    await until(f => f[0] === 'added' && f[3] === 'Hello', 6000, 'Hello taken');
    await until(() => app.queue.length === 1, 4000, 'Hello queued');
    assert.equal(app.queue[0], songs.hello.uri);
    const t0 = Date.now();

    // 2. A second request waits: only one is in Spotify's queue at a time.
    send('request', 'u2', 'Bo', 'world');
    await until(f => f[0] === 'added' && f[3] === 'World', 6000, 'World taken');
    await sleep(1500);
    assert.equal(app.queue.length, 1, 'World waits in Upcast');

    // 3. The streamer skips the song playing: Hello plays, and World goes in as it starts.
    app.item = { uri: songs.hello.uri }; app.progress = 500;
    await until(() => latestList().some(f => f[2] === 'now' && f[3] === 'Hello'), 7000, 'Hello shown as playing');
    await until(() => app.queue.length === 2, 6000, 'World queued');
    assert.equal(app.queue[1], songs.world.uri);

    // 4. The streamer removes World after it went in: skipped within ~a second of starting.
    const world = latestList().find(f => f[3] === 'World');
    assert.equal(world[2], 'next');
    send('skip', world[1]);
    await until(() => latestList().some(f => f[3] === 'World' && f[6] === '1'), 4000, 'World marked to skip');
    app.item = { uri: songs.world.uri }; app.progress = 0;
    const started = Date.now();
    await until(() => app.nexts === 1, 4000, 'World skipped');
    const took = Date.now() - started;
    assert.ok(took < 2500, `skipped ${took} ms after it started`);

    // 5. Paused: a request still goes into the queue, so pressing next plays it.
    app.item = { uri: 'spotify:track:' + 'p'.repeat(22) }; app.progress = 10000; app.playing = false;
    send('request', 'u3', 'Cy', 'third');
    await until(f => f[0] === 'added' && f[3] === 'Third', 6000, 'Third taken');
    await until(() => app.queue.length === 3, 6000, 'Third queued while paused');
    console.log(`PASS: Spicetify end to end: real extension, queued at once, plays after a skip, next goes in as it starts, removed one skipped ${took} ms in, queues while paused`);
} finally {
    helper.stdin.end(); await sleep(200); helper.kill();
    process.exit(process.exitCode || 0);
}
