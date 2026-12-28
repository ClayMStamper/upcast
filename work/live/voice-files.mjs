// Checks that the free local voices could load, without loading them (they're only loaded
// when needed). Run when the voice helper starts, so a missing or damaged file shows up
// before going live instead of mid-stream when ElevenLabs fails.
import fs from 'node:fs';
import path from 'node:path';

export const kokoroModelId = 'onnx-community/Kokoro-82M-v1.0-ONNX';
// The fp32 model is about 325 MB; anything much smaller is a cut-off download.
const modelMinBytes = 300 * 1024 * 1024;

// cacheDir: where the model is kept; voicesDir: kokoro-js's voices folder;
// voices: every voice name the helper can pick. Returns '' when all is well,
// otherwise a short reason for the panel.
export function checkLocalVoices(cacheDir, voicesDir, voices) {
  const dir = path.join(cacheDir, ...kokoroModelId.split('/'));
  const size = f => { try { return fs.statSync(path.join(dir, f)).size; } catch { return -1; } };
  const missing = ['config.json', 'tokenizer.json', 'tokenizer_config.json', 'onnx/model.onnx'].filter(f => size(f) <= 0);
  if (missing.length === 4) return 'voice model not downloaded';
  if (missing.length) return 'missing ' + missing.map(f => path.basename(f)).join(', ');
  if (size('onnx/model.onnx') < modelMinBytes) return 'voice model is incomplete (download cut off)';
  for (const f of ['config.json', 'tokenizer.json', 'tokenizer_config.json']) {
    try { JSON.parse(fs.readFileSync(path.join(dir, f), 'utf8')); }
    catch { return f + ' is damaged'; }
  }
  const lost = [...new Set(voices)].filter(v => {
    try { return fs.statSync(path.join(voicesDir, v + '.bin')).size < 1024; } catch { return true; }
  });
  if (lost.length) return `${lost.length} voice file${lost.length > 1 ? 's' : ''} missing (${lost.slice(0, 3).join(', ')})`;
  return '';
}
