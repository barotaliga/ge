---
title: A text reader is proved against the original's own reader, built from its source and run on every shipped file
date: 2026-12-20
scope: games/shooters_edge/rtcw/
concepts: [reader-proof, reader, animation-script, animation-table, original, black-box, gpl-3, 32-bit]
---

Return to Castle Wolfenstein's animation tables and scripts are read by a hand-written parser
full of quirks (words that end a line, ungets, values that gather). The proof that ours reads them
alike was cheap: in the game's own GPL-3 session, the original's parser files and a few stubs
compiled on the host with a dump of its structures beside the same dump of ours, over all 34
shipped files (one mismatch found at once: a flag meaning "may cross a line" passed where ours
means "stay on the line"). Keep that build in scratch, never the tree. A 64-bit build of 1990s
code can differ from the shipped 32-bit game (`memset` of `sizeof` a pointer clears one word
there): follow the shipped game and say so where it shows.
