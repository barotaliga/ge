---
title: A steady one-pixel offset may be the checkout's own compiler, not ours: read the shipped program's constant
date: 2026-12-26
scope: games/shooters_edge/labs/original_hud.sh, games/shooters_edge/q3/labs/se_q3_hud_lab.cpp
concepts: [original, hud, offset, qvm, compiler, constant, centre-print]
---

Quake III Arena's centred messages stood one row lower in ours. The checkout compiles the game's code
again, and that compiler works 480 * 0.30 out as 143; the programs in the shipped packs hold 144, as
ours does. Before "fixing" ours to a steady small offset, look for the constant in the pack's own
program. The checkout stays as it is: the lab passes the checkout's row.
