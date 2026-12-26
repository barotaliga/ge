---
title: The original Quake II's capture the flag runs with the agent tools
date: 2026-12-26
scope: .agents/skills/classic-compare
concepts: classic-compare quake2 capture-the-flag agentshot game-module
---
The original's checkout holds the `ctf` game's source but does not build it. Copy `Quake-2/ctf` and
`sdl/agent_game.c` to a scratch folder, make the four `*OFS` macros use `offsetof`, take `static` off
the armour indices (`g_items.c`) and `is_quad` (`p_weapon.c`), compile every file with
`-shared -fPIC -fcommon -fno-strict-aliasing -DC_ONLY -DAGENT_IN_GAME` into `ctf/game.so`, and put the
packs beside it. Then `agentshot.py --game ctf --map q2ctf1 --fixed 25` with `--cmd "agent_at 6 +attack"`
and `--ents` every tenth gives the hook's place and the player's pull in numbers to hold ours to.
A cable drawn with its links tipped the wrong way was seen only beside the original's picture.
