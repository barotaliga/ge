Status: done
Milestone: **A TV face for any game on the kit**: its own clients connect to a broadcast and watch it as spectators following a player
Exit: `kits/gen3/tv_face.hpp` over a game's traits (its fire bit, how a followed player's state is marked, a waiting viewer's state, the system info carried over, the lines left out, its chat line); Quake III Arena's `q3_tv_face` is its traits
Labs: `se-q3-tv` (`tests/shooters_edge_q3_tv_face_test.cpp`)

**Built (2026-12-22).** The viewers, strings and entities a face holds take the game's own limits.

Next: M77bu, the relay that feeds it.
