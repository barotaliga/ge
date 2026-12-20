---
title: A game on the kit loads its figures through the kit's readers over one file finder
date: 2026-12-20
scope: games/shooters_edge/rtcw/defs/
concepts: [tech-kit-pattern, lodfind, skin-file, bone-model, lod-model, figure, game-module]
---

Return to Castle Wolfenstein's characters split cleanly at the kit line: the game's module decides
which files make a character (its skins' order, fallbacks, which accessory hangs on which tag, the
scale, the blink surface) and the kit reads every file (`morph::read_skin_file` with models,
`gen3::open_lod_model` with the compressed form first, `morph::read_bone_model`) and poses bones
and tags (`pose_bones`, `bone_tag`, `tag_between`, `hung_on`). The one seam between them is a
`gen3::LodFind` (bytes by name): the loader takes it rather than a search path, so the same code
runs over the game's packs in a lab and over a map of fixture files in a test, and a game after
it (Enemy Territory) writes only its own choosing and hanging. Ask the kit for a reader before
writing one; ask an MPL session (not the kit's GPL one) for an engine/lab change.
