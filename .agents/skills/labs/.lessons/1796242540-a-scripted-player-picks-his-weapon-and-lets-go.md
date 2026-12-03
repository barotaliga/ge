---
title: A lab's scripted player must pick his weapon and let go of fire, or the match measures nothing
date: 2026-12-02
scope: games/shooters_edge/labs
concepts: [lab, scripted-players, weapon-choice, respawn, auto-switch, hits, scoreboard]
---

The first run of `se-q3-fight`'s match had one player with a hundred hits and three with none.
Nothing was wrong with the rules. The three had walked over every weapon in the hall, and a hand
that takes whatever was picked up last (as the game's client does) ended on the hook, which
harms nobody; and a player who came back holding fire had his buttons ignored until all came up,
which a script that always fires never does.

What a scripted player needs, however small he is:
- **his weapon chosen each step** from what he owns that has rounds, by distance, never left to
  the pickup order;
- **a few steps with no button down** after he comes back;
- **a column of hits beside the score** in the lab's table: a zero there is the script's fault
  and shows at once, where a zero score could be bad luck.
