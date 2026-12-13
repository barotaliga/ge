---
type: Changed
title: A map's load need not wait for the decals' atlas
---

`mark_beam_settings(marks, true)` (`BeamSettings::atlas_later` and `atlas_ready`) makes the beams
pass's atlas empty at create and fills it once the bake thread has made it, or at once on the first
frame with burns; `fill_beam_atlas` fills it by hand and `mark_atlas_baked` says whether it is made.
