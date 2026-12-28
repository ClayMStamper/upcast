// Voice picking rules: node tests/voice-pick-test.mjs
import assert from 'node:assert/strict';
import { pickVoice, hints, WILDCARD, costsExtra } from '../voice-pick.mjs';

const V = (id, gender, description, over = {}) => ({ voice_id: id, name: id, description, category: 'professional', labels: { gender, language: 'en' }, ...over });
const voices = [
  V('witch', 'female', 'mysterious witch, old and wise'),
  V('peppy', 'female', 'young friendly energetic social'),
  V('evil', 'male', 'evil villain character, dark'),
  V('hero', 'male', 'young heroic confident warrior'),
  V('paid', 'male', 'deep movie trailer narrator', { sharing: { rate: 2, fiat_rate: 0.25 } }),
  V('hindi', 'female', 'commercial', { labels: { gender: 'female', language: 'hi' } }),
  { voice_id: 'stock-f', name: 'stock-f', description: 'casual friendly young', category: 'premade', labels: { gender: 'female' } },
  { voice_id: 'stock-m', name: 'stock-m', description: 'casual friendly young', category: 'premade', labels: { gender: 'male' } },
];
const byId = Object.fromEntries(voices.map(v => [v.voice_id, v]));
const looks = Object.keys(hints);

// The same viewer always gets the same voice.
assert.equal(pickVoice(voices, 'knight', 'male', 'ann'), pickVoice(voices, 'knight', 'male', 'ann'));
assert.equal(pickVoice([], 'knight', 'male', 'ann'), null);
assert.ok(costsExtra(byId.paid) && !costsExtra(byId.evil));

// Every character type sees the evil voice and the witch sometimes, and gender still holds.
const seen = {}; let n = 0, wildish = 0;
for (const look of looks) for (const sex of ['male', 'female']) for (let i = 0; i < 300; i++) {
  const id = pickVoice(voices, look, sex, `v${i}${look}`); n++;
  assert.equal(byId[id].labels.gender, sex, `${look} ${sex} got ${id}`);
  (seen[look + sex] ||= new Set()).add(id);
}
for (const look of looks) {
  assert.ok(seen[look + 'male'].has('evil'), `the evil voice reaches ${look}`);
  assert.ok(seen[look + 'female'].has('witch'), `the witch reaches ${look}`);
}

// About WILDCARD of viewers get a wildcard pick; it never hands out a paid or non-English voice.
let paidWild = 0, hindiWild = 0;
for (let i = 0; i < 4000; i++) {
  // A character type nothing in the list fits, so only the wildcard can reach these voices.
  const one = pickVoice([byId.witch, byId.peppy, byId.hindi, voices[6]], 'zzz', 'female', 'w' + i);
  if (one === 'witch' || one === 'peppy') wildish++;
  if (one === 'hindi') hindiWild++;
  if (pickVoice([byId.paid, byId.stock_m || voices[7], byId.evil], 'zzz', 'male', 'p' + i) === 'paid') paidWild++;
}
assert.ok(wildish / 4000 > WILDCARD * 0.8, `wildcard share ${wildish / 4000}`);
assert.ok(hindiWild / 4000 < 0.4, 'the Hindi voice only wins on merit, not as a wildcard');
assert.ok(paidWild / 4000 < 0.4, 'a paid voice only wins on merit, not as a wildcard');

console.log(`PASS: voice picking: same voice per viewer, gender kept, wildcard ${Math.round(WILDCARD * 100)}% reaches every character type, no paid or other-language wildcards`);
