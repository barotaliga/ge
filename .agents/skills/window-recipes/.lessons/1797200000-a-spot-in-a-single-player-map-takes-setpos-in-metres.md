---
title: A spot on a single-player map is reached by setpos in metres, and the base folder holds id1
date: 2026-12-13
scope: games/shooters_edge/games/q1/server/commands.cpp, .agents/skills/window-recipes/scripts/run.sh
concepts: [recipe, setpos, metres, basedir, centre-print, screenshot]
---

To film a trigger's centre print on Quake's start map the recipe stood the player in the skill
hall: `sv sv_cheats 1`, then `cmd setpos X Y Z` in METRES with y up (a map unit is 0.025 m and the
height is the eye's: units x 0.025, origin z + 22), not the map's units. `--basedir` must be the
folder that holds `id1/` (a folder of bare paks finds no map: link them into `<dir>/id1/`). A
`$recipe_out` inside a `screenshot` name is not expanded: give the shot a plain name. A centre print
lasts about two seconds: take the shot within half a second of entering the trigger.
