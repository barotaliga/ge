---
title: Film Quake's own shots with --progs=pack: the lab's arena fires from the exact middle
date: 2026-12-30
scope: games/shooters_edge/labs/gpu_se_client_game.cpp
concepts: [se-client, progs, pack, nailgun, nails, barrel, own-shots, arena, before-after]
---

`se-client` plays the built-in arena's rules unless told otherwise, and those fire every nail from the
middle of the view. A fault in how a nail leaves the left or the right barrel then never shows: the
films before and after the fix were the same picture. `--progs=pack` runs the pack's own program,
which fires nails four units to either side. When a before and an after look alike, check first that
the lab runs the rules the report was made under.
