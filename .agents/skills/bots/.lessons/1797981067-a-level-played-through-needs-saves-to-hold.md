---
title: A level played through is judged with saves on, on every skill, and never on one death
date: 2026-12-22
scope: games/shooters_edge/games/rtcw/labs/rtcw_play_lab.cpp
concepts: [rtcw-play, campaign, saves, loads, golden, playthrough]
---

A fight's end turns on the smallest change, so one run that dies says nothing about the change just
made. `rtcw-play` saves in quiet moments and goes on from there. No save is
made in poor health, and the first save is never dropped: a run that had used up all of its
saves had nothing to go on from. Look at the place of the deaths, not their number: four at one
spot in good health is a trap (`--from="x y z" --step=n --trace=2` plays that part alone), deaths
all over a fight are the fight. A change to the tester or the rules is run on all levels and skills
before `kGoldens` is rewritten. He goes back by
two saves at the most: when each time he went back by one save more, a hard fight near a level's end
sent him to its start over and over, and castle never ended on the hardest skill. Where the trace
shows him at the level's start again and again, look at the saves, not at the fight.
