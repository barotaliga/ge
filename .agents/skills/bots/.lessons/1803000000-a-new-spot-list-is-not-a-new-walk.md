---
title: Spots added to the spam list are walked out for unless kept apart
date: 2026-12-20
scope: bot/brain/spam.cpp, bot/squad/team_nav.cpp, games/shooters_edge/labs/se_team_lab.cpp
concepts: [spam, spamshow, hotspam, hot-file, spam-plan, show-spot, head-to-head, rare-behaviour]
---

- `Fighter::spam_spots` feeds two behaviours: `spam_plan` WALKS a holder out to a node that sees
  a spot, `show_spot` fires from where he stands. A list appended to it (the hot file's spots)
  went to both, and the walk-outs cost the side with it frags on dm2; `own_spots` keeps the
  map's spots for the walk and the rest for the show-up rocket alone.
- Count how often a new rocket fires before reading frags: the show-up rocket is held off by its
  gates most of the time (`team.spamshow.<gate>`: rockets short 37 %, not roaming 35 % on dm2),
  so a spot list moves a match by a few rockets (`team.hot-rockets`: 2.5 on dm2, 0.7 on e1m2).
- The packs here are `--basedir=/mnt/project-files/paks --game=quake1`; the real hot files of
  14 QuakeWorld matches are `/mnt/project-files/hotspots/` (`--hotspots=` takes the folder).
- A 10-minute 4on4 set of 3 variants on 6 seeds takes about 6 minutes on the release labs with
  `--jobs=4`; the debug build is far too slow for sets.
