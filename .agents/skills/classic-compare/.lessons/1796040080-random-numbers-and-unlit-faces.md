---
title: A sweep's monster differences are the random numbers; a dark area in the original is a lightmap question first
date: 2026-11-30
scope: games/shooters_edge/, plugins/brush/
concepts: [sweep, random, nextthink, mission-pack, unlit-face, lightofs, se-original, original]
---

The 63-map sweep (Quake's episodes and both mission packs, `MOD=hipnotic|rogue`) paired 3585
monsters; every DIFFERS row came from the progs' `random()`, which ours draws from its own
generator: a monster's first think lands at a random share of a second (so at 5 s one game's ogre
has stepped and the other's not), and Dissolution of Eternity's spawn and ogres draw their health.
Check the progs (`ge qc disasm <progs.dat>`, the spawn function) for a `random` call before
calling a health or first-step difference a bug. A region black in the original and lit in ours
(e4m4's start) was neither visibility (`r_novis 1` in the original's `CMDS` changed nothing) nor
a light style: the faces had no lightmap at all, and a face the light step never reached is drawn
dark. Read the faces' `lightofs` and styles out of the map before guessing at styles.
