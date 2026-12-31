---
title: A turn of the view (a spawn, a teleport) is counted by the client that took it, never guessed from where a command looks
date: 2026-12-30
scope: games/shooters_edge/server/rules_runner.hpp, games/shooters_edge/client/listen/listen.cpp, games/shooters_edge/net/remote.cpp, genres/shooter/client.hpp
concepts: [teleport, view-turn, delta-angles, turns-taken, tell-turn, held-turn, pitch-limit, stuck-view]
---

Quake II's and Quake III Arena's rules turn a view by an offset added to the one a command names. The
window made the turned view its own, and the rules dropped the offset once a command came back
looking exactly there. One mouse count in that frame and it never did: the offset was added again
every frame and the view span and ran to the floor. Every test stood still, so none saw it.

- Rules that turn by an offset set `turns_by_offset` and call `tell_turn` with the offset; a packet
  says how many turns its client has taken (`sh::Packet::turns_taken`), and `taken_offset` is what
  comes off. -1 keeps the old match by view (bots, labs).
- Joined to a server that holds the turn, the pitch is limited on the view he SEES
  (`Remote::held_turn` in it), not on the part sent: else a teleport walked into 80 down leaves 9
  degrees below the horizon.
- Test a view with the mouse moving every frame (`tests/shooters_edge_view_turns_test.cpp`).
- Building the tests of the old code to see them fail: `git checkout HEAD~1 -- games genres kits`,
  build, then back; the compiler cache makes both cheap.
