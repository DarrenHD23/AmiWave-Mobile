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

The tab bar at the bottom has five screens:

- **Player**: the visualiser or the cover (swipe or tap it), the song, a
  seek bar, big shuffle / previous / play / next / repeat buttons (and back
  and forward 15 s for what can seek), the volume and a star for the
  favourites. Sideways, the picture sits on the left and the controls on
  the right. While an episode of a show plays (upright), the cover and the
  controls move up and the show's episodes fill the bottom half: scroll
  them and tap one to play it. A podcast episode playing from the playlist
  shows the playlist there the same way.
- **Music**: Device (all the music on this phone), Podcasts, Radio and
  Favourites, each with a search box. Tap a row to play it, the star at its
  left for the favourites, ⋯ for more. Tick boxes at the left (Device, Radio, Favourites, a show's
  episodes): tick some, then *Add* puts them in the playlist loaded now
  (its name shows under the buttons; tap it for the Playlist), a saved
  playlist, or a new one.
- **Radio**: Music's Radio tab: search the radio-browser.info directory of
  40,000 stations.
- **Playlist**: what's playing, in order, with its own search. *Currently loaded:* under Save / Load / New names the playlist in memory. *Save* keeps
  it under a name, *Load* brings back a saved one (or deletes one), *New*
  starts an empty one; drag a row by its grip (≡) to move it. *Add* puts in music (tick the songs you want, or all
  of it) or a stream address.
- **Settings**: *Appearance* Dark or Light (daytime). colours, the equaliser and its presets, switches, the
  **Visualisers** (every style as a live preview; tap one to use it), the
  Winamp skin, a stream address, About.
- **Podcasts**: search Apple's podcast directory; tap a show for its
  episodes, tap one to play it. Next and previous then go along the show's
  episodes. Star a show to keep it under Your podcasts, star an episode for
  the favourites. The arrow on an episode (or ⋯) downloads it (into AmiWave's own folder; a filled
  pink disc once it's there):
  then it plays from the phone, offline. Episodes in AAC (.m4a, common for
  podcasts) play through the phone's own decoder: on Android straight from
  the link, on iPhone/iPad after a quick download. A show's episodes have
  their own search box. With no search, Podcasts shows your podcasts, then
  suggestions from your last podcast searches, then Apple's top podcasts
  (tap *Top podcasts: All* for a genre), as tiles with their covers or as a
  list (the two buttons at the right). Episodes have their own search box, and *Newest* / *Oldest* sets their order (dates show
  in the lists and on the Player). AmiWave keeps track of how far you listened to each
  episode (a green bar under it, *Finished* with a tick at the end) and
  goes on where you left off.
- **Cover art**: the Player shows the cover of what's playing: the MP3's
  own picture, a podcast's show picture, or for a radio station (and MP3s
  without one) the cover Apple's directory has for the artist and song
  (Settings: Look up cover art online). The background takes its colour.
  Tap the cover, or Visualiser at the top, for the visualiser.
- **Visuals**: every style as a live preview; tap one to use it. Among them
  three for workouts: *beat pulse* (the song's tempo, worked out from its
  bass, as steps a minute, rings on each beat, time on the beat), *intervals*
  (8 rounds of 40 s work and 20 s rest over a fiery spectrum, with a max
  effort line and prompts) and *energy climb* (a meter from the music's
  loudness and tempo, levels, song streaks above 120 BPM, and a chart of
  the workout against your best).
- The block styles (LED spectrum, LED blocks, Classic, Dot matrix) keep
  their blocks square on a phone's taller picture: more rows.
- **Settings**: colours, the equaliser and its presets, brushed metal
  buttons (tinted with the colours; off for flat ones), shuffle, repeat,
  moving titles, keep the screen on, Winamp skin, stream address, About.

With a Winamp skin chosen, the Player shows the skin, scaled to the screen,
with big touch buttons under it. Android's back button closes a sheet, goes
back to the Player, then leaves AmiWave playing in the background.

**Adding music**: on Android, *Add the music on this device* adds every MP3
in Android's music library (allow "Music and audio" when asked). On
iPhone/iPad, copy MP3s into AmiWave's folder in the Files app first.

## The code

| Folder | What |
|--------|------|
| `app/` | The app: touch screens, tab bar, sheets, lists (`amain.c`), player (`dplayer.c`), files and streams (`dsource.c`, libcurl), radio directory (`dradio.c`), Android's music library (`dandroid.c`) |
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
