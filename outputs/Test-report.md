# Upcast test report: 17 Dec 2026

## How to run

```
powershell -ExecutionPolicy Bypass -File work\tests\run-all.ps1          # offline tests, ~1 min
powershell -ExecutionPolicy Bypass -File work\tests\run-all.ps1 -Live    # plus the live suite, ~4 min
```

The live suite drives the running Upcast. It refuses to run while you're live (upload above 3 Mbps). It never sends song requests, and it never presses Test gift while voices are on. It puts back your frame rate, Layouts, scene/Auto and panel page. It does leave test viewers on stream, and they walk off by themselves later. Results, with screenshots, go to `work\tests\results\`.

| Suite | What it covers |
|---|---|
| zoomcheck (existing) | layout maths, panel click targets, scene detection, request parsing |
| helpercheck (new) | helper processes: stalls, crash loops, output floods, text round trips; gift queue; art cache; background character building; 200,000 fuzzed chat lines |
| requests-test, bridge-test (existing) | request rules, Spicetify bridge |
| requests-edge-test (new) | spam, crowds, Spotify failing mid-request, clean/long songs, links, paused, same-song replays |
| spotify-api-test (new) | fake Spotify: permissions, token rotation, Premium/scope errors, slow down, 10 s time limit, podcasts |
| protocol-fuzz-test (new) | garbage, binary data and a 1 MB line fed to the song request helper |
| live-suite (new) | the running app: 30/60 fps, each scene, 25 viewers, a 300-line chat flood, panel pages, helpers killed and recovered, memory/handles |

All pass.

## Bugs found and fixed

| # | Severity | Bug | Fix |
|---|---|---|---|
| 1 | **Critical** | A helper (voices, chat, Spotify) that stopped reading its input made Upcast hang **for good**. The send waited on a full pipe while holding the lock the restart code needs, so it deadlocked. A busy text-to-speech helper during a chat burst could cause it. | Sends go through a queue and a writer thread. A stalled helper can never block Upcast; past 1 MB waiting, new lines are dropped. |
| 2 | High | Any Spotify call that never returned stopped song requests until Upcast restarted. Requests run one at a time, and the "now playing" watcher stopped too. | Every Spotify call gives up after 10 s and shows "Spotify didn't answer". |
| 3 | Medium | Spotify's "slow down" (429) was ignored: Upcast kept calling every 4 s, which can extend the limit. | Waits as long as Spotify asks (30 s if it doesn't say) before calling again. |
| 4 | Medium | A request for the song playing right now was queued, but when it played again it wasn't recognised. It sat as "Next" for three songs, with no card. | Spotify jumping back to the start of the same song counts as the request playing. |
| 5 | Low | "Stand by Me by Ben E. King" searched for "Stand" by "Me by Ben E. King". | Splits at the last "by". |
| 6 | Medium | Gift thank-yous were read newest first, and a gift storm could queue them without limit. | Read in the order the gifts came, ahead of chat, at most 12 waiting. |
| 7 | Medium | The character art cache never shrank: 413 MB after 25 viewers, and up to several hundred MB on a long stream with many viewers. | Capped at 96 MB, least recently used out first. The same viewer still gets the same look. |
| 8 | Medium | Each viewer with an outfit not seen yet froze the stream for up to ~150 ms (4–5 frames) while their character was built. | Characters are built on their own thread. Asking for one now costs the stream 0.07 ms. |
| 9 | Earlier today | The song request helper never restarted after it stopped (pipe handles leaked to other helpers). | Each helper gets only its own pipe ends. The live suite now checks it: ~4 s to recover. |

## Performance (RTX 4090, 32 cores, 1080×1920 output)

| Situation | fps | CPU (of one core) | tick p95 | paint p95 | memory |
|---|---|---|---|---|---|
| Idle, 30 fps | 30 | 4.1% | 1.5 ms | 1.2 ms | 104 MB |
| Idle, 60 fps | 60 | 9.3% | 1.2 ms | 0.9 ms | 104 MB |
| Scenes (waiting screens) | 30 | 4.4–5.2% | ≤1.6 ms | ≤1.3 ms | 115 MB |
| 25 test viewers dropping in | 30 | 10.3% | 3.8 ms | 3.8 ms | 309 MB (was 414) |
| 300-line chat flood | 30 | 9.8% | 2.1 ms | 2.0 ms | 306 MB |

A frame has 33 ms at 30 fps and 16.7 ms at 60. The slowest tick seen anywhere was 9.2 ms. Handles and GDI objects stayed flat, so no leaks there. Helpers recover in about 4.2 s.

Not covered: real capture of LeetCode, VS Code, Chrome, Readest and games (those apps weren't open, so the scenes showed their waiting screens), real TikTok chat, and ElevenLabs.

## Smaller things noticed (not changed)

- **Switching panel pages** drops a frame now and then (largest gap 56 ms). The panel draws on the same thread as the stream.
- **Viewer memory:** each viewer keeps a 2.5 MB copy of their character in memory, as well as on the graphics card. Dropping it would save ~35 MB with a full crowd.
- **A burst of 25 viewers at once** drops a frame or two (60 ms gap). Real chat rarely brings 25 new people in one second.
- **Requests that wait behind your own queued songs:** a request handed to Spotify that hasn't played after 3 songs is dropped from the list.

## Feature ideas

- **`!queue` / `!song`**: viewers see what's next or what's playing, in a small card like the request card.
- **Request limits:** followers or gifters only, a cooldown after your song plays, a song/artist blocklist, and a pause button for requests.
- **TikTok profile pictures** on the request card (it shows the viewer's Upcast character now).
- **Status dot** on the panel's top bar when a helper is down or Spotify is disconnected.
- **Performance overlay:** an optional small fps/CPU readout for you, from the probe the tests already use.
- **Crash reports:** Upcast keeps no crash dump today. A minidump on crash would make rare problems fixable.
- **Clear test viewers** button.
