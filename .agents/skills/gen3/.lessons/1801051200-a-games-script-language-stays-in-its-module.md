---
title: A game's level-script language stays in its module; only the word reader is the kit's
date: 2026-12-20
scope: games/shooters_edge/rtcw/server/rtcw_script.cpp
concepts: [tech-kit, level-script, word-reader, layering, licence]
---

Return to Castle Wolfenstein's entity and cast scripts (`maps/<map>.script`, `.ai`) are the
game's rules, so their tables, block walk and run live in `rtcw/server/` (GPL-3.0), not in the
kit. What every game on the generation shares is the plain word reader under them (white space,
comments, quoted words, "the rest of this line"), which the kit gains as `gen3/words.hpp` from a
session that never read the game. A later game on the kit with the same script language and
the same licence tier may share it only through a lift row, never by including the module.
Read the script files the way the game does: one block per entity, walked from the top on
demand, so a fault in a block no entity reads never shows; `faults()` walks every block for a
whole-file check, and the lab over every campaign map keeps the reader honest.
