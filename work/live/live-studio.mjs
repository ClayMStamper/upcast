// The rooms TikTok LIVE Studio on this PC has broadcast in lately, read from its logs.
// TikTok's lookup by username misses some accounts (renamed ones, for instance); a room ID
// connects anyway. Only the room numbers are taken from the logs.
import fs from 'node:fs';
import path from 'node:path';

export const studioLogs = () => path.join(process.env.APPDATA || '', 'TikTok LIVE Studio', 'logs');
const roomPattern = /room_?id[\\"'\s:=]{1,8}(\d{17,20})/gi;

// Room IDs, the most recently written first. Empty when LIVE Studio has no logs here.
export function recentRoomIds(dir = studioLogs(), max = 3) {
    let files;
    try {
        files = fs.readdirSync(dir).filter(n => /^LS-(renderer|main)\..*\.log$/.test(n))
            .map(n => ({ file: path.join(dir, n), time: fs.statSync(path.join(dir, n)).mtimeMs }));
    } catch { return []; }
    files.sort((a, b) => b.time - a.time);
    const ids = [];
    for (const { file } of files.slice(0, 6)) {   // a log that just rolled over may not name the room yet
        let text;
        try { text = fs.readFileSync(file, 'utf8'); } catch { continue; }
        for (const m of [...text.matchAll(roomPattern)].reverse()) {
            if (!ids.includes(m[1])) ids.push(m[1]);
            if (ids.length >= max) return ids;
        }
    }
    return ids;
}

// The newest of those rooms that belongs to `user`: { id, live }, or null when none does.
// `lookUp(id)` resolves to { owner, ended } from TikTok. What can't change (someone else's
// room, a finished one) is remembered in `known`, so it's only asked once.
export async function ownRoom(user, ids, lookUp, known = new Map()) {
    const me = user.toLowerCase();
    let finished = null;
    for (const id of ids) {
        let room = known.get(id);
        if (!room) {
            try { room = await lookUp(id); } catch { continue; }
            if (!room?.owner) continue;
            if (room.ended || room.owner.toLowerCase() !== me) known.set(id, room);
        }
        if (room.owner.toLowerCase() !== me) continue;
        if (!room.ended) return { id, live: true };
        finished ??= { id, live: false };
    }
    return finished;
}
