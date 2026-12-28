// Tests the request rules with a pretend Spotify: node requests-test.mjs
import assert from 'node:assert/strict';
import { RequestLine, LIMITS, queriesFor, trackIdOf } from './requests-core.mjs';

const song = (n, extra = {}) => ({ uri: `spotify:track:${n}`, title: `Song ${n}`, artist: `Artist ${n}`, ms: 200000, explicit: false, ...extra });
const catalog = {
    'blinding lights': [song('bl')],
    'track:blinding lights artist:the weeknd': [song('blw')],
    'rude': [song('rude', { explicit: true }), song('rude2')],
    'only rude': [song('x', { explicit: true })],
    'epic': [song('epic', { ms: LIMITS.maxMs + 1 })],
};
function fakeSpotify() {
    const s = {
        queued: [], skipped: 0, playing: null,
        search: async q => catalog[q.toLowerCase()] || [],
        track: async id => id === 'a'.repeat(22) ? song('linked') : null,
        queue: async uri => { s.queued.push(uri); },
        next: async () => { s.skipped++; },
        current: async () => s.playing,
    };
    return s;
}

assert.deepEqual(queriesFor('Blinding Lights by The Weeknd'), ['track:Blinding Lights artist:The Weeknd', 'Blinding Lights by The Weeknd']);
assert.deepEqual(queriesFor('rude'), ['rude']);
assert.equal(trackIdOf('https://open.spotify.com/track/' + 'a'.repeat(22) + '?si=x'), 'a'.repeat(22));
assert.equal(trackIdOf('spotify:track:' + 'b'.repeat(22)), 'b'.repeat(22));
assert.equal(trackIdOf('hello'), null);

{   // Accepting, refusing and the rules per viewer
    const sp = fakeSpotify(), line = new RequestLine(sp, { clean: true });
    assert.equal((await line.request('u1', 'Ann', '')).reason, 'empty');
    const a = await line.request('u1', 'Ann', 'blinding lights');
    assert.ok(a.ok); assert.equal(a.position, 1); assert.equal(a.item.uri, 'spotify:track:bl');
    assert.equal((await line.request('u1', 'Ann', 'rude')).reason, 'one');
    assert.equal((await line.request('u2', 'Bo', 'blinding lights')).reason, 'dup');
    assert.equal((await line.request('u2', 'Bo', 'nothing at all')).reason, 'none');
    assert.equal((await line.request('u2', 'Bo', 'only rude')).reason, 'clean');
    assert.equal((await line.request('u2', 'Bo', 'epic')).reason, 'long');
    const b = await line.request('u2', 'Bo', 'rude');          // clean only: the clean version
    assert.ok(b.ok); assert.equal(b.item.uri, 'spotify:track:rude2');
    const c = await line.request('u3', 'Cy', 'Blinding Lights by The Weeknd');
    assert.equal(c.item.uri, 'spotify:track:blw');
    const d = await line.request('u4', 'Di', 'https://open.spotify.com/track/' + 'a'.repeat(22));
    assert.equal(d.item.uri, 'spotify:track:linked');
    // Two at once from one viewer: only one gets in.
    const [e1, e2] = await Promise.all([line.request('u5', 'Ed', 'rude'), line.request('u5', 'Ed', 'blinding lights')]);
    assert.ok(e1.ok !== e2.ok || (!e1.ok && !e2.ok));
    line.clean = false;
    const f = await line.request('u6', 'Fi', 'only rude');
    assert.ok(f.ok);
}

{   // The line is full at LIMITS.waiting
    const sp = fakeSpotify(), line = new RequestLine(sp, { clean: false });
    for (let i = 0; i < LIMITS.waiting; i++) catalog['s' + i] = [song('s' + i)];
    for (let i = 0; i < LIMITS.waiting; i++) assert.ok((await line.request('v' + i, 'V', 's' + i)).ok);
    catalog.more = [song('more')];
    assert.equal((await line.request('late', 'L', 'more')).reason, 'full');
}

{   // Handing requests to Spotify one at a time, right away, and noticing when they play
    const sp = fakeSpotify(), line = new RequestLine(sp, { clean: true });
    await line.request('u1', 'Ann', 'blinding lights');
    await line.request('u2', 'Bo', 'rude');
    sp.playing = { uri: 'spotify:track:other', progress: 10000, duration: 200000, playing: true };
    assert.ok(await line.step());
    assert.deepEqual(sp.queued, ['spotify:track:bl']);                 // in Spotify's queue at once
    assert.equal(line.items[0].state, 'next');
    sp.playing.progress = 190000;
    await line.step();
    assert.equal(sp.queued.length, 1);                                 // one at a time
    // The streamer skips the song playing: the request plays next.
    sp.playing = { uri: 'spotify:track:bl', progress: 1000, duration: 200000, playing: true };
    assert.ok(await line.step());
    assert.equal(line.playing.nick, 'Ann');
    assert.equal(line.view()[0].state, 'now');
    assert.deepEqual(sp.queued, ['spotify:track:bl', 'spotify:track:rude2']);   // the next goes in as it starts
    await line.step();
    assert.equal(sp.queued.length, 2);                                 // never two during one song
    // Paused: it still goes into the queue, so pressing next plays it.
    const paused = new RequestLine(fakeSpotify());
    paused.api.playing = { uri: 'x', progress: 5000, duration: 200000, playing: false };
    await paused.request('p', 'P', 'blinding lights');
    await paused.step();
    assert.deepEqual(paused.api.queued, ['spotify:track:bl']);
    // A removed request already in Spotify's queue asks for quick checks until it's skipped.
    await line.skip(line.items[0].id);
    assert.equal(line.urgent, true);
}

{   // Skipping: waiting, already handed over, playing now; and clearing
    const sp = fakeSpotify(), line = new RequestLine(sp, { clean: true });
    const a = await line.request('u1', 'Ann', 'blinding lights');
    const b = await line.request('u2', 'Bo', 'rude');
    assert.ok(await line.skip(b.item.id));
    assert.equal(line.items.length, 1);
    sp.playing = { uri: 'o', progress: 199000, duration: 200000, playing: true };
    await line.step();
    assert.ok(await line.skip(a.item.id));
    assert.equal(line.items[0].skip, true);                            // still in Spotify's queue
    assert.ok((await line.request('u1', 'Ann', 'rude')).ok);           // its viewer may ask again
    sp.playing = { uri: 'spotify:track:bl', progress: 0, duration: 200000, playing: true };
    await line.step();
    assert.equal(sp.skipped, 1); assert.equal(line.playing, null);     // skipped when it came up
    // Ann's second request went straight into Spotify's queue: clearing marks it to be skipped.
    line.clear();
    assert.ok(line.items.every(x => x.state === 'next' && x.skip));
}

{   // A request Spotify never plays is let go after a few songs
    const sp = fakeSpotify(), line = new RequestLine(sp);
    await line.request('u1', 'Ann', 'blinding lights');
    sp.playing = { uri: 't0', progress: 199000, duration: 200000, playing: true };
    await line.step();
    for (let i = 1; i <= LIMITS.lostAfterChanges; i++) {
        sp.playing = { uri: 't' + i, progress: 0, duration: 200000, playing: true };
        await line.step();
    }
    assert.equal(line.items.length, 0);
    assert.equal(line.watching, false);
}

console.log('PASS: song requests: rules, handing over, skipping, lost requests');
