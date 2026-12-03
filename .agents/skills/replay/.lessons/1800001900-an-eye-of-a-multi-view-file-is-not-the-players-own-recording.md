---
title: An eye taken out of a multi-view file is held to the player's state, not to his entity list
date: 2026-12-03
scope: games/shooters_edge/q3/net/q3_demo_convert.cpp
concepts: [demo-convert, multi-view, single-view, pov, visibility, round-trip, keyframe, game-state]
---

Converting one player's eye of a server's replay file into the game's single-view recording, and
a single-view recording into a replay file.

What cost a round here:

- **The server's file is not cut by sight.** It keeps every entity the match showed anyone, with
  who it was for, so an eye holds more entities than the snapshots the server sent that player
  (which are cut by what he could see). A test that holds the eye to the player's own recording
  compares his state bit for bit and asks that each entity he was sent is in the eye, not that
  the lists are equal.
- **A keyframe is the match before the block's first frame.** Writing a file from snapshots,
  put the keyframe of the state before a snapshot and then the snapshot as a frame; a level's
  first keyframe is its first snapshot without its lines, so that frame tells only the lines.
  Reading for an eye, make messages from frames only, or the first snapshot is written twice.
- **Strings travel in the state, not as lines**: drop the commands that only carry a config
  string when reading a recording, and write a command for each string that moved (or the game
  state again when one is too long for a command) when writing one.
- **A table's state compared before it is sized** crashes: a writer that compares the last
  strings it wrote must start with as many empty ones as the match has.
- **Prove the written recording in the original program** (`tools/agentshot.py --demo`): the
  same frame count and the same picture as its own demo is the check that the game state and the
  delta chain are right; our own reader agreeing with our own writer is not.
