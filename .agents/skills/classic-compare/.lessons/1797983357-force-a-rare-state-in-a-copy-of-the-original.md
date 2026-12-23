---
title: Force a rare state in a throwaway copy of the original (a switch read from the environment), and look at every light's strength, not only its reach
date: 2026-12-22
scope: games/shooters_edge/rtcw/client/rtcw_bolts.cpp, games/shooters_edge/rtcw/labs/gpu_se_rtcw_level_lab.cpp
concepts: [original, staging, dynamic-light, lightning, billboard, shadows, se-rtcw-level]
---

A charged monster, a struck body or a burning piece is hard to reach by playing. Copy the original's
checkout to `/tmp`, let one environment switch force the state there, build and run it with its own
tools; delete the copy after. Our lab forces the same with a flag (`--charged`, `--burning`).

- **Compare the same body in the same place.** The first pair looked right in kind and was half as
  bright on the walls: the original lays some lights twice. Only a pair at the same distance showed it.
- **A model may be a picture**: the documents' model is one flat square whose material turns to the eye.
  A placed mesh does not turn; draw such a one as a sign (`put_rtcw_flat`).
- **A setting's higher values may do nothing in the original**: run each value before building it.
- Waking every monster at once stops the campaign's scripts with an error: wake only the kind wanted.
