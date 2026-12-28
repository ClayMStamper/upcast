// Puts the Upcast extension into Spicetify (https://spicetify.app) and applies it.
// Uses the streamer's own spicetify command: it writes upcast-requests.js into Spicetify's
// Extensions folder (with this PC's pairing key), adds it to Spicetify's extension list if
// it isn't there yet, and runs "spicetify apply", which restarts the Spotify app.
import { execFile } from 'node:child_process';
import { existsSync, readFileSync, writeFileSync, mkdirSync } from 'node:fs';
import { join, dirname } from 'node:path';
import { fileURLToPath } from 'node:url';

export const FILE = 'upcast-requests.js';
const here = dirname(fileURLToPath(import.meta.url));

function run(exe, args, timeout = 120000) {
    return new Promise(resolve => execFile(exe, args, { timeout, windowsHide: true }, (err, stdout, stderr) =>
        resolve({ ok: !err, out: String(stdout || '') + String(stderr || '') })));
}

export function findSpicetify() {
    const own = join(process.env.LOCALAPPDATA || '', 'spicetify', 'spicetify.exe');
    if (existsSync(own)) return own;
    for (const dir of String(process.env.PATH || '').split(';')) {
        const exe = join(dir.trim(), 'spicetify.exe');
        if (dir.trim() && existsSync(exe)) return exe;
    }
    return '';
}

// {ok, message}: message is for the streamer (shown in the panel).
export async function install(key) {
    if (!/^[0-9a-f]{32}$/.test(key)) return { ok: false, message: 'No pairing key yet' };
    const exe = findSpicetify();
    if (!exe) return { ok: false, message: 'Spicetify not found: install it first' };

    // Spicetify's own folder ("spicetify path userdata"), else the usual place.
    let base = (await run(exe, ['path', 'userdata'], 20000)).out.trim().split(/\r?\n/).pop() || '';
    if (!base || !existsSync(base)) base = join(process.env.APPDATA || '', 'spicetify');
    const folder = join(base, 'Extensions');
    mkdirSync(folder, { recursive: true });
    const code = readFileSync(join(here, 'spicetify-extension.js'), 'utf8').replace('__UPCAST_KEY__', key);
    writeFileSync(join(folder, FILE), code);

    const listed = await run(exe, ['config', 'extensions'], 20000);
    if (!listed.out.includes(FILE)) {
        const added = await run(exe, ['config', 'extensions', FILE], 20000);
        if (!added.ok) return { ok: false, message: 'Spicetify config failed: ' + lastLine(added.out) };
    }
    const applied = await run(exe, ['apply']);
    if (!applied.ok) return { ok: false, message: 'spicetify apply failed: ' + lastLine(applied.out) };
    return { ok: true, message: 'Installed in Spicetify. Spotify restarts with it.' };
}
const lastLine = t => (t.trim().split(/\r?\n/).filter(Boolean).pop() || 'unknown error').replace(/\x1b\[[0-9;]*m/g, '').slice(0, 120);
