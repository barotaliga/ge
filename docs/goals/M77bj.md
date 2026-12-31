Status: done
Milestone: **One server list for the third generation**: the status and master asks and their readers, for any game on the kit
Exit: the server list's status and master asks and their readers are written once in `kits/gen3`, a game handing in its protocol number, its kinds of match and its own names; Quake III Arena reads them from there.
Labs: `se-q3-list` (`tests/gen3_server_list_test.cpp`, `tests/shooters_edge_q3_browse_test.cpp`)

**Built (2026-12-22).** `kits/gen3/server_list.hpp`: a `ListedGame` record and
`listed_query<kGame>()`, which gives the engine's `ServerQuery` its four functions. The game keeps
its LAN ports, its master's port and its ids at our own masters. `games/q3/net/q3_list` is the record and
those.

Next: RtCW's two programs hand in theirs.
