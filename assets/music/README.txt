Kathmandu: Broken Meter — Custom In-Game Radio Music Folder
============================================================

Drop your own music files directly into this folder (`assets/music/`) and the
in-game Kathmandu FM Radio will automatically discover and stream them!

Supported Audio Formats:
  - .mp3
  - .ogg
  - .wav
  - .flac

How Stations Work:
  1. Quick Setup (Single Station):
     Place your audio files directly inside `assets/music/`.
     They will play automatically on "KTM FM 98.4".

  2. Multiple Radio Stations (Optional):
     Create subfolders inside `assets/music/` — each subfolder becomes a
     tunable radio station! For example:
       assets/music/Hits FM 91.2/song1.mp3
       assets/music/Kantipur FM 96.1/track2.ogg
       assets/music/Nepali Rock/anthem.mp3

In-Game Radio Controls:
  [U]   Toggle Radio ON / OFF
  [J]   Next Radio Station
  [K]   Next Song / Track
  [N]   Mute / Unmute All Audio

Notes:
  - If no audio files are present in `assets/music/`, the game falls back to
    the built-in synthesized Nepali Lo-Fi loop.
  - Files are streamed from disk (low RAM usage). After adding songs, restart
    the game (and if running from cmake-build-debug, it automatically scans
    both ./assets/music/ and ../assets/music/ so you don't even have to rebuild!).
