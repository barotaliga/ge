---
title: A voice is tried without a microphone through SDL's disk driver, and its file is 32-bit float
date: 2027-01-01
scope: .agents/skills/window-recipes
concepts: [voice, microphone, disk-audio, sesv, menu-select]
---

- `SDL_AUDIO_DRIVER=disk`, `SDL_AUDIO_DISK_INPUT_FILE` (raw float mono, 48 kHz: a 16-bit file reads as
  silence) and `SDL_AUDIO_DISK_OUTPUT_FILE` (what is heard, float stereo). Two windows with a HOME each on
  one `sesv +set sv_voip 1`; compare a band the map's own sounds lack (500 to 1600 Hz) before and during.
- Wait about 14 s before `connect`: earlier, the title's menu opens over the game.
- `menu_select <answer>` on a question answers it; a `menu_press enter` after it answers the next one.
