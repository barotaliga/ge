---
title: A golden line whose hash alone differs is found by stepping ours and the recorded game in lockstep
date: 2026-12-20
scope: games/shooters_edge/rtcw/defs/rtcw_move*.cpp, porting/parity/rtcw-move
concepts: [golden, recorder, lockstep, move, hash, dice, water-type, float-pi]
---

A recorded move's line prints a few fields and a hash folded over the whole state, so a line
can show every printed field equal and still differ. Reading code to guess the field cost more
than building a throwaway recorder that runs ours and the game's own library on copies of the same inputs each
command and prints the byte offsets that differ: Return to Castle Wolfenstein's multiplayer move
differed only in an output the weapon step clears (the water's kind), found in one run.

- Snapshot the dice before our step and restore them before the game's, or every breath and
  random pick reads as a difference.
- A game's move compiled as a native library for recording takes the host's math header: a constant the game's
  own header only defines when the system has none (pi as a float) comes out as the system's
  double. Force-include a header that drops it, record the tables again, and say so.
- The kit's slide-along-the-ground call clips, normalizes and scales in one go; a game that stops
  between the clip and the normalize when nothing is left across the ground needs the clip alone
  first, or a landing body bounces up at its fall speed.
