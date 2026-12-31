---
title: A demo video picks its game by fs_basegame, not by -game's folder
date: 2026-12-13
scope: games/shooters_edge/client/demos/demo_video.cpp, games/shooters_edge/client/content/game_folder.cpp
concepts: [demovideo, quake3, fs-basegame, game-adapter, figures, world-things]
---

`se -game /tmp/q3n/baseq3 -demovideo four ...` read Quake III's packs and played its recording, but
drew no player, held weapon, rocket or blast of the game's own and Quake's status bar: the run kept
the home game's adapter, so the world was read without Quake III's things. Name the game and its
folder instead: `se +set fs_basegame q3 +set fs_basedir_q3 <install> +set fs_homedir <scratch>
-demovideo four out.mp4 ...` (the status line says "Quake III Arena in ..."). A picture with no
figures in it is this mistake, not a missing feature.
