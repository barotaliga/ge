---
title: A lab that hands a bot the map's items must spawn only what the game type spawns, and throw it on jump pads
date: 2026-12-05
scope: games/shooters_edge/games/q3/labs/se_q3_aas_lab.cpp
concepts: [q3-bot-goals, level-items, notfree, jump-pad, item-entity, lab-world, bot-chat]
---

- The level items read from the map's entities include team-only items (`notfree`). Hand them
  over as live entities in a free-for-all lab and the goal state ties none of them to a level
  item, so each turns into a dropped item: q3dm6 showed 11 phantom drops. Hand over only what the
  game type spawns.
- On q3dm17 a bot driven on foot stands on the jump pad's area with no way out but the pad: its
  route needs `kJumpPad` in the travel flags, and the lab's body must be thrown when it touches a
  pad (`q3_touch_jump_pad`) or it never leaves the area.
- Chat files keep their order inverted where it changes what a bot says: replies are tried last
  written first and the first of the highest priority wins, so a later reply of equal priority
  shadows an earlier one; one match is shared by every reply's template keys. Keys without `&` or
  `!` are alternatives: a gender key goes with `&`.
