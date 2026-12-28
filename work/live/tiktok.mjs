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
import { TikTokLiveConnection, WebcastEvent, ControlEvent } from 'tiktok-live-connector';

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

for (;;) {
    out('status', 'connecting', '@' + user);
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
        await conn.connect();
        out('status', 'live', '@' + user);
        out('status', 'offline', await ended);
        wait = 5000;
    } catch (e) {
        const name = e?.constructor?.name || e?.name || '';
        if (/Offline/i.test(name) || /offline|not.*live/i.test(e?.message || '')) out('status', 'offline', 'not live');
        else out('status', 'error', e?.message || name || 'connect failed');
    }
    try { conn.disconnect(); } catch {}
    await sleep(wait);
}
