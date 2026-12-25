---
title: Count the automatic replays over a whole crowded match before trusting a weight
date: 2026-12-25
scope: genres/shooter/match_highlights.cpp, games/shooters_edge/client/demo_replays.hpp
concepts: [action-replay, highlights, weights, autotrack, se-replays]
---

The moment rules looked right on a duel and on the staged matches of the tests, and gave 54
replays in a twenty minute 4on4, most of them of a kill a minute old. Scan a whole real recording
after changing a rule or a weight: `labs se-replays --file=<recording> --film= --seconds=1800`
draws nothing and prints every moment and every replay with the match time it ran at. The gate is
`kReplayLeast` with `kReplayRestS` and `kReplayStaleS`; a kind that only autotrack should care
about keeps its track weight and stays under it.
