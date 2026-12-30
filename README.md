# AmiWave Mobile

AmiWave, the internet radio and MP3 player from the Amiga, for **Android**
and **iPhone/iPad**. It started as the phone builds of
[AmiWave](https://github.com/DarrenHD23/AmiWave) and lives here on its own
so its touch interface can grow apart from the desktop and Amiga versions.

## Downloads

The [latest-build](../../releases/tag/latest-build) release is rebuilt on
every change:

| File | For |
|------|-----|
| `AmiWave-android.apk` | Android 5 or later. Allow installs from your browser or file manager when it asks. Each build installs over the last. |
| `AmiWave-ios.ipa` | iPhone and iPad, iOS 14 or later. Unsigned: install it with AltStore or Sideloadly (a free Apple ID has to re-sign it every 7 days). |

## Using it

- **Menu**: hold a finger still on the screen for half a second (Android's
  back button opens it too).
- **Playlist, radio stations, favourites**: a panel under the player when
  the phone is upright, beside it when sideways. The note button shows and
  hides it.
- **Adding music**: on Android, *Add the music on this device* adds every MP3
  in Android's music library (allow "Music and audio" when asked). On
  iPhone/iPad, copy MP3s into AmiWave's folder in the Files app first.
- The LED visualisers and the 18 others, four colour themes, the equaliser,
  favourites, the radio-browser.info directory, Shoutcast/Icecast song
  titles, and Winamp 2.x skins (six built in).

## The code

| Folder | What |
|--------|------|
| `app/` | The app: window, touch, menus, lists (`dmain.c`), player (`dplayer.c`), files and streams (`dsource.c`, libcurl), radio directory (`dradio.c`), Android's music library (`dandroid.c`) |
| `shared/` | Drawing, visualisers, skins and MP3 info, copied from AmiWave's `src/` (the same code as on the Amiga, desktop and phones at the split) |
| `libmad/` | The MP3 decoder |
| `android/` | The Android project: what is laid over SDL2's `android-project` |
| `ios/` | `build-ios.sh` and `Info.plist` for the .ipa |
| `tools/` | `build-curl.sh` (static mbedTLS + libcurl for a phone), `mkicon.py` (the icon) |
| `skins/` | The built-in Winamp skins |

Built by GitHub Actions (`.github/workflows/build.yml`) with SDL 2.32,
mbedTLS 3.6 and curl 8.11. `make` builds a Linux preview of the phone
layout in a window (needs SDL2 and libcurl): `./amiwave-preview song.mp3`.

## Licence

GPL-2.0-or-later (see `LICENSE`), because it includes libmad. SDL2 (zlib),
libcurl (curl licence) and mbedTLS (Apache 2.0) are linked in; the UI font
is DejaVu Sans (Bitstream Vera licence).
