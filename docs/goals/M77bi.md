Status: done
Milestone: **A game's own pairs in the short answer to a browser**: a client that lists only servers naming its program finds ours
Exit: a game on `kits/gen3` hands in pairs its servers add to the short answer to a browser, and a game that hands in none answers as before.
Labs: `se-q3-list` (`tests/gen3_browse_test.cpp`, `tests/shooters_edge_q3_browse_test.cpp`)

**Built (2026-12-22).** A game's client may list only servers whose short answer names its program.
`ServerConfig::info_more` (`kits/gen3/server_end.hpp`) holds a game's own pairs;
`info_answer` writes them after the shared ones, in order, and leaves out one an info string cannot
carry. The answer's protocol number is now the end's own game's.

Next: RtCW's multiplayer servers name their program.
