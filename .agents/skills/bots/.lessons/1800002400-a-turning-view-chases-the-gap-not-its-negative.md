---
title: A bot whose view eases toward its aim never fires when the gap's sign is flipped
date: 2026-12-06
scope: games/shooters_edge/games/q3/server/q3_brain.cpp
concepts: [q3-brain, over-reaction-view, turn-view, trigger, se-q3-brain]
---

- The over-reacting view adds `speed - wanted` to its speed, where `wanted` is the gap taken as
  view less ideal times the view factor. Written as ideal less view, the speed pushes away from
  the aim: the bots walk, fight and chase as meant, yet never have the enemy in their narrow fire
  cone, so not one shot is fired in a whole match.
- Find such a fault by counting why the trigger refuses (a tag per early return, printed for one
  run of `se-q3-brain --pack=...`): every refusal at the field-of-view check points at the turn.
- The brain is held to the same bots on the same map in `se-q3-mod-bots` (a hosted game module):
  distance run should match; frags and deaths show how keen each side fights.
