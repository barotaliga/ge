Status: in progress
Milestone: **A recording read by the game that is loaded**: two games that record in one shape each read their own
Exit: `open_demo` asks the loaded game's module first, and a recording of another third-generation game has a format of its own (`DemoFormat::gen3`), its module saying whose
Labs: none (`tests/shooters_edge_q3_demo_play_test.cpp`)

**Built (2026-12-22).** The games of the third generation record in blocks of the same shape, so the
first module asked took every such file. `open_demo` now takes the loaded game's module and asks it
before the others; a series asks the game of the recording before. What shared code did for Quake
III Arena's recordings because of their shape (the clock on every frame, the player's own motion,
the player under his eye) it does for both (`third_generation`).

Next: none.
