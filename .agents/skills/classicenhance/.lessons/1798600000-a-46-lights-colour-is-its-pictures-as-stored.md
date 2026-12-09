---
title: A 46 map's surface lights take their colour from a picture as stored, white when none is found
date: 2026-12-09
scope: games/shooters_edge/classicenhance/lightmaps.cpp, kits/brush/lights.cpp
concepts: [rebake, surface-lights, lightimage, editorimage, sky, sun, v46]
---

The compile colours a lighting face by the mean of its light picture, else its editor picture,
else the picture of the material's own name, averaged as the bytes are stored and scaled to a
brightest channel of 1; with none of them found it lights white. The textures stage never
enhances a sky or a liquid, so reading the cache's albedo alone left q3dm1's lava and flames grey:
read the game's own picture first (`picture_means`). A sky's material often names an editor
picture the packs do not hold (q3dm1's `stars_red`): white is right there, not the texture's mean.

The sun is the first material with `q3map_sun`, which is the sky's in practice: `Material::sky`
is set by `skyparms` only, so a test material that says `surfaceparm sky` alone is not a sky to
it (the sky flag, 0x4 in `surface_flags`, is).

Compared from above, light only, beside the map's own lightmaps, q3dm17's rebake went from a
median near 0 with blown-out spots to 1.1 against the map's 0.7 (x 2 for the bake's units), its
bright spots where the map's are. q3dm1 is close indoors; its courtyard stays grey where the map
is pink, because the worldspawn's `_color` x `ambient` has no term in the bake yet.
