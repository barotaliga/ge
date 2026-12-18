---
title: A knot in a party's track picture may be swimming, not a bot stuck; read the trace first
date: 2026-11-28
scope: kits/shooterbots/party.cpp, games/shooters_edge/q1/bots/q1_coop_episode.cpp
concepts: [party, helper, stranded, kill, respawn, unstick, swim, pool, track, jitter, party-stranded]
---

- e1m2's tight scribble in the middle room read as a helper jittering in place. A per-second
  print of each helper (origin, pilot mode, route size, objective) showed two things: one helper
  idle with no route far from everyone (stranded), and the scribble itself was swimming
  (PilotMode::swim) in the pool under the room, the stand-in in it too, picking pool nodes one
  after another for minutes. Print the pilot's mode before naming a knot.
- A stranded member's `kill` (party_stranded) is the person's own fix and is inert unless it
  fires: compare `--unstick=0` in the same binary, and only the runs where it fired differ
  (unchanged runs match digest for digest). It kept helpers nearer and the party killing more, but
  moved no finish and cost one (e1m2 seed 1), so judge it on near share and kills, and say so.
- A labs binary copied aside earlier is not "main's before": main moved under it and runs where
  the new rule never fired still differed. Before/after only from one build with a switch.
