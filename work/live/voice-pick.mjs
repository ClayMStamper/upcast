// Which ElevenLabs voice a viewer gets. A viewer keeps the same voice: the choice comes from a
// hash of their seed, never from chance.
//
// Most viewers get a voice that fits their character (its type and the voice's description),
// with a lean towards voices the streamer added themselves. A share of viewers (WILDCARD) get
// any of the streamer's own character voices instead, whatever their character, so voices
// like a witch or a villain turn up for everyone now and then.

export const hash = s => { let h = 2166136261; for (const c of s) { h ^= c.codePointAt(0); h = Math.imul(h, 16777619) >>> 0; } h ^= h >>> 15; h = Math.imul(h, 0x2c1b3c6d) >>> 0; return (h ^ (h >>> 12)) >>> 0; };

// Words in a voice's description that suit each character type.
export const hints = {
  casual: ['casual', 'conversational', 'young', 'friendly', 'energetic', 'upbeat', 'social', 'anime', 'teen'],
  knight: ['strong', 'confident', 'heroic', 'deep', 'warrior', 'brave', 'commanding', 'hero', 'shonen', 'determined'],
  barbarian: ['gruff', 'deep', 'rough', 'warrior', 'viking', 'loud', 'gravelly'],
  ranger: ['calm', 'adventure', 'young', 'confident', 'casual', 'cool', 'anime', 'stoic'],
  wizard: ['old', 'wise', 'wizard', 'storyteller', 'narrat', 'mysterious', 'fantasy'],
  pirate: ['pirate', 'gruff', 'raspy', 'rough', 'sailor', 'old'],
  royal: ['british', 'posh', 'elegant', 'regal', 'sophisticated', 'royal', 'princess', 'prince', 'tsundere', 'noble'],
  orc: ['monster', 'deep', 'gravelly', 'growl', 'villain', 'ogre', 'troll', 'raspy', 'demon', 'evil'],
  beast: ['cartoon', 'squeaky', 'high', 'goofy', 'funny', 'childish', 'animated', 'chipmunk', 'cute', 'anime', 'kawaii', 'mascot', 'catgirl'],
  lizard: ['cartoon', 'creature', 'raspy', 'sneaky', 'goblin', 'animated'],
  undead: ['creepy', 'spooky', 'ghost', 'horror', 'zombie', 'raspy', 'old', 'whisper', 'yandere', 'villain', 'dark'],
};

export const OWN_BONUS = 3;        // a voice the streamer added beats a default one this much
export const WILDCARD = 0.25;      // share of viewers who get any of the streamer's own voices

const gender = v => ((v.labels || {}).gender || '').toLowerCase();
const own = v => v.category !== 'premade';
// Costs more than the plan's credits: more credits a character, or money on top.
export const costsExtra = v => !!(v.sharing && ((Number(v.sharing.rate) || 1) > 1 || Number(v.sharing.fiat_rate) > 0));
// Made for another language (no language label counts as fine).
const english = v => { const l = String((v.labels || {}).language || 'en').toLowerCase(); return l === 'en' || l.startsWith('en-'); };

// Voices of the character's gender (or neutral ones); every voice if the account has none.
function forGender(voices, sex) {
  const want = sex === 'female' ? 'female' : 'male';
  let list = voices.filter(v => gender(v) === want);
  if (list.length < 2) list = list.concat(voices.filter(v => !gender(v) || gender(v) === 'neutral'));
  return list.length ? list : voices;
}

// The voice id for a viewer: look is their character type, sex 'male'/'female', seed theirs.
export function pickVoice(voices, look, sex, seed) {
  if (!voices || !voices.length) return null;
  const list = forGender(voices, sex);

  // The wildcard: one of the streamer's own voices, whatever the character. Voices that cost
  // extra or were made for another language are left out of it (they can still fit on merit).
  const wild = list.filter(v => own(v) && !costsExtra(v) && english(v));
  if (wild.length && hash(seed + 'wild') % 1000 < WILDCARD * 1000)
    return wild[hash(seed + 'wildpick') % wild.length].voice_id;

  const words = hints[look] || hints.casual;
  const scored = list.map(v => {
    const about = [v.name, v.description, ...Object.values(v.labels || {})].join(' ').toLowerCase();
    let score = words.reduce((s, w) => s + (about.includes(w) ? 2 : 0), 0);
    if (own(v)) score += OWN_BONUS;
    return { v, score };
  }).sort((a, b) => b.score - a.score);
  // The best matches, plus a few close ones, so a type isn't one voice for everybody.
  const best = scored[0].score, pool = scored.filter(s => s.score >= best - 2).slice(0, 5);
  while (pool.length < Math.min(3, scored.length)) pool.push(scored[pool.length]);
  return pool[hash(seed + 'eleven') % pool.length].v.voice_id;
}
