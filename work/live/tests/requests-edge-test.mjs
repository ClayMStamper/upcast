// Request line edge cases: crowds, spam, failures mid-request, odd Spotify states.
// Run: node tests/requests-edge-test.mjs
import assert from 'node:assert/strict';
import { RequestLine, LIMITS, queriesFor, trackIdOf } from '../requests-core.mjs';

const T = (id, ms = 200000, explicit = false) => ({ uri: 'spotify:track:' + id.padEnd(22, '0'), title: id, artist: 'A', ms, explicit });
function fakeSpotify(over = {}) {
    const s = { playing: { uri: 'spotify:track:base'.padEnd(36, '0'), progress: 0, duration: 200000, playing: true }, queued: [], nexts: 0,
        search: async q => [T(q.replace(/^track:/, '').split(' artist:')[0].slice(0, 20))],
        track: async id => T(id), current: async () => s.playing, queue: async u => { s.queued.push(u); }, next: async () => { s.nexts++; }, ...over };
    return s;
}

// 1. One viewer spamming five requests at once: one is taken.
{
    const line = new RequestLine(fakeSpotify(), { clean: false });
    const r = await Promise.all([1, 2, 3, 4, 5].map(i => line.request('spam', 'Spam', 'song' + i)));
    assert.equal(r.filter(x => x.ok).length, 1);
    assert.ok(r.filter(x => !x.ok).every(x => x.reason === 'one'));
}
// 2. Twenty viewers at once: the line takes ten, in the order they asked.
{
    const line = new RequestLine(fakeSpotify(), { clean: false });
    const r = await Promise.all(Array.from({ length: 20 }, (_, i) => line.request('u' + i, 'U' + i, 'tune' + i)));
    assert.equal(r.filter(x => x.ok).length, LIMITS.waiting);
    assert.deepEqual(line.items.map(x => x.user), Array.from({ length: 10 }, (_, i) => 'u' + i));
    assert.ok(r.slice(10).every(x => x.reason === 'full'));
}
// 3. Spotify failing in the middle of one request doesn't block the next one.
{
    let n = 0;
    const line = new RequestLine(fakeSpotify({ search: async q => { if (n++ === 0) throw new Error('boom'); return [T('ok')]; } }), { clean: false });
    await assert.rejects(line.request('a', 'A', 'x'));
    const r = await line.request('b', 'B', 'y');
    assert.equal(r.ok, true);
}
// 4. Clean only: explicit versions are skipped for a clean one; only-explicit is refused.
{
    const line = new RequestLine(fakeSpotify({ search: async () => [T('dirty', 200000, true), T('clean')] }), { clean: true });
    assert.equal((await line.request('a', 'A', 'x')).item.title, 'clean');
    const only = new RequestLine(fakeSpotify({ search: async () => [T('dirty', 200000, true)] }), { clean: true });
    assert.equal((await only.request('a', 'A', 'x')).reason, 'clean');
}
// 5. Long songs and zero-length tracks are refused.
{
    const line = new RequestLine(fakeSpotify({ search: async () => [T('long', LIMITS.maxMs + 1), T('zero', 0)] }), { clean: false });
    assert.equal((await line.request('a', 'A', 'x')).reason, 'long');
}
// 6. Asking for the song that's playing right now (not a request): what happens next?
{
    const s = fakeSpotify();
    const line = new RequestLine(s, { clean: false });
    s.search = async () => [{ ...T('x'), uri: s.playing.uri }];
    const r = await line.request('a', 'A', 'the one playing');
    // It is queued; Spotify then plays it again, and the line must notice.
    s.playing = { ...s.playing, progress: 190000 };
    await line.step();
    assert.equal(s.queued.length, r.ok ? 1 : 0);
    if (r.ok) {
        s.playing = { ...s.playing, progress: 1000 };   // the same song, from the start
        await line.step();
        assert.ok(line.playing && line.playing.user === 'a', 'the replay is recognised as the request');
        assert.equal(line.items.length, 0);
    }
}
// 7. Links and "by" parsing.
{
    assert.equal(trackIdOf('https://open.spotify.com/intl-de/track/4uLU6hMCjMI75M1A2tKUQC?si=abc'), '4uLU6hMCjMI75M1A2tKUQC');
    assert.equal(trackIdOf('spotify:track:4uLU6hMCjMI75M1A2tKUQC'), '4uLU6hMCjMI75M1A2tKUQC');
    assert.equal(trackIdOf('https://open.spotify.com/album/4uLU6hMCjMI75M1A2tKUQC'), null);
    assert.deepEqual(queriesFor('Stand by Me by Ben E. King'), ['track:Stand by Me artist:Ben E. King', 'Stand by Me by Ben E. King']);
    assert.deepEqual(queriesFor('Blinding Lights - The Weeknd'), ['track:Blinding Lights artist:The Weeknd', 'Blinding Lights - The Weeknd']);
    assert.deepEqual(queriesFor('Bye Bye Bye'), ['Bye Bye Bye']);
}
// 8. Spotify paused, or nothing playing: nothing is handed over; a skipped "next" is skipped when it plays.
{
    const s = fakeSpotify();
    const line = new RequestLine(s, { clean: false });
    await line.request('a', 'A', 'p');
    s.playing = { ...s.playing, progress: 195000, playing: false };
    await line.step(); assert.equal(s.queued.length, 1);   // paused: still queued, so "next" plays it
    s.current = async () => null; assert.equal(await line.step(), false);
    s.current = async () => s.playing;
    s.playing = { ...s.playing, playing: true };
    await line.step(); assert.equal(s.queued.length, 1);
    await line.skip(line.items[0].id);
    s.playing = { uri: s.queued[0], progress: 0, duration: 200000, playing: true };
    await line.step(); assert.equal(s.nexts, 1);
}
console.log('PASS: request line edge cases: spam, crowds, failures, clean, long songs, links, paused');
