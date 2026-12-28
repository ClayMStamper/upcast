// Song requests helper for Upcast: joins the request rules (requests-core.mjs) to Spotify,
// either through the Web API (spotify-api.mjs: needs Premium and the streamer's own Spotify
// app) or through Spicetify (spicetify-bridge.mjs: the Upcast extension inside the Spotify
// desktop app). Started by Upcast as: node spotify.mjs
//
// Upcast -> helper, one tab-separated line each on stdin:
//   config   <client id>  <refresh token>  <requests on 0|1>  <clean only 0|1>  <premium|spicetify>  <pairing key>
//   login                          start a Spotify sign-in in the browser (Premium)
//   logout                         forget the sign-in
//   spicetify-install              put the Upcast extension into Spicetify and apply it
//   request  <user id>  <nickname>  <song: the text after !request>
//   skip     <request id>
//   clear                          empty the line (requests already in Spotify's queue are skipped when they play)
// helper -> Upcast on stdout:
//   status   <noclient|signedout|signingin|connecting|noapp|connected|error>  <detail>
//   open     <url>                 open this sign-in page in the browser
//   token    <refresh token>       save it (empty: forget it)
//   installed <0|1>  <message>     result of spicetify-install
//   added    <user id>  <nickname>  <title>  <artist>  <place in line>
//   refused  <nickname>  <reason for viewers>
//   list, then item <id> <now|next|wait> <title> <artist> <nickname> <skip 0|1> per request, then end
import http from 'node:http';
import { SpotifyApi, SignedOut, SpotifyError, PORT, pkce, authorizeUrl } from './spotify-api.mjs';
import { SpicetifyBridge } from './spicetify-bridge.mjs';
import { install } from './spicetify-install.mjs';
import { RequestLine, REASONS } from './requests-core.mjs';

const clean = s => String(s ?? '').replace(/[\t\r\n\u2028\u2029]+/g, ' ').trim().slice(0, 2000);   // long enough for the sign-in link
const out = (...fields) => { try { process.stdout.write(fields.map(clean).join('\t') + '\n'); } catch {} };

let config = { client: '', refresh: '', on: false, clean: true, mode: 'premium', key: '' };
let api = null, line = null, signIn = null;
let lastStatus = '', name = '';
const status = (state, detail = '') => {
    const s = state + '\t' + detail;
    if (s !== lastStatus) { lastStatus = s; out('status', state, detail); }
};
// A Spotify call worked again after an error.
const recovered = () => { if (api && lastStatus.startsWith('error')) status('connected', name); };

function sendList() {
    out('list');
    for (const r of line ? line.view() : [])
        out('item', String(r.id), r.state, r.title, r.artist, r.nick, r.skip ? '1' : '0');
    out('end');
}

// Errors from Spotify: a lost sign-in clears the saved token; others are shown as they are.
function failed(e) {
    if (e instanceof SignedOut) {
        drop(); config.refresh = '';
        out('token', '');
        status('signedout', 'Spotify sign-in expired');
        return;
    }
    if (api instanceof SpicetifyBridge && !api.connected) { status('noapp'); return; }
    status('error', e instanceof SpotifyError ? e.message : 'Spotify unreachable');
}

function drop() { if (api instanceof SpicetifyBridge) api.close(); api = null; }

// A new way to reach Spotify keeps the requests already in line.
function useApi(next) {
    drop(); api = next;
    const old = line;
    line = new RequestLine(api, { clean: config.clean });
    if (old) { line.items = old.items; line.playing = old.playing; }
}

async function connect() {
    if (config.mode === 'spicetify') {
        if (api instanceof SpicetifyBridge && api.key === config.key) { line.clean = config.clean; return; }
        if (!config.key) { drop(); status('error', 'No pairing key'); return; }
        useApi(new SpicetifyBridge(config.key, (on, why) => {
            if (!on) { status(why ? 'error' : 'noapp', why || ''); return; }
            api.me().then(m => { name = m.name; status('connected', name); }).catch(() => status('connected', 'Spotify'));
        }));
        status('noapp');
        return;
    }
    if (!config.client) { drop(); status('noclient'); return; }
    if (!config.refresh) { drop(); status('signedout'); return; }
    if (api instanceof SpotifyApi && api.clientId === config.client && api.refreshToken === config.refresh) {
        line.clean = config.clean;
        return;
    }
    useApi(new SpotifyApi(config.client, config.refresh, token => { config.refresh = token; out('token', token); }));
    status('connecting');
    try { name = (await api.me()).name; status('connected', name); }
    catch (e) { failed(e); }
}

// ---- Sign-in (Premium): Spotify sends the browser back to 127.0.0.1 with a one-time code.
const page = (title, text) => `<!doctype html><meta charset="utf-8"><title>Upcast</title>
<body style="margin:0;height:100vh;display:grid;place-items:center;background:#101010;color:#e6e6e6;font:16px 'Segoe UI',sans-serif">
<div style="text-align:center"><div style="font-size:22px;font-weight:600;margin-bottom:8px">${title}</div>
<div style="color:#8a8a8a">${text}</div></div></body>`;

function login() {
    if (!config.client) { status('noclient'); return; }
    if (signIn) signIn.stop();
    const pair = pkce();
    const server = http.createServer(async (req, res) => {
        const url = new URL(req.url, `http://127.0.0.1:${PORT}`);
        if (url.pathname !== '/callback') { res.writeHead(404).end(); return; }
        const done = (title, text) => { res.writeHead(200, { 'Content-Type': 'text/html; charset=utf-8' }).end(page(title, text)); };
        if (url.searchParams.get('state') !== pair.state) { done('Sign-in expired', 'Start again from Upcast.'); return; }
        stop();
        if (url.searchParams.get('error')) { done('Not connected', 'Spotify sign-in was cancelled.'); status('signedout', 'Sign-in cancelled'); return; }
        try {
            const fresh = new SpotifyApi(config.client, '', () => {});
            await fresh.exchange(url.searchParams.get('code') || '', pair.verifier);
            config.refresh = fresh.refreshToken;
            out('token', config.refresh);
            done('Upcast is connected to Spotify', 'You can close this tab.');
            drop(); await connect();
        } catch (e) {
            done('Not connected', 'Spotify refused the sign-in. Check the Client ID and the redirect URI.');
            status('signedout', 'Spotify refused the sign-in');
        }
    });
    const stop = () => { clearTimeout(timer); server.close(); if (signIn?.server === server) signIn = null; };
    const timer = setTimeout(() => { stop(); if (!api) status('signedout', 'Sign-in timed out'); }, 5 * 60 * 1000);
    server.on('error', e => { stop(); status('signedout', e.code === 'EADDRINUSE' ? `Port ${PORT} is in use` : e.message); });
    server.listen(PORT, '127.0.0.1', () => { status('signingin'); out('open', authorizeUrl(config.client, pair)); });
    signIn = { server, stop };
}

// ---- Requests from chat
async function request(user, nick, song) {
    if (!config.on || !line) return;
    if (api instanceof SpicetifyBridge && !api.connected) return;   // Spotify isn't open: Upcast says so in the panel
    try {
        const r = await line.request(user, nick, song);
        recovered();
        if (r.ok) { out('added', user, nick, r.item.title, r.item.artist, String(r.position)); sendList(); lastStep = 0; }
        else out('refused', nick, REASONS[r.reason] || REASONS.none);
    } catch (e) { failed(e); }
}

// Watch what Spotify plays while anything is in line: every 4 seconds, every second while a
// removed request waits to be skipped, and right after a request is taken.
let stepping = false, lastStep = 0;
setInterval(async () => {
    if (!line || !api || !line.watching || stepping || api.connected === false) return;
    if (Date.now() - lastStep < 4000 && !line.urgent) return;
    stepping = true; lastStep = Date.now();
    try { if (await line.step()) sendList(); recovered(); }
    catch (e) { failed(e); }
    finally { stepping = false; }
}, 1000);

// ---- Upcast's lines
let pending = '';
process.stdin.setEncoding('utf8');
process.stdin.on('data', chunk => {
    pending += chunk;
    let end;
    while ((end = pending.indexOf('\n')) >= 0) {
        const f = pending.slice(0, end).replace(/\r$/, '').split('\t');
        pending = pending.slice(end + 1);
        handle(f).catch(failed);
    }
});
// Upcast closes stdin when it exits: leave with it.
process.stdin.on('end', () => process.exit(0));
process.stdin.on('error', () => process.exit(0));
process.on('unhandledRejection', e => status('error', e?.message || String(e)));
process.on('uncaughtException', e => status('error', e?.message || String(e)));

async function handle([cmd, ...a]) {
    if (cmd === 'config') {
        config = { client: (a[0] || '').trim(), refresh: (a[1] || '').trim(), on: a[2] === '1', clean: a[3] !== '0',
                   mode: a[4] === 'spicetify' ? 'spicetify' : 'premium', key: (a[5] || '').trim() };
        await connect();
        sendList();
    } else if (cmd === 'login') login();
    else if (cmd === 'logout') {
        if (api instanceof SpotifyApi) drop();
        config.refresh = ''; out('token', '');
        if (config.mode === 'premium') status(config.client ? 'signedout' : 'noclient');
    } else if (cmd === 'spicetify-install') {
        const r = await install(config.key);
        out('installed', r.ok ? '1' : '0', r.message);
    } else if (cmd === 'request') await request(a[0] || '', a[1] || a[0] || '', a.slice(2).join(' '));
    else if (cmd === 'skip') { if (line && await line.skip(Number(a[0]))) sendList(); }
    else if (cmd === 'clear') { if (line && line.clear()) sendList(); }
}
