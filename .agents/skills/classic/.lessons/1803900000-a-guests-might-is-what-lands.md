---
title: Balance a remixed monster by what lands, and measure it with campaign-play
date: 2027-01-01
scope: games/shooters_edge/profiles/monster_lands.hpp
concepts: [cr-monsters-match, monster-might, lands, remix-monsters, balance, campaign-play]
---

Points a second counted off the attack tables rank monsters wrongly against a moving player: a sniper
lands two thirds of them, a gunner's grenades one in fifteen, so a guest matched by the count alone was up
to ten times as hard. `labs campaign-play --monsters=<game>` plays a level with guests; its table "what
each sort of monster took off him" over the might it was played with is the share in `monster_lands`. Two
traps: a monster that mends after every hit has to be given an end of its own (`mends_left`), or a level
with many is never left; and a rare hard hitter in place of a constant one needs the cap on `match_harm`,
or its one rocket kills at once. Judge over the sum of the levels: a single level moves tenfold by seed.
