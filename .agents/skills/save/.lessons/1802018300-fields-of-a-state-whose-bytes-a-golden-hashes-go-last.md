---
title: New fields of a state whose bytes a golden hashes go last, and out of the hash
date: 2026-12-25
scope: games/shooters_edge/games/rtcw/defs/rtcw_move.hpp, games/shooters_edge/games/rtcw/defs/rtcw_move_scenarios.cpp, games/shooters_edge/games/rtcw/server/rtcw_save_fields.hpp
concepts: [golden, digest, state-block, save-version, since, rtcw-move-keep]
---

The move's scenarios hash the raw bytes of `RtcwMoveKeep`, so a field added for a borrowed weapon
changed every golden though no step moved. Put such a field last and hash up to it
(`offsetof(RtcwMoveKeep, run_frame)`): the goldens then still say the game's own move is what it was.
In the save, raise the chunk's version and read the field with `io.since(2, ...)`, so older saves
open with it at rest.
