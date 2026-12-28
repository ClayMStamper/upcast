// Song requests through Spicetify (https://spicetify.app), for streamers without Premium or
// without a Spotify developer app: the Upcast extension inside the Spotify desktop app
// (spicetify-extension.js) connects here and does the searching and queueing with the app's
// own session. SpicetifyBridge has the same calls as SpotifyApi, so the request line
// (requests-core.mjs) works with either.
import { WebSocketServer } from 'ws';
import { SpotifyError } from './spotify-api.mjs';

export const BRIDGE_PORT = 43822;

export class SpicetifyBridge {
    // key: the pairing key written into the extension; onState(connected) on (dis)connect.
    constructor(key, onState = () => {}) {
        this.key = key; this.onState = onState;
        this.socket = null; this.waiting = new Map(); this.nextId = 1;
        this.server = new WebSocketServer({
            host: '127.0.0.1', port: BRIDGE_PORT,
            verifyClient: ({ req }) => new URL(req.url, 'http://127.0.0.1').searchParams.get('key') === this.key,
        });
        this.server.on('error', e => this.onState(false, e.code === 'EADDRINUSE' ? `Port ${BRIDGE_PORT} is in use` : e.message));
        this.server.on('connection', ws => {
            if (this.socket) this.socket.close();       // the newest Spotify window wins
            this.socket = ws;
            ws.on('message', data => {
                let m; try { m = JSON.parse(String(data)); } catch { return; }
                const w = this.waiting.get(m.id); if (!w) return;
                this.waiting.delete(m.id); clearTimeout(w.timer);
                if (m.error) w.reject(new SpotifyError(0, String(m.error))); else w.resolve(m.result ?? null);
            });
            ws.on('close', () => {
                if (this.socket !== ws) return;
                this.socket = null;
                for (const w of this.waiting.values()) { clearTimeout(w.timer); w.reject(new SpotifyError(0, 'Spotify closed')); }
                this.waiting.clear();
                this.onState(false);
            });
            this.onState(true);
        });
    }
    get connected() { return !!this.socket; }
    close() { try { this.socket?.close(); this.server.close(); } catch {} }

    #call(op, ...args) {
        if (!this.socket) return Promise.reject(new SpotifyError(0, "Spotify isn't open"));
        const id = this.nextId++;
        return new Promise((resolve, reject) => {
            const timer = setTimeout(() => { this.waiting.delete(id); reject(new SpotifyError(0, "Spotify didn't answer")); }, 10000);
            this.waiting.set(id, { resolve, reject, timer });
            this.socket.send(JSON.stringify({ id, op, args }));
        });
    }
    me() { return this.#call('me'); }
    search(q, limit = 10) { return this.#call('search', q, Math.min(limit, 10)).then(r => r || []); }
    track(id) { return this.#call('track', id); }
    current() { return this.#call('current'); }
    queue(uri) { return this.#call('queue', uri); }
    next() { return this.#call('next'); }
}
