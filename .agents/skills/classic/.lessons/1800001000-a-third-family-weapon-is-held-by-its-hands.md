---
title: A third-family weapon is held by its hands; read alone it stands at the eye and fills the view
date: 2026-12-17
scope: games/shooters_edge/classic/held_parts.cpp, games/shooters_edge/q1/client/qw_adapter.cpp, games/shooters_edge/q2/client/q2_adapter.cpp
concepts: [held-weapon, md3, tag-weapon, hands, remix, cr-items, view-model, atlas, material-script]
---

Quake and Quake II read a held weapon as one file authored at the eye. Quake III Arena's weapon
file has its grip at its origin; its hands' file (`<w>_hand.md3`) places it with `tag_weapon`, and
some have a barrel file on `tag_barrel`. Read through `open_model` alone, the weapon was drawn
round the camera and covered the picture, in both windows, with no error anywhere.

**The rule:** a classic window's held set reads a `.md3` through `ge::classic::held_parts`, which
joins the weapon, hands and barrel at the eye. Check a pairing by putting it beside the original
game's own frame at the same size (`classic-compare`'s Quake III build: `agentshot.py --weapon`).

- A surface's material name is often a script's material, not a picture: the railgun's glow bars
  are an additive stage whose picture is dark, and a tube scrolls a picture repeated five times
  along it. Resolve through the game's material book (`content::open_materials`), leave out a
  surface that only adds light, and repeat a picture in its band as often as the coordinates run.
- `morph::frame_normals` indexes `source_vertex`: a model built by hand must fill it (one entry a
  vertex), or the normals read past the end.
