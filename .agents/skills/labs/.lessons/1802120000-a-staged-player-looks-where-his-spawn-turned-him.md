---
title: Clear a staged player's spawn turn, or his view is off by it
date: 2026-12-26
scope: games/shooters_edge/labs
concepts: [listen_frame, delta_angles, forced, view, staging, q2-ctf]
---

A lab that places a player by hand and sets `Listen::view` in the same frame he spawns looks past its
subject: the server's turn (`move.delta_angles`, `forced`) waits for a command that echoes it, which the
lab's own view never does. Zero the delta angles and clear `forced` where the lab moves him
(`move_to` in `gpu_se_q2_ctf_lab.cpp`). Place feet on the floor itself (a quarter unit above it reads as
falling, and the figure jumps).
