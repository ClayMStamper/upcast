// Spotify Web API module against a fake Spotify (no network, no account).
// Run: node tests/spotify-api-test.mjs
import assert from 'node:assert/strict';
import { SpotifyApi, SignedOut, SpotifyError, authorizeUrl, pkce, CALL_TIMEOUT_MS } from '../spotify-api.mjs';

// The real helper stays alive reading Upcast's input; here a timer does that (AbortSignal.timeout
// alone doesn't keep Node running).
const alive = setInterval(() => {}, 1000);
const calls = [];
let routes = {};
globalThis.fetch = async (url, opts = {}) => {
    const u = new URL(url);
    calls.push({ path: u.pathname, query: Object.fromEntries(u.searchParams), method: opts.method || 'GET' });
    const key = (opts.method || 'GET') + ' ' + u.pathname;
    const route = routes[key] || routes[u.pathname];
    if (!route) return new Response('{"error":{"message":"no route"}}', { status: 500 });
    return route(u, opts);
};
const json = (body, status = 200, headers = {}) => new Response(JSON.stringify(body), { status, headers });
const token = (extra = {}) => () => json({ access_token: 'A' + Math.random(), expires_in: 3600, ...extra });
const track = (id, more = {}) => ({ type: 'track', uri: 'spotify:track:' + id, name: 'Song ' + id, artists: [{ name: 'X' }, { name: 'Y' }], duration_ms: 200000, explicit: false, ...more });

// 1. The sign-in link asks for exactly the permissions the calls need, and no market setting.
{
    const url = new URL(authorizeUrl('c'.repeat(32), pkce()));
    assert.equal(url.searchParams.get('scope'), 'user-read-playback-state user-modify-playback-state user-read-currently-playing');
    assert.equal(url.searchParams.get('redirect_uri'), 'http://127.0.0.1:43821/callback');
    assert.equal(url.searchParams.get('code_challenge_method'), 'S256');
}
// 2. Search: no market parameter, at most 10 results, episodes dropped, artists joined.
{
    routes = { '/api/token': token(), '/v1/search': () => json({ tracks: { items: [track('a'), { type: 'episode', uri: 'spotify:episode:e' }, track('b', { explicit: true })] } }) };
    const api = new SpotifyApi('c', 'R');
    const found = await api.search('hello', 50);
    assert.equal(found.length, 2);
    assert.equal(found[0].artist, 'X, Y');
    const q = calls.find(c => c.path === '/v1/search').query;
    assert.equal(q.limit, '10'); assert.equal(q.market, undefined);
}
// 3. A rotated refresh token is handed to Upcast to save; an expired access token is renewed once.
{
    let saved = '', first = true;
    routes = { '/api/token': token({ refresh_token: 'R2' }), '/v1/me/player/currently-playing': () => {
        if (first) { first = false; return json({ error: { message: 'expired' } }, 401); }
        return json({ item: track('n'), progress_ms: 1000, is_playing: true });
    } };
    const api = new SpotifyApi('c', 'R1', t => (saved = t));
    const cur = await api.current();
    assert.equal(saved, 'R2'); assert.equal(cur.uri, 'spotify:track:n'); assert.equal(cur.playing, true);
}
// 4. A revoked sign-in is SignedOut; Premium and scope errors name the call.
{
    routes = { '/api/token': () => json({ error: 'invalid_grant', error_description: 'Refresh token revoked' }, 400) };
    await assert.rejects(new SpotifyApi('c', 'R').search('x'), SignedOut);
    routes = { '/api/token': token(), 'POST /v1/me/player/queue': () => json({ error: { message: 'Player command failed: Premium required', reason: 'PREMIUM_REQUIRED' } }, 403),
               '/v1/search': () => json({ error: { message: 'Insufficient client scope' } }, 403), '/v1/me': () => json({ error: { message: 'Insufficient client scope' } }, 403) };
    const api = new SpotifyApi('c', 'R');
    await assert.rejects(api.queue('spotify:track:a'), e => e instanceof SpotifyError && e.message === 'queue: Spotify Premium is needed');
    await assert.rejects(api.search('x'), e => e.message === 'search: Insufficient client scope');
    assert.deepEqual(await api.me(), { name: '' });   // profile is optional
}
// 5. "Slow down" (429): the wait is respected without calling Spotify again.
{
    let hits = 0;
    routes = { '/api/token': token(), '/v1/search': () => { hits++; return json({ error: { message: 'rate' } }, 429, { 'retry-after': '7' }); } };
    const api = new SpotifyApi('c', 'R');
    await assert.rejects(api.search('x'), e => e.status === 429 && /slow down \(7 s\)/.test(e.message));
    await assert.rejects(api.search('x'), e => e.status === 429);
    assert.equal(hits, 1, 'no second call during the wait');
    let hits2 = 0;
    routes['/v1/search'] = () => { hits2++; return json({}, 429); };
    const api2 = new SpotifyApi('c', 'R');
    await assert.rejects(api2.search('x'));
    assert.ok(api2.quietUntil - Date.now() > 25000, 'no retry-after: waits about 30 s');
}
// 6. A Spotify that never answers: the call fails after the time limit instead of hanging.
{
    routes = { '/api/token': token(), '/v1/search': (u, opts) => new Promise((_, reject) =>
        opts.signal.addEventListener('abort', () => reject(Object.assign(new Error('timeout'), { name: 'TimeoutError' })))) };
    const api = new SpotifyApi('c', 'R');
    const t0 = Date.now();
    await assert.rejects(api.search('x'), e => e instanceof SpotifyError && e.message === "search: Spotify didn't answer");
    const took = Date.now() - t0;
    assert.ok(took >= CALL_TIMEOUT_MS - 200 && took < CALL_TIMEOUT_MS + 2000, `timed out after ${took} ms`);
}
// 7. Links: unknown or bad track ids are "not found", not errors; podcasts playing count as nothing.
{
    routes = { '/api/token': token(), '/v1/tracks/zzzzzzzzzzzzzzzzzzzzzz': () => json({ error: { message: 'invalid id' } }, 400),
               '/v1/me/player/currently-playing': () => json({ item: { type: 'episode', uri: 'spotify:episode:x' }, currently_playing_type: 'episode' }) };
    const api = new SpotifyApi('c', 'R');
    assert.equal(await api.track('zzzzzzzzzzzzzzzzzzzzzz'), null);
    assert.equal(await api.current(), null);
    routes['/v1/me/player/currently-playing'] = () => new Response(null, { status: 204 });
    assert.equal(await api.current(), null);
}
clearInterval(alive);
console.log('PASS: Spotify API: permissions, search, token rotation, errors, slow down, time limit, links, podcasts');
