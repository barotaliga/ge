---
title: se-q3-world draws its own built set, saying nothing, unless --basedir names the install
date: 2026-12-22
scope: games/shooters_edge/labs
concepts: [se-q3-world, stills, basedir, before-after]
---

`--game=` is a mod's folder here, not the install as in `se-client`. With `--map=q3dm17` and no
`--basedir=<install>` the lab draws the halls it builds itself, and a before and after agree on a map
neither drew. Look at one picture before trusting a diff, and take many starts (`--views=14`): the
one real difference of this change was in the eleventh.
