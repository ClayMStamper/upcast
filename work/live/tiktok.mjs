// TikTok LIVE events for Upcast.
// Started by the viewer as: node tiktok.mjs <username>
// Prints one tab-separated line per event on stdout:
//   status  <live|offline|connecting|error>  <detail>
//   join    <uniqueId>  <nickname>
//   chat    <uniqueId>  <nickname>  <comment>
//   gift    <uniqueId>  <nickname>  <total diamonds>  <count>  <gift name>
//   like    <uniqueId>  <nickname>  <likes in this batch>
//   follow  <uniqueId>  <nickname>
// Uses the unofficial tiktok-live-connector (reads the public live chat; no login).
// The room comes from TikTok LIVE Studio's logs when it's this user's, else from their name.
import { TikTokLiveConnection, WebcastEvent, ControlEvent } from 'tiktok-live-connector';
import { recentRoomIds, ownRoom } from './live-studio.mjs';

const user = String(process.argv[2] || '').replace(/^@/, '').trim();
const clean = s => String(s ?? '').replace(/[\t\r\n\u2028\u2029]+/g, ' ').trim().slice(0, 300);
const out = (...fields) => { try { process.stdout.write(fields.map(clean).join('\t') + '\n'); } catch {} };
const sleep = ms => new Promise(r => setTimeout(r, ms));

// The viewer closes our stdin when it exits: leave with it.
process.stdin.on('end', () => process.exit(0));
process.stdin.on('error', () => process.exit(0));
process.stdin.resume();
process.on('unhandledRejection', e => out('status', 'error', e?.message || e));
process.on('uncaughtException', e => out('status', 'error', e?.message || e));

if (!user) { out('status', 'error', 'no username'); process.exit(1); }

// displayId is the @handle; id is the numeric account id (stable fallback).
const who = u => { const id = u?.uniqueId || u?.displayId || String(u?.id ?? u?.userId ?? ''); return [id, u?.nickname || id]; };

// Who owns a room and whether it has finished, asked by room ID.
async function lookUp(id) {
    const info = await new TikTokLiveConnection(user).fetchRoomInfo(id);
    const data = info?.data ?? info;
    return { owner: String(data?.owner?.display_id || ''), ended: data?.status === 4 };
}
const known = new Map();

// Waits `ms`, or less when LIVE Studio starts naming a room it didn't before.
async function pause(ms, ids) {
    for (const end = Date.now() + ms; Date.now() < end;) {
        await sleep(Math.min(5000, end - Date.now()));
        if (recentRoomIds().some(id => !ids.includes(id))) return;
    }
}

for (;;) {
    out('status', 'connecting', '@' + user);
    const ids = recentRoomIds();
    const room = await ownRoom(user, ids, lookUp, known);
    const conn = new TikTokLiveConnection(user, { processInitialData: false });
    let finish;
    const ended = new Promise(r => (finish = r));
    conn.on(WebcastEvent.CHAT, d => { const [id, name] = who(d.user); if (id) out('chat', id, name, d.content ?? d.comment); });
    conn.on(WebcastEvent.GIFT, d => {
        const g = d.giftDetails || {};
        // Streakable gifts (type 1) report every tap; only the end of the streak counts.
        if (g.giftType === 1 && !d.repeatEnd) return;
        const [id, name] = who(d.user); if (!id) return;
        const count = Math.max(1, Number(d.repeatCount) || 1);
        out('gift', id, name, String((Number(g.diamondCount) || 1) * count), String(count), g.giftName || 'gift');
    });
    conn.on(WebcastEvent.LIKE, d => { const [id, name] = who(d.user); if (id) out('like', id, name, String(Math.max(1, Number(d.likeCount) || 1))); });
    conn.on(WebcastEvent.FOLLOW, d => { const [id, name] = who(d.user); if (id) out('follow', id, name); });
    conn.on(WebcastEvent.MEMBER, d => { const [id, name] = who(d.user); if (id) out('join', id, name); });
    conn.on(WebcastEvent.STREAM_END, () => finish('ended'));
    conn.on(ControlEvent.DISCONNECTED, () => finish('disconnected'));
    conn.on(ControlEvent.ERROR, () => {});
    let wait = 30000;
    try {
        await conn.connect(room?.live ? room.id : undefined);   // no ID: look the name up (a LIVE from a phone)
        out('status', 'live', '@' + user);
        out('status', 'offline', await ended);
        wait = 5000;
    } catch (e) {
        const name = e?.constructor?.name || e?.name || '';
        const message = e?.message || '';
        // A failed lookup carries every source's error text, so don't guess "not live" from its wording.
        // The panel shows the first 40 characters of an error.
        if (room && !room.live) out('status', 'offline', 'not live');   // the account exists: a room here is theirs
        else if (/user_not_found/.test(message)) out('status', 'error', "TikTok can't find that name (check @)");
        else if (/Offline/i.test(name)) out('status', 'offline', 'not live');
        else if (/CompositeError/.test(name)) out('status', 'error', 'TikTok lookup failed, retrying');
        else out('status', 'error', message || name || 'connect failed');
    }
    try { conn.disconnect(); } catch {}
    await pause(wait, ids);
}
