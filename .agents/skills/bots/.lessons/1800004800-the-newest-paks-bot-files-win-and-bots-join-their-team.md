---
title: The newest pak's bot files win, and a Quake III bot joins its team itself
date: 2026-12-06
scope: games/shooters_edge/games/q3/server/q3_brain_team.cpp
concepts: [q3-brain, team-orders, match-templates, pak-layering, se-q3-brain, bot-team]
---

- The bot folder's match templates differ between packs: the first pak's team lines and whispers
  use one bracket, the point release's (a later pak) another, and the later pak also adds the
  task preference, suicide and "for a while" templates. A lab that reads only the first pak hears
  no whispered order at all. Run `se-q3-brain` (and `se-q3-mod-bots`) with every pak, the newest
  last: `--files=<pak1>,...,<pak6>` over `--pack=<pak0>` (`lb::packs_reader`).
- In a team game the rules seat every new player as a spectator; a bot asks for its team itself
  once it has settled in (`team <name>` from the brain's `join_team`, the team its call named or
  the one the rules pick). Without it every bot of a team game watches.
- "x is the new team leader", printed when the first player joins a team, makes x the leader to
  every bot that hears it, bot or not, so the first bot of each team gives orders three seconds in.
- `Q3Hand::buttons` carries the game's buttons the shared command lacks (talk, gesture, yes, no,
  get flag); the brain fills it from the hands' actions each frame.
