---
title: One match is told by its time and its people, so made-up matches must not overlap
date: 2026-12-31
scope: engine/replay/library_groups.cpp, tests/replay_library_groups_test.cpp
concepts: [copies, joined-demos, same-match, overlap, recorder, made-up-matches]
---

Two recordings on one map with the same people at the same time are one match whatever their scores,
since a player's own begins late. A test or lab that wants two matches from made-up facts must give them
times that do not overlap (or none): two minutes apart is no longer enough. Recordings chain through a
long one, so a group also refuses two of one recorder at different times (`parted`).
