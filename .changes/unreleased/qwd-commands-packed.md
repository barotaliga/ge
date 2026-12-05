---
type: Added
title: A packed QuakeWorld client recording lists its player's commands
---

`secli demos pack` of a QuakeWorld client recording (`.qwd`) now writes the commands its player sent onto the replay file's commands track as well, so `secli replay inputs` lists them (keys, view angles, moves, impulses) without the game's reader. The recording still unpacks to the very same bytes.
