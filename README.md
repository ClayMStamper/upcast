# Upcast

A Windows app that turns what's on your screen into a 9:16 (1080x1920) picture for TikTok LIVE. It follows the Chrome tab, game or desktop you're on and lays it out so it reads well on a phone. Your streaming software (OBS or TikTok LIVE Studio) captures the window called "Upcast".

It can also show:

- your camera, at the top or bottom
- viewers from chat as little characters
- chat and gifts read aloud
- song requests and the song that's playing, with Spotify
- a focus timer

It has layouts for LeetCode, Algro, CSES with VS Code, Structy, Readest, games, any Chrome tab, and the whole desktop.

**[How to use it](outputs/Quick-start.txt)** · [Developer notes](work/README.md)

## Build it

### What you need

- 64-bit Windows 11 (the only version it's been tested on)
- [Visual Studio 2022](https://visualstudio.microsoft.com/) with the **Desktop development with C++** workload
- [Node.js](https://nodejs.org/), for chat, voices and song requests (built and tested with version 24)

The build scripts look for Visual Studio 2022 **Community** in its default folder. With another edition, change the `vcvars64.bat` path at the top of `work\build.cmd`, `work\zoomtest.cmd`, `work\tests\helpercheck.cmd` and `work\setup\build-stub.cmd`.

### Steps

Run these in PowerShell:

```powershell
git clone https://github.com/yeuci/upcast.git
cd upcast

# 1. The app: makes work\Upcast.exe
work\build.cmd

# 2. The helpers for chat, voices and song requests
cd work\live
npm ci
cd ..\..

# 3. Start it
work\Upcast.exe
```

`Upcast.exe` looks for the `avatars` and `live` folders next to itself, so it runs straight from `work`. Without step 2 the layouts, camera, games and timer still work, but chat, voices and song requests don't.

Then capture the "Upcast" window in OBS or LIVE Studio. The [guide](outputs/Quick-start.txt) covers the rest.

### Optional sign-ins

You add these yourself in the app. None are in this repo.

- **TikTok:** type your username on the Stream page to read your LIVE chat.
- **Voices:** the free voices run on your PC, with a voice model of about 310 MB. ElevenLabs voices need your own API key.
- **Song requests:** need Spotify, with either your own Spotify app's Client ID or Spicetify. The guide has the steps.

Settings are kept in `%LOCALAPPDATA%\Upcast`. The ElevenLabs key and Spotify sign-in are encrypted there for your Windows account.

## Make the installer

After steps 1 and 2:

```powershell
powershell -ExecutionPolicy Bypass -File work\setup\build-setup.ps1
```

This makes `outputs\Upcast-Setup.exe` (about 128 MB), with Node.js and everything else inside. If Upcast is already installed on your PC, the script takes the characters, guide and Node packages from the installed copy. Otherwise it uses the ones in this folder.

## Test

```powershell
powershell -ExecutionPolicy Bypass -File work\tests\run-all.ps1
```

It takes about a minute and ends with `ALL PASSED`. The local voice test needs the voice model to be downloaded already. Add `-Live` to also test the running app; don't do that while you're streaming.

## Where things are

| Path | What it is |
|---|---|
| `work/Portrait.cpp` | The program's start, windows and messages |
| `work/detect.h`, `sources.h` | Recognizing pages and finding their panels |
| `work/compose.h`, `frame.h` | Laying out and drawing the picture |
| `work/panel*.h` | The control panel |
| `work/camera.h`, `crowd.h`, `props.h`, `voice.h`, `music.h`, `requests.h`, `pomodoro.h`, `game.h`, `desktop.h` | One feature each |
| `work/zoomcheck.cpp`, `work/tests/` | Tests |
| `work/live/` | Node.js helpers: TikTok chat, voices, Spotify |
| `work/setup/` | The installer |
| `work/avatars/` | Chat characters |

It's C++17 with Win32, Direct3D 11, Direct2D and Windows Graphics Capture.

## Credits

The characters use art from the [Universal LPC Spritesheet Character Generator](https://github.com/LiberatedPixelCup/Universal-LPC-Spritesheet-Character-Generator). The artists and licenses are listed in [work/avatars/CREDITS.txt](work/avatars/CREDITS.txt).
