// The startup check of the local voices: finds missing, cut-off and damaged files without
// loading anything, and the real helper reports it at start.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { spawnSync } from 'node:child_process';
import { fileURLToPath } from 'node:url';
import { checkLocalVoices, kokoroModelId } from '../voice-files.mjs';
const here = path.dirname(fileURLToPath(import.meta.url));
const fail = m => { console.error('FAIL: ' + m); process.exit(1); };
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'upcast-voicefiles-'));
const cache = path.join(tmp, 'cache'), voicesDir = path.join(tmp, 'voices');
const model = path.join(cache, ...kokoroModelId.split('/'));
const put = (f, data) => { fs.mkdirSync(path.dirname(f), { recursive: true }); fs.writeFileSync(f, data); };
const check = () => checkLocalVoices(cache, voicesDir, ['af_heart', 'am_onyx', 'af_heart']);
const expect = (want, what) => { const got = check(); if (!(want instanceof RegExp ? want.test(got) : got === want)) fail(`${what}: got "${got}"`); };
try {
  expect('voice model not downloaded', 'empty cache');
  put(path.join(model, 'config.json'), '{}');
  put(path.join(model, 'tokenizer.json'), '{"a":1}');
  put(path.join(model, 'tokenizer_config.json'), '{}');
  expect('missing model.onnx', 'model file missing');
  put(path.join(model, 'onnx', 'model.onnx'), Buffer.alloc(1024 * 1024));
  expect(/incomplete/, 'cut-off model');
  fs.truncateSync(path.join(model, 'onnx', 'model.onnx'), 320 * 1024 * 1024);   // sparse: no real disk use
  put(path.join(model, 'tokenizer.json'), '{"a":');
  expect('tokenizer.json is damaged', 'damaged json');
  put(path.join(model, 'tokenizer.json'), '{"a":1}');
  put(path.join(voicesDir, 'af_heart.bin'), Buffer.alloc(4096));
  expect('1 voice file missing (am_onyx)', 'missing voice');
  put(path.join(voicesDir, 'am_onyx.bin'), Buffer.alloc(10));
  expect(/1 voice file missing/, 'empty voice file');
  put(path.join(voicesDir, 'am_onyx.bin'), Buffer.alloc(4096));
  expect('', 'everything present');
  // The real helper, pointed at an empty AppData: says so at start, and still says it's ready.
  const empty = path.join(tmp, 'appdata');fs.mkdirSync(empty);
  const r = spawnSync(process.execPath, [path.join(here, '..', 'tts.mjs')], { input: '', encoding: 'utf8', env: { ...process.env, LOCALAPPDATA: empty }, timeout: 20000 });
  const lines = r.stdout.split('\n').map(l => l.split('\t'));
  if (!lines.some(l => l[0] === 'status' && l[1] === 'ready')) fail('helper not ready: ' + r.stdout + r.stderr);
  const lf = lines.find(l => l[0] === 'localfiles');
  if (!lf || lf[1] !== 'missing' || lf[2] !== 'voice model not downloaded') fail('helper report: ' + JSON.stringify(lf));
  // And with the real files: ok.
  const real = spawnSync(process.execPath, [path.join(here, '..', 'tts.mjs')], { input: '', encoding: 'utf8', timeout: 20000 });
  const ok = real.stdout.split('\n').map(l => l.split('\t')).find(l => l[0] === 'localfiles');
  if (!ok || ok[1] !== 'ok') fail('real files: ' + JSON.stringify(ok));
  console.log('PASS: local voice files checked at start: missing, cut off, damaged, missing voices; helper reports it');
} finally { fs.rmSync(tmp, { recursive: true, force: true }); }
