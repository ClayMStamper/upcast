// Spotify Web API for song requests: sign-in (Authorization Code with PKCE, no client
// secret) and the five calls the request line needs. Nothing here knows about chat.
//
// The streamer registers their own Spotify app (Development Mode is enough: the owner needs
// Premium) with the redirect URI below, and gives Upcast its Client ID.
import { createHash, randomBytes } from 'node:crypto';

export const PORT = 43821;
export const REDIRECT = `http://127.0.0.1:${PORT}/callback`;
const SCOPES = 'user-read-playback-state user-modify-playback-state user-read-currently-playing';
const ACCOUNTS = 'https://accounts.spotify.com';
const API = 'https://api.spotify.com/v1';

// Spotify can hang: no call waits longer than this (requests are handled one at a time, so a
// call that never returned would stop every request after it).
export const CALL_TIMEOUT_MS = 10000;
const callName = path => ({ '/me': 'profile', '/search': 'search', '/me/player/queue': 'queue', '/me/player/next': 'skip',
    '/me/player/currently-playing': 'now playing' }[path] || (path.startsWith('/tracks/') ? 'song link' : path));
// fetch with the time limit; a timeout becomes a SpotifyError the panel can show.
async function timedFetch(url, options, what) {
    try { return await fetch(url, { ...options, signal: AbortSignal.timeout(CALL_TIMEOUT_MS) }); }
    catch (e) {
        if (e?.name === 'TimeoutError' || e?.name === 'AbortError') throw new SpotifyError(0, `${what}: Spotify didn't answer`);
        throw e;
    }
}

const base64url = b => b.toString('base64').replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');

// A fresh verifier and its challenge for one sign-in.
export function pkce() {
    const verifier = base64url(randomBytes(64));
    const challenge = base64url(createHash('sha256').update(verifier).digest());
    return { verifier, challenge, state: base64url(randomBytes(16)) };
}

export function authorizeUrl(clientId, { challenge, state }) {
    const q = new URLSearchParams({ client_id: clientId, response_type: 'code', redirect_uri: REDIRECT,
        code_challenge_method: 'S256', code_challenge: challenge, scope: SCOPES, state });
    return `${ACCOUNTS}/authorize?${q}`;
}

// The saved sign-in no longer works (revoked, replaced or older than 180 days).
export class SignedOut extends Error {}
// Spotify answered with an error worth showing to the streamer.
export class SpotifyError extends Error {
    constructor(status, message, reason) { super(message); this.status = status; this.reason = reason; }
}

const trackOf = t => t && t.type !== 'episode' && t.uri ? {
    uri: t.uri,
    title: t.name || '',
    artist: (t.artists || []).map(a => a.name).filter(Boolean).join(', '),
    ms: Number(t.duration_ms) || 0,
    explicit: !!t.explicit,
} : null;

export class SpotifyApi {
    // onRefresh(token) is called with every new refresh token, to be saved by Upcast.
    constructor(clientId, refreshToken, onRefresh = () => {}) {
        this.clientId = clientId;
        this.refreshToken = refreshToken || '';
        this.onRefresh = onRefresh;
        this.access = ''; this.expires = 0;
        this.quietUntil = 0;   // after "slow down" (429): no calls until then
    }

    async #tokenRequest(fields) {
        const res = await timedFetch(`${ACCOUNTS}/api/token`, {
            method: 'POST',
            headers: { 'Content-Type': 'application/x-www-form-urlencoded' },
            body: new URLSearchParams({ client_id: this.clientId, ...fields }),
        }, 'sign-in');
        const json = await res.json().catch(() => ({}));
        if (!res.ok) {
            if (json.error === 'invalid_grant' || json.error === 'invalid_client') throw new SignedOut(json.error_description || json.error);
            throw new SpotifyError(res.status, json.error_description || json.error || `sign-in failed (${res.status})`);
        }
        this.access = json.access_token;
        this.expires = Date.now() + (Number(json.expires_in) || 3600) * 1000;
        // Spotify only sometimes sends a new refresh token; the old one then stops working.
        if (json.refresh_token && json.refresh_token !== this.refreshToken) {
            this.refreshToken = json.refresh_token;
            this.onRefresh(this.refreshToken);
        }
    }

    // Finish a sign-in: the code from the redirect plus the verifier of that sign-in.
    exchange(code, verifier) {
        return this.#tokenRequest({ grant_type: 'authorization_code', code, redirect_uri: REDIRECT, code_verifier: verifier });
    }

    async #token() {
        if (this.access && Date.now() < this.expires - 60000) return this.access;
        if (!this.refreshToken) throw new SignedOut('not signed in');
        await this.#tokenRequest({ grant_type: 'refresh_token', refresh_token: this.refreshToken });
        return this.access;
    }

    async #call(method, path, query, again = true) {
        const url = `${API}${path}${query ? '?' + new URLSearchParams(query) : ''}`;
        const call = callName(path);
        if (Date.now() < this.quietUntil)
            throw new SpotifyError(429, `${call}: Spotify asked to slow down (${Math.ceil((this.quietUntil - Date.now()) / 1000)} s)`);
        const res = await timedFetch(url, { method, headers: { Authorization: `Bearer ${await this.#token()}` } }, call);
        if (res.status === 401 && again) { this.access = ''; return this.#call(method, path, query, false); }
        if (res.status === 204 || res.status === 202) return null;
        const text = await res.text();
        let json = null; try { json = text ? JSON.parse(text) : null; } catch {}
        if (!res.ok) {
            const e = json?.error || {};
            const wait = Number(res.headers.get('retry-after')) || 0;
            if (res.status === 429) this.quietUntil = Date.now() + Math.min(wait || 30, 600) * 1000;
            const message = `${call}: ` + (res.status === 429 ? `Spotify asked to slow down${wait ? ` (${wait} s)` : ''}`
                : res.status === 403 && /premium/i.test(e.message || '') ? 'Spotify Premium is needed'
                : e.message || `Spotify error ${res.status}`);
            throw new SpotifyError(res.status, message, e.reason);
        }
        return json;
    }

    // The account's name, only to show in the panel. Some sign-ins aren't allowed to read the
    // profile ("Insufficient client scope"): that's fine, requests don't need it.
    async me() {
        try {
            const me = await this.#call('GET', '/me');
            return { name: me?.display_name || me?.id || '' };
        } catch (e) {
            if (e instanceof SpotifyError && (e.status === 403 || e.status === 404)) return { name: '' };
            throw e;
        }
    }

    // No market= parameter: "from_token" needs a permission Upcast doesn't ask for, and a
    // signed-in search already uses the account's country.
    async search(q, limit = 10) {
        const r = await this.#call('GET', '/search', { q, type: 'track', limit: String(Math.min(limit, 10)) });
        return (r?.tracks?.items || []).map(trackOf).filter(Boolean);
    }

    async track(id) {
        try { return trackOf(await this.#call('GET', `/tracks/${id}`)); }
        catch (e) { if (e instanceof SpotifyError && (e.status === 404 || e.status === 400)) return null; throw e; }
    }

    // What's playing now: {uri, progress, duration, playing}, or null when nothing is.
    async current() {
        const r = await this.#call('GET', '/me/player/currently-playing');
        const t = trackOf(r?.item);
        if (!t) return null;
        return { uri: t.uri, progress: Number(r.progress_ms) || 0, duration: t.ms, playing: !!r.is_playing };
    }

    queue(uri) { return this.#call('POST', '/me/player/queue', { uri }); }

    next() { return this.#call('POST', '/me/player/next'); }
}
