---
name: move-scripts
description: "Use to make the player in a running game MOVE from a text file in gameengine2: a movement script written from nothing (`ge-moves 1`: hold, tap, turn, look, face, track, until, check) that walks, aims with the mouse, jumps across lava, rides a lift or strafe jumps, or a player's own recording (`controls_record`, `.controls`) played back; running either headless with `controls_play <file> log fast quit report=`, following what happens to him in the console (left the ground, landed, hurt, died, stuck) and correcting the script from that. Load it to reproduce a bug that needs hands on the keys and the mouse, to reach a place a map's `setpos` cannot show honestly, or to film a move."
---

# Movement scripts

**Read [`consumer-skills/move-scripts/SKILL.md`](../../../consumer-skills/move-scripts/SKILL.md) first**: what the two
kinds of file are, a way cut from a demo, the loop, every line of a script, what the log says and what to change.
It is the one a player's agent gets (`secli install-skills`), so what is true for a player is written there.
`<game's CLI>` in it is `secli`, `<game's program>` is `se`.

What only holds in this repository:

- The formats are the head comments of `engine/input/controls_file.hpp` and `engine/input/move_script.hpp`;
  `docs/input.md` § Movement scripts has the rules. `tests/gamecli_skills_test.cpp` reads the guide's scripts.
- `ge controls show` and `tidy` are `secli`'s. `find` and `cut` are `secli`'s alone: they read the games' demos.
- To film a move: `controls_play x.moves record=x fast quit`, then `controls film` on the recording (`movie`).
- In the container leave the recording's look out with `nolook`.
- A place a map's `setpos` cannot show honestly is reached with a script; say in the PR which one.
- To prove a fault is gone, play the same file before and after the fix, each three times.
- A move seen in a demo, as a spectator or on TV is recorded as the player watched: `docs/input.md` § Another
  player's controls.
