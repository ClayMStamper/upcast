// Runs spotify.mjs as Upcast does and plays the Spotify app (Spicetify) over the bridge:
// node bridge-test.mjs
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import WebSocket from 'ws';

const key = 'ab'.repeat(16);
const helper = spawn(process.execPath, ['spotify.mjs'], { cwd: import.meta.dirname, stdio: ['pipe', 'pipe', 'inherit'] });
const lines = [];
let waiters = [];
let buf = '';
helper.stdout.on('data', d => {
    buf += d;
    let i;
    while ((i = buf.indexOf('\n')) >= 0) {
        const f = buf.slice(0, i).split('\t'); buf = buf.slice(i + 1);
        lines.push(f);
        waiters = waiters.filter(w => !w(f));
    }
});
const send = (...f) => helper.stdin.write(f.join('\t') + '\n');
const until = (test, ms = 5000) => new Promise((resolve, reject) => {
    const hit = lines.find(test); if (hit) return resolve(hit);
    const t = setTimeout(() => reject(new Error('timed out waiting')), ms);
    waiters.push(f => test(f) && (clearTimeout(t), resolve(f), true));
});
const sleep = ms => new Promise(r => setTimeout(r, ms));

try {
    send('config', '', '', '1', '1', 'spicetify', key);
    await until(f => f[0] === 'status' && f[1] === 'noapp');

    // A wrong key is turned away.
    const bad = new WebSocket(`ws://127.0.0.1:43822/?key=${'cd'.repeat(16)}`);
    await new Promise(r => { bad.on('error', r); bad.on('unexpected-response', r); bad.on('open', () => r('opened')); });
    assert.notEqual(bad.readyState, WebSocket.OPEN);

    // The pretend Spotify app.
    const queued = [];
    let playing = { uri: 'spotify:track:' + 'o'.repeat(22), progress: 0, duration: 200000, playing: true };
    const ops = {
        me: () => ({ name: 'Tester' }),
        search: q => q === 'hello' ? [{ uri: 'spotify:track:' + 'h'.repeat(22), title: 'Hello', artist: 'Adele', ms: 295000, explicit: false }] : [],
        track: () => null,
        current: () => playing,
        queue: uri => { queued.push(uri); return null; },
        next: () => null,
    };
    const app = new WebSocket(`ws://127.0.0.1:43822/?key=${key}`);
    app.on('message', async d => { const m = JSON.parse(d); app.send(JSON.stringify({ id: m.id, result: await ops[m.op](...m.args) })); });
    await until(f => f[0] === 'status' && f[1] === 'connected' && f[2] === 'Tester');

    send('request', 'u1', 'Ann', 'hello');
    const added = await until(f => f[0] === 'added');
    assert.deepEqual(added, ['added', 'u1', 'Ann', 'Hello', 'Adele', '1']);
    send('request', 'u2', 'Bo', 'zzz nothing');
    assert.deepEqual(await until(f => f[0] === 'refused'), ['refused', 'Bo', "Couldn't find that song"]);

    // The request goes into the Spotify app's queue.
    playing = { ...playing, progress: 190000 };
    await until(() => queued.length === 1, 9000);
    assert.equal(queued[0], 'spotify:track:' + 'h'.repeat(22));
    await until(f => f[0] === 'item' && f[2] === 'next');

    // Spotify closes: the helper says so.
    app.close();
    await until(f => f[0] === 'status' && f[1] === 'noapp' && lines.indexOf(f) > lines.findIndex(g => g[1] === 'connected'));
    console.log('PASS: Spicetify bridge: pairing key, search, refusal, queue, app closing');
} finally {
    helper.stdin.end();
    await sleep(200);
    helper.kill();
}
