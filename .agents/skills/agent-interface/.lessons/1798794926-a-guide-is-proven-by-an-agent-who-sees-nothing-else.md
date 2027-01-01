---
title: A player's guide is proven by an agent that sees nothing but the installed folder
date: 2027-01-01
scope: consumer-skills/*, engine/cli/game/skills.cpp
concepts: [install-skills, usability, subagent, empty-folder, movie, guide]
---

The movie skill passed every test and its author had made films with it, yet its first command did
not open a game: on a fresh home `se -hidden +exec` waits for ever with no game chosen. Put the built
programs, a clean HOME with the paks and `install-skills`' output in a folder outside the tree, give
an agent only that and a task, and ask for a log of refusals with the exact words. Eleven of its
stumbles were sentences missing from the guide; two were better fixed in the CLI.
