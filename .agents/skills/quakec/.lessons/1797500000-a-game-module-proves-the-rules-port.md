---
title: A game's own compiled module, hosted, proves our rules: mirror its world into the rules' record and play one match on each
date: 2026-12-05
scope: games/shooters_edge/games/q3/server/q3_mod_host.cpp, games/shooters_edge/games/q3/labs/se_q3_fight_lab.cpp
concepts: [qagame, module-host, mirror, parity, se-q3-fight, gpl-trace, call-table]
---

Hosting a mod's compiled game module behind rules a server already carries costs one field and a
hook per entry point: `Q3Game::module` set, each rules call hands the moment to the module, and
after every call the module's entities, clients (player state, then the slot's state and name)
and outputs are copied into the same record our rules fill, so the hosts change nothing. Then the
game's OWN module (pak6's) checks the whole rules port for free: the `se-q3-fight` lab's
`--module` plays the same scripted match on both and counts the players that end differently
(`module-match.players-unlike-ours`); 120 s of six players on q3dm17 ended equal to the bit. Two
traps: a hand-assembled test module's ARG slots must fit inside its ENTER frame (frame 32, the
arguments from 40), or the loader refuses it; and a system call dispatcher written as one
switch on the call number traces to the source's own switch (`make gpl-trace`: struct, rename
1.00), so write it as tables by subject (the server's own calls, the shared helpers, the bots'
range) of small answers instead. Name a new file for what it holds: `q3_module.cpp` was already
the game module table's row, and writing over it went unnoticed until `git status` said M.
