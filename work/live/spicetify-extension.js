// Upcast song requests: a Spicetify extension (https://spicetify.app).
// Upcast installs this into Spicetify's Extensions folder with its own pairing key. It
// connects to Upcast on this PC only (127.0.0.1) and, when asked, searches for a song,
// adds it to the queue, says what's playing, or skips, using the Spotify app's own session.
// It does nothing else: no data leaves this PC except Spotify's own searches.
(function upcastRequests() {
    const S = window.Spicetify;
    if (!S?.Player || !S?.Platform || !S?.CosmosAsync || !S?.addToQueue) {
        setTimeout(upcastRequests, 500);
        return;
    }
    const KEY = '__UPCAST_KEY__';
    const PORT = 43822;

    // A track in the shape Upcast uses: {uri, title, artist, ms, explicit}.
    const fromWebApi = t => t && t.uri ? {
        uri: t.uri, title: t.name || '', artist: (t.artists || []).map(a => a.name).join(', '),
        ms: Number(t.duration_ms) || 0, explicit: !!t.explicit,
    } : null;
    const fromGraph = d => d && d.uri ? {
        uri: d.uri, title: d.name || '',
        artist: (d.artists?.items || d.firstArtist?.items || []).map(a => a.profile?.name).filter(Boolean).join(', '),
        ms: Number(d.duration?.totalMilliseconds) || 0,
        explicit: String(d.contentRating?.label || '').toUpperCase() === 'EXPLICIT',
    } : null;

    async function search(q, limit) {
        // The app's own search first (works on any account), then the Web API.
        const def = S.GraphQL?.Definitions?.searchTracks;
        if (def) {
            try {
                const r = await S.GraphQL.Request(def, { searchTerm: q, offset: 0, limit, numberOfTopResults: 5, includeAudiobooks: false, includePreReleases: false });
                const items = r?.data?.searchV2?.tracksV2?.items || [];
                const out = items.map(i => fromGraph(i?.item?.data)).filter(Boolean);
                if (out.length || !r?.errors) return out;
            } catch {}
        }
        const r = await S.CosmosAsync.get('https://api.spotify.com/v1/search?' + new URLSearchParams({ q, type: 'track', limit: String(limit) }));
        return (r?.tracks?.items || []).map(fromWebApi).filter(Boolean);
    }
    async function track(id) {
        const def = S.GraphQL?.Definitions?.getTrack;
        if (def) {
            try {
                const r = await S.GraphQL.Request(def, { uri: 'spotify:track:' + id });
                const t = fromGraph(r?.data?.trackUnion);
                if (t) return t;
            } catch {}
        }
        try { return fromWebApi(await S.CosmosAsync.get('https://api.spotify.com/v1/tracks/' + id)); } catch { return null; }
    }
    function current() {
        const item = S.Player.data?.item || S.Player.data?.track;
        if (!item?.uri || !item.uri.startsWith('spotify:track:')) return null;
        return { uri: item.uri, progress: Number(S.Player.getProgress()) || 0, duration: Number(S.Player.getDuration()) || 0, playing: !!S.Player.isPlaying() };
    }
    async function me() {
        try { const u = await S.Platform.UserAPI.getUser(); return { name: u?.displayName || u?.username || 'Spotify' }; }
        catch { return { name: 'Spotify' }; }
    }
    const ops = {
        me,
        search: (q, limit) => search(String(q), Math.min(Number(limit) || 10, 10)),
        track: id => track(String(id)),
        current: async () => current(),
        queue: async uri => {
            if (!/^spotify:track:[A-Za-z0-9]{22}$/.test(uri)) throw new Error('not a track');
            await S.addToQueue([{ uri }]);
            return null;
        },
        next: async () => { S.Player.next(); return null; },
    };

    let wait = 2000;
    function connect() {
        let ws;
        try { ws = new WebSocket(`ws://127.0.0.1:${PORT}/?key=${KEY}`); } catch { setTimeout(connect, wait); return; }
        ws.onopen = () => { wait = 2000; };
        ws.onmessage = async e => {
            let m; try { m = JSON.parse(e.data); } catch { return; }
            if (!ops[m.op]) return;
            try { ws.send(JSON.stringify({ id: m.id, result: await ops[m.op](...(m.args || [])) })); }
            catch (err) { ws.send(JSON.stringify({ id: m.id, error: String(err?.message || err || 'failed') })); }
        };
        // Upcast not running: try again now and then, quietly.
        ws.onclose = () => { setTimeout(connect, wait); wait = Math.min(wait * 2, 30000); };
        ws.onerror = () => {};
    }
    connect();
})();
