---
title: Name the original's renderer beside every score; Quake's GLQuake needs its own shots
date: 2026-12-01
scope: .agents/skills/classic-compare/
concepts: [glquake, original-sh, renderer, gl-look, r-opengl, pixel-match]
---

The two classic looks score only against their own renderer: the software look scores 0 to 20%
against GLQuake and the GL look 89 to 99%. `scripts/original.sh` passes `--renderer` only for
Quake II, so Quake's GL shots come from the quake checkout's `tools/agentshot.py --renderer gl`
under `xvfb-run -a` with the script's other arguments (or the pixel-match pairs named `q1gl-*`).
Letting the script take `--renderer=gl` for Quake is a wish for a session that has read no GPL
source (the script is MPL).
