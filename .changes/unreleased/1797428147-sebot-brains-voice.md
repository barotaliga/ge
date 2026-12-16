---
type: Added
title: sebot's bots talk by voice and may share one brain
---

The bots of one `sebot` process now talk to each other over their own voice, at the pace of speech: one speaks at a time, a line takes as long as saying it, and stale or repeated lines are dropped. Their teamsays are bound keys with no gap between them, there for spectators, recordings and people on the team. `--brain shared` gives the squad one mind, so a foe any bot sees is known to all; `--brain own` (the default) keeps each bot to what it sees and hears. `--voice=0` turns the voice off and `--say-gap=<s>` spaces the teamsays; each can be set in `bot.cfg`.
