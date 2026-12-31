---
title: A trial's step must divide the server's frame, and a lost move is an honest prediction miss
date: 2026-12-02
scope: games/shooters_edge/games/q3/net/q3_predict.hpp, games/shooters_edge/games/q3/net/q3_host_trial.cpp
concepts: [prediction, trial, step, server-frame, aliasing, snapshot-rate, miss, lost-move, command-time]
---

A trial loop that fires the server's frame on `now % frame == 0` with a step that does not divide
the frame fires it at the least common multiple: a 4 ms step with a 50 ms frame gave 10 snapshots
a second where the game sends 20, and every number measured on it was of another game. Count the
server's frames from an accumulator, and check the snapshot count against seconds times the rate
before believing a table. For prediction, compare the guess kept for a move's time with the
snapshot that answers that move, never the newest drawn place with the newest snapshot. On a link
that loses packets some guesses will differ: the server never ran a move the network ate, so the
answer is right and the miss is real. A lab says so instead of tuning the count to zero.
