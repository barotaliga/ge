---
title: The picture is scored by the lab, and each original has two looks to score against
date: 2026-11-30
scope: .agents/skills/classic-compare/
concepts: [se-original, pixel-match, picture-score, software-look, gl-look]
---

With an original's shot, `se-original` prints `picture.within4` and `picture.within16` (the share
of pixels whose every channel is within that many levels of the original's) and
`picture.mean_diff`, and writes `diff.png` (each pixel's largest gap, four times over). The
original's shot carries its "godmode ON" line and a crosshair, so even a perfect frame loses a
few pixels. Score both looks: Quake's original tools run its GL renderer with `agentshot.py
--renderer gl` (under `xvfb-run`), Quake II's with `RENDERER=gl`; `scripts/original.sh` passes the
renderer for Quake II only today, so a Quake GL run needs that line widened. A map whose models
pass the storage binding limit draws nothing in ours (the `[error] gpu: ... morph.vertices`
line): read the lab's log before reading a score of 0.
