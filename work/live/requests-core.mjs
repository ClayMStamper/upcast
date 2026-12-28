// Song request line: the rules for "!request" (Upcast reads the chat and passes on the
// text after the command), with no network and no Spotify details.
// The Spotify side comes in as an object with search, track, queue, current and next,
// so these rules can be tested on their own (see requests-test.mjs).
//
// The first request in line goes into the Spotify queue right away, so it plays next however
// the current song ends (played out or skipped). Only one is in Spotify's queue at a time:
// the next goes in once that one starts. Spotify can't take a song back out of its queue, so
// one the streamer removes after it went in is skipped the moment it starts.

export const LIMITS = {
    waiting: 10,               // requests in line at once
    maxMs: 10 * 60 * 1000,     // longest song accepted
    lostAfterChanges: 3,       // a request sent to Spotify that hasn't played after this many songs is dropped
};

// What viewers see when a request can't be taken (shown on stream, so written for them).
export const REASONS = {
    empty: 'Type a song after !request',
    one: 'One request at a time',
    full: 'The request line is full',
    none: "Couldn't find that song",
    clean: 'Clean songs only',
    long: 'That song is too long',
    dup: 'That song is already in line',
};

// A Spotify track link or URI in the request.
export function trackIdOf(query) {
    const m = /(?:open\.spotify\.com\/(?:intl-[a-z-]+\/)?track\/|spotify:track:)([A-Za-z0-9]{22})/.exec(query);
    return m ? m[1] : null;
}

// "song by artist" (or "song - artist") searches title and artist separately first,
// then the words as typed. It splits at the last "by", so "Stand by Me by Ben E. King" works.
export function queriesFor(query) {
    const out = [];
    const by = /^(.+)\s+(?:by|-|–|—)\s+(.+?)$/i.exec(query);
    if (by) out.push(`track:${by[1].trim()} artist:${by[2].trim()}`);
    out.push(query);
    return out;
}

let nextId = 1;

export class RequestLine {
    constructor(api, { clean = true } = {}) {
        this.api = api;
        this.clean = clean;
        this.items = [];          // {id, uri, title, artist, ms, user, nick, state: 'wait'|'next', skip, changes}
        this.playing = null;      // the request playing now (same shape), or null
        this.lastTrack = '';      // the Spotify track seen on the last step
        this.lastProgress = 0;    // and how far into it
        this.sentFor = '';        // the track during which the last request was handed over
        this.busy = Promise.resolve();
    }

    // The panel's view: the request playing now, then the line in order.
    view() {
        const now = this.playing ? [{ ...this.playing, state: 'now' }] : [];
        return now.concat(this.items);
    }

    // Requests are checked one at a time, so two quick ones from a viewer can't both pass.
    request(user, nick, query) {
        const run = this.busy.then(() => this.#request(user, nick, query));
        this.busy = run.catch(() => {});
        return run;
    }

    async #request(user, nick, query) {
        if (!query) return { ok: false, reason: 'empty' };
        if (this.items.some(x => x.user === user && !x.skip)) return { ok: false, reason: 'one' };
        if (this.items.length >= LIMITS.waiting) return { ok: false, reason: 'full' };

        let found = [];
        const id = trackIdOf(query);
        if (id) { const t = await this.api.track(id); if (t) found = [t]; }
        else for (const q of queriesFor(query)) {
            found = await this.api.search(q, 10);
            if (found.length) break;
        }
        if (!found.length) return { ok: false, reason: 'none' };
        const short = found.filter(t => t.ms > 0 && t.ms <= LIMITS.maxMs);
        if (!short.length) return { ok: false, reason: 'long' };
        const allowed = this.clean ? short.filter(t => !t.explicit) : short;
        if (!allowed.length) return { ok: false, reason: 'clean' };
        const track = allowed[0];

        if (this.playing?.uri === track.uri || this.items.some(x => x.uri === track.uri && !x.skip))
            return { ok: false, reason: 'dup', track };

        const item = { id: nextId++, uri: track.uri, title: track.title, artist: track.artist, ms: track.ms,
                       user, nick, state: 'wait', skip: false, changes: 0 };
        this.items.push(item);
        return { ok: true, item, position: this.items.length };
    }

    // Skip by id: a waiting request leaves the line; one already handed to Spotify (or
    // playing now) is skipped in Spotify when it plays. Returns true when something changed.
    async skip(id) {
        if (this.playing?.id === id) { await this.api.next(); this.playing = null; return true; }
        const i = this.items.findIndex(x => x.id === id);
        if (i < 0) return false;
        if (this.items[i].state === 'next') this.items[i].skip = true;
        else this.items.splice(i, 1);
        return true;
    }

    clear() {
        const before = this.items.length;
        this.items = this.items.filter(x => x.state === 'next');
        for (const x of this.items) x.skip = true;
        return before > 0;
    }

    // One look at what Spotify is playing (every few seconds while anything is in line).
    // Returns true when the line changed.
    async step() {
        const cur = await this.api.current();   // {uri, progress, duration, playing} or null
        if (!cur) return false;
        let changed = false;

        // A request for the song playing at the time plays it again: same song, back at the start.
        const replay = cur.uri === this.lastTrack && cur.progress + 5000 < this.lastProgress &&
            this.items.some(x => x.state === 'next' && x.uri === cur.uri);
        this.lastProgress = cur.progress;
        if (cur.uri !== this.lastTrack || replay) {
            this.lastTrack = cur.uri;
            const i = this.items.findIndex(x => x.state === 'next' && x.uri === cur.uri);
            if (i >= 0) {
                const [item] = this.items.splice(i, 1);
                if (item.skip) { await this.api.next(); this.playing = null; }
                else this.playing = item;
                changed = true;
            } else {
                if (this.playing) { this.playing = null; changed = true; }
                // Sent to Spotify but never played (its queue was cleared, say): let it go.
                const kept = this.items.filter(x => x.state !== 'next' || ++x.changes < LIMITS.lostAfterChanges);
                if (kept.length !== this.items.length) { this.items = kept; changed = true; }
            }
        }

        // The first waiting request goes into Spotify's queue now (one at a time: the next goes
        // in once this one plays, and never two during the same song).
        const handed = this.items.some(x => x.state === 'next');
        const head = this.items.find(x => x.state === 'wait');
        if (head && !handed && this.sentFor !== cur.uri) {
            await this.api.queue(head.uri);
            head.state = 'next'; head.changes = 0;
            this.sentFor = cur.uri;
            changed = true;
        }
        return changed;
    }

    // Poll only while there's something to watch.
    get watching() { return this.items.length > 0 || this.playing !== null; }

    // A removed request is already in Spotify's queue: look every second so it's skipped
    // as soon as it starts, not a few seconds in.
    get urgent() { return this.items.some(x => x.state === 'next' && x.skip); }
}
