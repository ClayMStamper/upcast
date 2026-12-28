// The voice helper loads the local voice model only when needed and frees it again.
// Runs the real tts.mjs with the cached model (no network, no ElevenLabs key).
import { spawn, execFileSync } from 'node:child_process';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
const here = path.dirname(fileURLToPath(import.meta.url));
const child = spawn(process.execPath, [path.join(here, '..', 'tts.mjs')], { env: { ...process.env, TTS_LOCAL_IDLE_MS: '4000' } });
const lines = [];let waiters = [];
let buf = '';
child.stdout.on('data', d => {
  buf += d; let i;
  while ((i = buf.indexOf('\n')) >= 0) { const l = buf.slice(0, i).split('\t'); buf = buf.slice(i + 1); lines.push(l); waiters = waiters.filter(w => !w(l)); }
});
child.stderr.on('data', () => {});
const send = (...f) => child.stdin.write(f.join('\t') + '\n');
const wait = (match, ms, what) => new Promise((ok, no) => {
  const seen = lines.find(match); if (seen) return ok(seen);
  const t = setTimeout(() => no(new Error('timed out waiting for ' + what)), ms);
  waiters.push(l => { if (match(l)) { clearTimeout(t); ok(l); return true; } return false; });
});
const mb = () => {   // the helper's memory as Windows reports it
  const out = execFileSync('tasklist', ['/FI', `PID eq ${child.pid}`, '/FO', 'CSV', '/NH'], { encoding: 'utf8' });
  return Math.round(+out.split('","')[4].replace(/[^\d]/g, '') / 1024);
};
const fail = m => { console.error('FAIL: ' + m); child.kill(); process.exit(1); };
try {
  await wait(l => l[0] === 'status' && l[1] === 'ready', 15000, 'ready');
  await new Promise(r => setTimeout(r, 800));
  if (lines.some(l => l[0] === 'local')) fail('the model loaded at startup');
  const idle = mb();
  send('local', 'on');
  await wait(l => l[0] === 'local' && l[1] === 'loading', 5000, 'loading');
  await wait(l => l[0] === 'local' && l[1] === 'ready', 90000, 'local ready');
  const loaded = mb();
  send('local', 'off');
  await wait(l => l[0] === 'local' && l[1] === 'off', 15000, 'local off');
  await new Promise(r => setTimeout(r, 7000));   // the last cleanup runs 6 s after unloading
  const freed = mb();
  if (loaded - idle < 200) fail(`loading took only ${loaded - idle} MB: measuring wrong?`);
  if (freed - idle > 120) fail(`unloading left ${freed - idle} MB (idle ${idle}, loaded ${loaded}, after ${freed})`);
  // A line that needs local voices while they're off: loads for it, says it, then frees it when quiet.
  lines.length = 0;
  send('say', 'x1', 'kokoro', 'casual', 'female', 'tester', '100', 'normal', 'hello chat');
  const l1 = await wait(l => l[0] === 'local' && l[1] === 'loading', 5000, 'fallback loading');
  if (l1[2] !== 'fallback') fail('a needed line should load as a fallback');
  await wait(l => l[0] === 'audio' && l[1] === 'x1', 90000, 'the line');
  await wait(l => l[0] === 'local' && l[1] === 'off', 15000, 'unload after the quiet time');
  // Turning local on twice, or off while loading, never leaves it in the wrong state.
  lines.length = 0;
  send('local', 'on'); send('local', 'off');
  await wait(l => l[0] === 'local' && l[1] === 'off', 90000, 'off after a cancelled load');
  console.log(`PASS: local voices load only when needed: idle ${idle} MB, loaded ${loaded} MB, after unloading ${freed} MB; fallback loads and frees itself`);
  child.kill(); process.exit(0);
} catch (e) { fail(e.message); }
