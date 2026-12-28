// Finding your own room in TikTok LIVE Studio's logs: node tests/live-studio-test.mjs
import assert from 'node:assert/strict';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { recentRoomIds, ownRoom } from '../live-studio.mjs';

const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'upcast-studio-'));
const log = (name, text, secondsAgo) => {
    const file = path.join(dir, name), when = new Date(Date.now() - secondsAgo * 1000);
    fs.writeFileSync(file, text);
    fs.utimesSync(file, when, when);
};
const OLD = '7000000000000000001', MINE = '7000000000000000002', OTHER = '7000000000000000003';

assert.deepEqual(recentRoomIds(path.join(dir, 'missing')), []);
log('LS-renderer.2026-01-01.log', `x room_id=${OLD} y`, 3000);
log('LS-main.2026-01-02.log', `{"roomId":"${OLD}"}\n{\\"room_id\\":\\"${MINE}\\"} room_id: 0`, 20);
log('LS-renderer.2026-01-02.log', 'just rolled over', 1);
log('other.log', `room_id=${OTHER}`, 0);   // not one of LIVE Studio's two logs
assert.deepEqual(recentRoomIds(dir), [MINE, OLD]);
fs.rmSync(dir, { recursive: true });

const rooms = { [OLD]: { owner: 'Me', ended: true }, [MINE]: { owner: 'me', ended: false }, [OTHER]: { owner: 'them', ended: false } };
let asked = [];
const lookUp = async id => { asked.push(id); if (!rooms[id]) throw new Error('no answer'); return rooms[id]; };
const known = new Map();
assert.deepEqual(await ownRoom('ME', [OTHER, OLD, MINE], lookUp, known), { id: MINE, live: true });
asked = [];
assert.deepEqual(await ownRoom('me', [OTHER, OLD, MINE], lookUp, known), { id: MINE, live: true });
assert.deepEqual(asked, [MINE]);   // someone else's and a finished room aren't asked about again
assert.deepEqual(await ownRoom('me', [OLD], lookUp, known), { id: OLD, live: false });
assert.equal(await ownRoom('me', [OTHER], lookUp, known), null);
assert.equal(await ownRoom('them', [MINE], lookUp, new Map()), null);   // another streamer's name never gets your room
assert.equal(await ownRoom('me', ['7000000000000000009'], lookUp, known), null);
console.log('PASS: LIVE Studio rooms: newest first, yours only, finished ones remembered');
