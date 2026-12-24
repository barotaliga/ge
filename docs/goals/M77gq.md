Status: done
Milestone: **Quake III Arena's looping sounds carry as far as in the original**: torches, machines, flying rockets and held weapons' hums die out where the game has them die out, and the maps' own speakers are heard
Exit: a speaker and a rocket measured at several distances in the original and here give the same curve; no other game changes
Labs: none of its own: `shooters_edge_loop_law_test` holds the measured curve, `shooters_edge_q3_demo_play_scene_test` the speakers

**Measured (2026-12-24).** Loudness by distance, each as a part of its own loudest. The original's is
read off its mixer, the listener facing the sound: a speaker of `q3dm17` (`world/evil.wav`), and the rockets
in the recording `four` (both ears together). Ours is the root mean square of the playback's output for the
speaker's own recording.

| Units away | 30 | 60 | 150 | 300 | 500 | 700 | 900 | 1100 | 1300 | 1400 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| The original | 1 | 1 | 0.93 | 0.82 | 0.64 | 0.49 | 0.33 | 0.18 | 0.02 | 0 |
| Ours before | 0.91 | 0.82 | 0.55 | 0.10 | 0 | 0 | 0 | 0 | 0 | 0 |
| Ours now | 1 | 1 | 0.94 | 0.82 | 0.66 | 0.50 | 0.34 | 0.18 | 0.02 | 0 |

| A rocket's distance in the original | 75 | 230 | 415 | 514 | 636 | 759 | 916 | 1038 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Loudness, of 127 | 126 | 111 | 92 | 82 | 69 | 57 | 41 | 29 |

The window with Quake II's sound settings at hand used that game's fall-off instead, gone at 413 units.

**What changed**

- `games/shooters_edge/classic/loop_law.hpp` states how far a game's loops carry and sums every copy of
  one recording into one voice, ear by ear. A game asks for it in its adapter (`GameAdapter::loops`); only
  Quake III Arena does.
- A map's speakers that go round (torches, machines, portals, wind) were silent: the reader never marked them
  present. They sound now, at 90 to a moving thing's 127, as in the original.
- One voice for each recording is needed: `q3tourney1` has 60 speakers within reach of one another, and the
  playback has ten loop voices. Of different recordings a map has at most seven in reach.
- The watched player's own server loop (the hiss of lava) is heard.

**Left**: a sound that plays once (a shot, a step, a door) is whole only at the ear and gone at 1000 units
here, where the original has the same curve as for its loops, 80 and 1330 (row M77gr).
