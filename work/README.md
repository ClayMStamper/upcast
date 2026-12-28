# Upcast: notes for later

Working notes for the source code. For how to use the app, see Quick-start.txt.

## Spotify now-playing card: known gaps

The card reads the song from Windows' media list, the same one behind the volume pop-up (music.h). Spotify is found in two ways:

1. Its media session name contains "spotify". This is the usual case.
2. Some launches register under a generic `Chromium.<hash>` name instead. Then the session whose song title matches Spotify's window title ("Artist - Song") is taken as Spotify. Hidden windows count too, so this works with Spotify closed to the tray. The name is remembered so the card keeps working while paused. If Spotify's window shows a different song from the remembered player for 3 checks in a row (about 3 seconds), the player is dropped and matched again, so a wrong match fixes itself at the next song.

Cases that are still not covered:

- Upcast starts while Spotify is paused **and** Spotify is using the generic name. The window only says "Spotify Premium", so there's nothing to match. The card appears once playback starts.
- Spotify isn't in Windows' media list at all. Turning off Spotify's "Show desktop overlay when using media keys" may cause this.
- The exact same song title plays in another app at the same moment, such as YouTube Music. Upcast could pick that player, but only until the next song, when the self-correction drops it.
- A Spotify update changes its window title format. Only the fallback would break; the name check keeps working.

**Possible fix, declined for now (Dec 18 2026):** when the Windows check finds nothing, read the song from the Spotify Web API's currently-playing endpoint. It would use the song-request sign-in, which already has the user-read-currently-playing permission. The card would then work whatever Windows lists. The cost is network polling every few seconds, so use it only as a backup to the local check.
