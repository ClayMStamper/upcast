// The song request helper (spotify.mjs) fed garbage on its input: it must stay up and keep
// answering. No sign-in, no network: Premium mode without a Client ID never calls Spotify.
// Run: node tests/protocol-fuzz-test.mjs
import assert from 'node:assert/strict';
import { spawn } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import path from 'node:path';

const here = path.dirname(fileURLToPath(import.meta.url));
const child = spawn(process.execPath, [path.join(here, '..', 'spotify.mjs')], { stdio: ['pipe', 'pipe', 'pipe'] });
let lines = [], buffer = '';
child.stdout.setEncoding('utf8');
child.stdout.on('data', d => { buffer += d; let e; while ((e = buffer.indexOf('\n')) >= 0) { lines.push(buffer.slice(0, e).split('\t')); buffer = buffer.slice(e + 1); } });
let stderr = ''; child.stderr.on('data', d => (stderr += d));
const send = s => child.stdin.write(s + '\n');
const until = async (pred, ms = 5000) => { const end = Date.now() + ms; while (Date.now() < end) { const f = lines.find(pred); if (f) return f; await new Promise(r => setTimeout(r, 20)); } throw new Error('timed out; got ' + JSON.stringify(lines.slice(-5))); };

send('config\t\t\t1\t1\tpremium\t');
await until(f => f[0] === 'status' && f[1] === 'noclient');

const junk = ['', '\t', '\t\t\t\t', 'config', 'config\t' + 'x'.repeat(5000), 'request', 'request\t\t\t', 'request\tu\tn\t!request x',
    'skip', 'skip\tNaN', 'skip\t-1', 'skip\t99999999999999999999', 'clear\textra', 'login-not', 'unknown\tcommand', '\u0000\u0001\u0002',
    '\uFFFD\uFFFD', 'request\t' + '\u{1F3B5}'.repeat(2000), 'x'.repeat(1 << 20), 'spicetify-install-not', 'logout\t\t\t'];
for (let round = 0; round < 50; round++) for (const j of junk) send(j);
// Random bytes too.
for (let i = 0; i < 200; i++) child.stdin.write(Buffer.from(Array.from({ length: 64 }, () => Math.random() * 256 | 0)));
send('');

// Still alive and answering: a fresh config gets a fresh answer.
lines = [];
send('config\tabc\t\t0\t1\tpremium\t');
await until(f => f[0] === 'status' && f[1] === 'signedout');
send('logout');
assert.equal(child.exitCode, null, 'helper still running');
assert.ok(!lines.some(f => f[0] === 'open'), 'never opened a sign-in page');
assert.ok(!/TypeError|ReferenceError/.test(stderr), 'no crashes on stderr: ' + stderr.slice(0, 200));
// Closing its input ends it (Upcast closing).
child.stdin.end();
const code = await new Promise(r => child.on('exit', r));
assert.equal(code, 0);
console.log('PASS: song request helper survives garbage input, keeps answering, exits with Upcast');
