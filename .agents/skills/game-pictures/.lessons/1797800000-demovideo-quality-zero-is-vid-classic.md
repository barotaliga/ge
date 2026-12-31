---
title: A demo video at quality 0 needs +set vid_classic 1, since r_quality is a command
date: 2026-12-19
scope: games/shooters_edge/client/demos/demo_video.cpp, games/shooters_edge/menu/quality.cpp
concepts: [demovideo, quality-zero, classic-mode, classic-look, quake3, original-compare]
---

`se ... +set r_quality 0 -demovideo` still drew the modern look (its log line says
`-demovideo in vid_classic 0`): `r_quality` is a preset command, so `+set` makes a plain cvar
and runs no row. Pass `+set vid_classic 1` for the classic drawing, and read that log line
before comparing with an original. To match an original Quake III frame by frame, record the
scene in the original (`agentshot.py ... --cmd "record name" --cmd "agent_at T stoprecord"`),
capture its playback per frame (`timedemo 1`, `agent_sleep k "agent_capture ..."`: one frame a
snapshot) and export ours at `--fps=20`: frame k of each is the same snapshot.
