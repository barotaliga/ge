Status: done
Milestone: **A broadcast to and from the program's own recording, for any game on the kit**: one eye taken out of a match, a recording read into one, every player's exported, and a live eye
Exit: `kits/gen3/tv_demo.hpp` over a game's traits (its title, file ending, names, dedicated server and scores line); Quake III Arena's `q3_demo_convert` is its traits and one line a call; the window's live eye is `client/tv/gen3_live_eye.hpp`
Labs: `se-q3-demo` (`tests/shooters_edge_q3_demo_convert_test.cpp`)

**Built (2026-12-22).** Messages, strings and recording blocks take the game's own wire limits.
A recording is told from another game's of the same shape by the protocol its server names
(`gen3::demo_protocol`), so each game's reader takes only its own.

Next: M77bt, what a TV viewer is shown and follows.
