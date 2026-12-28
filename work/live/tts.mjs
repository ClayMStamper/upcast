// Speech helper for Upcast. The app writes one request per line on stdin
// (tab separated, UTF-8) and reads results on stdout:
//
//   key   <ElevenLabs API key, or empty>          -> eleven ok|badkey|error <used> <limit> <reset unix>
//   usage                                          -> eleven ...
//   say   <id> <engine kokoro|eleven> <look> <sex> <seed> <volume 0-200> <style> <text>
//                                                  -> audio <id> <wav path> <ms> <engine> <chars>
//                                                  or fail <id> <reason>
//   local <on|off>                                 -> local loading|ready|off|error <detail>
//   status <ready|error> <detail>                  (sent by this helper on its own)
//   localfiles <ok|missing> <reason>               (sent once at start: could local voices load?)
//
// Free voices: Kokoro-82M, on the CPU, with a small thread count and below-normal
// priority so a game keeps its cores. ElevenLabs is used only when the app asks for it
// and a key is set; any ElevenLabs problem falls back to Kokoro for that line.
// Kokoro holds about 450 MB, so it's loaded only when needed: "local on" (the app's engine
// reads chat locally), or a line that falls back. "local off" unloads it; a fallback load
// unloads itself after 10 quiet minutes.
import os from 'node:os';
import fs from 'node:fs';
import path from 'node:path';
import readline from 'node:readline';
import v8 from 'node:v8';
import vm from 'node:vm';
import { env } from '@huggingface/transformers';
import { createRequire } from 'node:module';
import { hash, pickVoice } from './voice-pick.mjs';
import { checkLocalVoices, kokoroModelId } from './voice-files.mjs';

const appData = path.join(process.env.LOCALAPPDATA || os.tmpdir(), 'Upcast');
env.cacheDir = path.join(appData, 'tts-models');
const outDir = path.join(os.tmpdir(), 'upcast-tts');
fs.mkdirSync(outDir, { recursive: true });
for (const f of fs.readdirSync(outDir)) { try { fs.unlinkSync(path.join(outDir, f)); } catch {} }
try { os.setPriority(process.pid, os.constants.priority.PRIORITY_BELOW_NORMAL); } catch {}

const send = (...f) => process.stdout.write(f.map(v => String(v).replace(/[\t\r\n]/g, ' ')).join('\t') + '\n');

// ---- Kokoro --------------------------------------------------------------------
let kokoro = null, kokoroLoading = null, wantLocal = false, offAsked = false, kokoroUsedAt = 0;
const threads = Math.max(1, Math.min(16, +process.env.TTS_THREADS || 4));
// The model's memory only goes back to Windows after a full garbage collection.
let collect = null;
try { v8.setFlagsFromString('--expose_gc'); collect = vm.runInNewContext('gc'); } catch {}
// Loads once; requests that arrive meanwhile wait for the same load.
// why: 'fallback' when a line needs it because ElevenLabs didn't make it.
function ensureKokoro(why = '') {
  kokoroLoading ??= loadKokoro(why).catch(e => {
    kokoroLoading = null; send('local', 'error', e.message || 'could not load voices'); throw e;
  });
  return kokoroLoading;
}
async function unloadKokoro() {
  if (!kokoro || working || wantLocal) return;
  const model = kokoro.model; kokoro = null; kokoroLoading = null;
  try { await model.dispose(); } catch {}
  // Collect once nothing (this function included) still points at the model, and again a few
  // seconds later: the model's buffers are only released after the first pass.
  setTimeout(() => { if (collect) collect(); send('local', 'off', ''); }, 50);
  for (const ms of [2000, 6000]) setTimeout(() => { if (collect && !kokoro) collect(); }, ms);
}
// "local off": unload once nothing is using it (a load in progress finishes first).
function maybeUnload() {
  if (!offAsked || wantLocal || working) return;
  if (!kokoro && kokoroLoading) { kokoroLoading.then(maybeUnload, () => {}); return; }
  offAsked = false;
  unloadKokoro();
}
const quietMs = Math.max(1000, +process.env.TTS_LOCAL_IDLE_MS || 10 * 60000);   // tests shorten it
setInterval(() => {   // a fallback load goes again after 10 quiet minutes
  if (!wantLocal && kokoro && !working && Date.now() - kokoroUsedAt > quietMs) unloadKokoro();
}, Math.min(60000, quietMs / 2)).unref();
async function loadKokoro(why) {
  send('local', 'loading', why);
  const { KokoroTTS } = await import('kokoro-js');
  const { StyleTextToSpeech2Model, AutoTokenizer } = await import('@huggingface/transformers');
  // Built by hand: kokoro-js's own loader drops session options, and without them the
  // engine uses every core and keeps them spinning between lines.
  const id = kokoroModelId;
  const [model, tokenizer] = await Promise.all([
    StyleTextToSpeech2Model.from_pretrained(id, {
      dtype: 'fp32', device: 'cpu',
      session_options: {
        intraOpNumThreads: threads, interOpNumThreads: 1,
        extra: { session: { intra_op: { allow_spinning: '0' }, inter_op: { allow_spinning: '0' } } },
      },
    }),
    AutoTokenizer.from_pretrained(id),
  ]);
  kokoro = new KokoroTTS(model, tokenizer);
  kokoroUsedAt = Date.now();
  send('local', 'ready', why);
}

// Voices per look. pitch > 1 is higher (and cartoonier); tempo is the final speed.
const looks = {
  casual:    { male: ['am_michael', 'am_eric', 'am_liam', 'am_puck', 'am_adam', 'bm_daniel'], female: ['af_heart', 'af_bella', 'af_nicole', 'af_sarah', 'af_nova', 'bf_alice'], pitch: [1.0, 1.12], tempo: 1.05 },
  knight:    { male: ['am_michael', 'bm_george', 'am_onyx'], female: ['bf_emma', 'af_kore', 'bf_isabella'], pitch: [0.92, 1.0], tempo: 1.0 },
  barbarian: { male: ['am_fenrir', 'am_onyx', 'am_adam'], female: ['af_kore', 'af_aoede'], pitch: [0.8, 0.9], tempo: 1.0 },
  ranger:    { male: ['am_liam', 'am_eric', 'bm_lewis'], female: ['af_river', 'af_sky', 'bf_lily'], pitch: [1.0, 1.08], tempo: 1.05 },
  wizard:    { male: ['bm_fable', 'bm_lewis', 'bm_george'], female: ['bf_isabella', 'bf_emma'], pitch: [0.9, 0.98], tempo: 0.92, echo: true },
  pirate:    { male: ['bm_george', 'am_fenrir', 'bm_lewis'], female: ['bf_lily', 'af_kore'], pitch: [0.86, 0.95], tempo: 1.0 },
  royal:     { male: ['bm_george', 'bm_fable', 'bm_daniel'], female: ['bf_emma', 'bf_isabella', 'bf_alice'], pitch: [1.0, 1.05], tempo: 0.95 },
  orc:       { male: ['am_onyx', 'am_fenrir'], female: ['af_kore', 'af_aoede'], pitch: [0.72, 0.8], tempo: 0.95 },
  beast:     { male: ['am_puck', 'am_echo', 'am_liam'], female: ['af_sky', 'af_jessica', 'af_nova'], pitch: [1.3, 1.45], tempo: 1.12 },
  lizard:    { male: ['am_echo', 'am_puck'], female: ['af_jessica', 'af_sky'], pitch: [1.15, 1.25], tempo: 1.08 },
  undead:    { male: ['am_onyx', 'bm_lewis', 'am_santa'], female: ['af_aoede', 'bf_isabella'], pitch: [0.82, 0.9], tempo: 0.92, robot: true },
};

function plainText(text) {
  return text
    .replace(/\[[^\]]{0,40}\]/g, ' ')                        // audio tags are ElevenLabs only
    .replace(/[\u{1F602}\u{1F923}\u{1F606}]/gu, ' haha ')                   // laughing emoji
    .replace(/[\p{Extended_Pictographic}\u{FE0F}\u{200D}]/gu, ' ')         // other emoji aren't read
    .replace(/\b(lo+l+|lmf?ao+|rofl|haha+|hehe+)\b/gi, 'haha')
    .replace(/\bgg\b/gi, 'good game').replace(/\bwtf\b/gi, 'what the heck')
    .replace(/\s+/g, ' ').trim();
}

async function kokoroSay(look, sex, seed, style, text) {
  const v = looks[look] || looks.casual, list = v[sex === 'female' ? 'female' : 'male'];
  const h = hash(seed), voice = list[h % list.length];
  const [lo, hi] = v.pitch;
  let pitch = lo + (hi - lo) * ((h >>> 8) % 100) / 100;
  // Free voices can't act, so emotions are a nudge in speed and pitch.
  const mood = { whisper: [0.95, 1], yell: [1.08, 1], scared: [1.14, 1.07], nervous: [1.1, 1.04], excited: [1.12, 1.05],
    happy: [1.05, 1.03], sad: [0.84, 0.95], crying: [0.82, 0.96], angry: [1.06, 0.96], laughing: [1.05, 1.03],
    sarcastic: [0.92, 0.98], evil: [0.86, 0.9], shy: [0.94, 1.04], sleepy: [0.78, 0.94], confused: [0.93, 1.02],
    surprised: [1.06, 1.06], dramatic: [0.86, 0.97], robot: [0.95, 1] }[style] || [1, 1];
  let tempo = v.tempo * mood[0];
  // Kokoro's own speed, then a resample: the resample raises pitch and tempo together.
  pitch *= mood[1];
  const speed = Math.min(1.8, Math.max(0.55, tempo / pitch));
  const a = await kokoro.generate(plainText(text) || 'hmm', { voice, speed });
  let pcm = resample(a.audio, pitch);
  if (v.robot || style === 'robot') pcm = robot(pcm, a.sampling_rate);
  if (v.echo) pcm = echo(pcm, a.sampling_rate);
  if (style === 'whisper') pcm = scale(pcm, 0.55);
  return { pcm, rate: a.sampling_rate };
}

// ---- ElevenLabs ------------------------------------------------------------------
let elevenKey = '', elevenVoices = null, elevenVoicesAt = 0;
const elevenModel = 'eleven_v3_conversational';
async function eleven(pathname, opts = {}) {
  const r = await fetch('https://api.elevenlabs.io' + pathname, {
    ...opts, headers: { 'xi-api-key': elevenKey, ...(opts.headers || {}) },
    signal: AbortSignal.timeout(opts.timeout || 15000),
  });
  if (!r.ok) {
    let code = '';
    try { const j = await r.json(); code = j?.detail?.code || j?.detail?.status || ''; } catch {}
    const e = new Error(`${r.status} ${code}`); e.status = r.status; e.code = code; throw e;
  }
  return r;
}
async function usage() {
  if (!elevenKey) { send('eleven', 'none', 0, 0, 0); return; }
  try {
    const j = await (await eleven('/v1/user/subscription')).json();
    send('eleven', 'ok', j.character_count ?? 0, j.character_limit ?? 0, j.next_character_count_reset_unix ?? 0);
  } catch (e) {
    send('eleven', e.status === 401 ? 'badkey' : 'error', 0, 0, 0, e.message);
  }
}
let voicesLoading = null;
function loadElevenVoices() {         // one request at a time; callers share it
  if (!voicesLoading) voicesLoading = fetchElevenVoices().finally(() => { voicesLoading = null; });
  return voicesLoading;
}
async function fetchElevenVoices() {
  const list = [];
  let token = '';
  for (let page = 0; page < 5; page++) {
    const r = await (await eleven(`/v2/voices?page_size=100${token ? '&next_page_token=' + encodeURIComponent(token) : ''}`)).json();
    list.push(...(r.voices || []));
    if (!r.has_more || !r.next_page_token) break;
    token = r.next_page_token;
  }
  elevenVoices = list; elevenVoicesAt = Date.now();
  send('voices', list.length, list.filter(v => v.category !== 'premade').length);
}
// Reload the voice list (the Refresh button, or new voices added on the website).
async function refreshElevenVoices() {
  if (!elevenKey) { send('voices', 'error'); return; }
  try { await loadElevenVoices(); } catch (e) { send('voices', 'error', e.message); }
}
const pickElevenVoice = (look, sex, seed) => pickVoice(elevenVoices, look, sex, seed);
// Fun delivery with audio tags.
function tagged(style, text) {
  let t = text.replace(/\b(lo+l+|lmf?ao+|rofl)\b|😂|🤣/gi, '[laughs]');
  const letters = t.replace(/[^a-z]/gi, '');
  if (letters.length >= 6 && letters === letters.toUpperCase()) t = '[shouting] ' + t;
  const lead = { whisper: '[whispers] ', yell: '[shouting] ', sing: '[sings] ', gift: '[excited] ', fight: '[shouting] ',
    scared: '[scared] ', nervous: '[nervously] ', excited: '[excited] ', happy: '[happily] ', sad: '[sad] ',
    crying: '[crying] ', angry: '[angry] ', laughing: '[laughing] ', sarcastic: '[sarcastically] ', evil: '[evil laugh] ',
    shy: '[shyly] ', sleepy: '[yawns] [sleepily] ', confused: '[confused] ', surprised: '[gasps] [surprised] ',
    dramatic: '[dramatically] ', robot: '[robotic voice] ' }[style] || '';
  return lead + t;
}
async function elevenSay(look, sex, seed, style, text) {
  if (!elevenVoices) await loadElevenVoices();
  else if (Date.now() - elevenVoicesAt > 10 * 60 * 1000 && !voicesLoading) refreshElevenVoices();   // new voices, in the background
  const voice = pickElevenVoice(look, sex, seed);
  if (!voice) throw new Error('no voices');
  const body = JSON.stringify({ text: tagged(style, text), model_id: elevenModel });
  const r = await eleven(`/v1/text-to-speech/${voice}?output_format=wav_24000`, { method: 'POST', body, headers: { 'Content-Type': 'application/json' }, timeout: 20000 });
  const wav = Buffer.from(await r.arrayBuffer());
  return readWav(wav);
}

// ---- Audio ------------------------------------------------------------------------
function resample(x, f) {
  if (Math.abs(f - 1) < 0.01) return x;
  const n = Math.floor(x.length / f), y = new Float32Array(n);
  for (let i = 0; i < n; i++) { const p = i * f, j = Math.floor(p), t = p - j; y[i] = x[j] * (1 - t) + (x[j + 1] ?? 0) * t; }
  return y;
}
function robot(x, rate) {
  const y = new Float32Array(x.length);
  for (let i = 0; i < x.length; i++) y[i] = x[i] * (0.55 + 0.45 * Math.sin(2 * Math.PI * 55 * i / rate));
  return y;
}
function echo(x, rate) {
  const d = Math.floor(rate * 0.13), y = new Float32Array(x.length + d * 2);
  for (let i = 0; i < y.length; i++) y[i] = (x[i] ?? 0) + 0.3 * (y[i - d] ?? 0);
  return y;
}
function scale(x, g) { const y = new Float32Array(x.length); for (let i = 0; i < x.length; i++) y[i] = x[i] * g; return y; }
function readWav(buf) {
  if (buf.toString('ascii', 0, 4) !== 'RIFF') throw new Error('not wav');
  let p = 12, rate = 24000, bits = 16, channels = 1, data = null;
  while (p + 8 <= buf.length) {
    const id = buf.toString('ascii', p, p + 4), size = buf.readUInt32LE(p + 4);
    if (id === 'fmt ') { channels = buf.readUInt16LE(p + 10); rate = buf.readUInt32LE(p + 12); bits = buf.readUInt16LE(p + 22); }
    if (id === 'data') { data = buf.subarray(p + 8, Math.min(buf.length, p + 8 + size)); break; }
    p += 8 + size + (size & 1);
  }
  if (!data || bits !== 16) throw new Error('unsupported wav');
  const frames = Math.floor(data.length / 2 / channels), pcm = new Float32Array(frames);
  for (let i = 0; i < frames; i++) pcm[i] = data.readInt16LE(i * 2 * channels) / 32768;
  return { pcm, rate };
}
function writeWav(file, pcm, rate, volume) {
  const g = volume / 100, out = Buffer.alloc(44 + pcm.length * 2);
  out.write('RIFF', 0); out.writeUInt32LE(36 + pcm.length * 2, 4); out.write('WAVE', 8);
  out.write('fmt ', 12); out.writeUInt32LE(16, 16); out.writeUInt16LE(1, 20); out.writeUInt16LE(1, 22);
  out.writeUInt32LE(rate, 24); out.writeUInt32LE(rate * 2, 28); out.writeUInt16LE(2, 32); out.writeUInt16LE(16, 34);
  out.write('data', 36); out.writeUInt32LE(pcm.length * 2, 40);
  for (let i = 0; i < pcm.length; i++) {
    let s = pcm[i] * g; s = s > 1 ? 1 : s < -1 ? -1 : s;          // hard limit; volume is at most 2x
    out.writeInt16LE(Math.round(s * 32767), 44 + i * 2);
  }
  fs.writeFileSync(file, out);
}

// ---- Requests, one at a time ------------------------------------------------------
const jobs = [];
let working = false, counter = 0;
async function work() {
  if (working) return;
  working = true;
  while (jobs.length) {
    const [id, engine, look, sex, seed, volume, style, ...rest] = jobs.shift();
    const text = rest.join(' ').slice(0, 300);
    try {
      let result = null, used = 'kokoro';
      if (engine === 'eleven' && elevenKey) {
        try { result = await elevenSay(look, sex, seed, style, text); used = 'eleven'; }
        catch (e) {
          if (e.status === 401) { send('eleven', 'badkey', 0, 0, 0, e.message); elevenKey = ''; }
          else if (e.status === 402) send('eleven', 'nocredits', 0, 0, 0, e.message);
          else send('eleven', 'error', 0, 0, 0, e.message);
        }
      }
      if (!result) {
        await ensureKokoro(wantLocal ? '' : 'fallback');
        result = await kokoroSay(look, sex, seed, style, text);
        kokoroUsedAt = Date.now();
      }
      const file = path.join(outDir, `say${++counter}.wav`);
      writeWav(file, result.pcm, result.rate, Math.max(0, Math.min(200, +volume || 100)));
      send('audio', id, file, Math.round(result.pcm.length / result.rate * 1000), used, text.length);
      if (used === 'eleven') usage();
    } catch (e) {
      send('fail', id, e.message || 'error');
    }
  }
  working = false;
  maybeUnload();
}

readline.createInterface({ input: process.stdin }).on('line', line => {
  const f = line.split('\t');
  if (f[0] === 'key') { elevenKey = (f[1] || '').trim(); elevenVoices = null; usage(); if (elevenKey) refreshElevenVoices(); }
  else if (f[0] === 'voices') refreshElevenVoices();
  else if (f[0] === 'usage') usage();
  else if (f[0] === 'local') {
    wantLocal = f[1] === 'on';
    if (wantLocal) { offAsked = false; ensureKokoro().catch(() => {}); }
    else { offAsked = true; maybeUnload(); }
  }
  else if (f[0] === 'cpu') { const u = process.cpuUsage(); send('cpu', Math.round((u.user + u.system) / 1000)); }
  else if (f[0] === 'say' && f.length >= 9) { if (jobs.length < 12) jobs.push(f.slice(1)); work(); }
}).on('close', () => process.exit(0));

send('status', 'ready', 'Ready');   // ElevenLabs works at once; local voices load on "local on"

// Local voices aren't loaded until needed, so check now that they could be: a missing file
// should show before going live, not when ElevenLabs fails mid-stream.
function localFilesProblem() {
  const req = createRequire(import.meta.url);
  let voicesDir;
  try { voicesDir = path.join(path.dirname(req.resolve('kokoro-js')), '..', 'voices'); }
  catch { return 'voice engine missing (kokoro-js)'; }
  try { req.resolve('onnxruntime-node'); } catch { return 'voice engine missing (onnxruntime)'; }
  const voices = Object.values(looks).flatMap(l => [...l.male, ...l.female]);
  return checkLocalVoices(env.cacheDir, voicesDir, voices);
}
{ const problem = localFilesProblem(); send('localfiles', problem ? 'missing' : 'ok', problem); }
