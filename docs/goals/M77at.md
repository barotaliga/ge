Status: in progress
Milestone: **The window's join shared by the third generation**: a game on the kit joins a server with its hands, its predicted step and its scene, and nothing else of its own
Exit: `games/shooters_edge/net/gen3_remote.hpp` holds the join over the kit's client end, and Quake III Arena's join is what it hands in, its tests and its lab's digest unchanged
Labs: `se-q3-join`

**Built (2026-12-22).** The clock and the packets counted, the menu's stand, the packs and the map
repositories, the recording read as it grows, the stage told in words, and everything drawn between
the last two snapshots were in one game's module and read nothing of that game. They are templates
over the client end now (`gen3_remote.hpp`, `gen3_remote_fetch.hpp`, `gen3_remote_draw.hpp`), and a
game gives a `Gen3RemoteGame`: nine functions it must answer, and hooks it may (a new snapshot, a
game state, a weapon key, its own settings, the player run ahead).

Next: none.
