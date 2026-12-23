Status: open
Milestone: **A server that checks packs: a player's own spare packs do not put him out, and one put out reads why**: two faults of the third generation's kit
Exit: our client with a pack the server does not list joins a checking server, ours and an original's, for Quake III Arena and Return to Castle Wolfenstein; the original's client put out by ours shows the server's words; held by `tests/shooters_edge_q3_packs_test.cpp` and `tests/gen3_*_test.cpp`
Labs: `se-rtcw-interop` (`--keep=1`), `se-q3-interop`
Priority: 40

Found by M77fh, 2026-12-23. The code is GPL-2.0-or-later (`kits/gen3`, `games/shooters_edge/net`): a
session that has read no GPL-3.0 source.

1. **A spare pack puts our client out.** `games/shooters_edge/net/gen3_remote.hpp` (`hold_packs`)
   proves every added pack the player has mounted, through `packs_want(..., "")`; the server refuses a
   sum it does not list. While a server checks packs, a client should read only the packs it lists
   (`sv_paks` in the level's settings), the stock ones among them, and prove only those. The proof is written while the
   level's settings are read, so the list has to be cut there (`pure_claim` in
   `kits/gen3/packs.cpp` given the server's sums), and the files searched have to be cut to match.
   To see it: a pack with one text file beside the game's own, `sv_pure 1`, then join. Ours is dropped
   after a second, by both servers; the original's client plays on both.
2. **One put out while still loading never reads why.** A client that has not yet been shown the
   level runs no command from the server, and the messages a dropped slot gets are marked as not in
   the game yet. So the original's client says "Server disconnected for unknown reason". In
   `take_claim` (`kits/gen3/server_end_impl.hpp`) the slot should be sent one ordinary snapshot,
   marked as in the game, before `server_drop`; a snapshot comes from the game, so the kit asks for it
   (`EventKind`, or a drop that waits for the next snapshot). To see it: the original's client with
   its programs outside the packs joins ours at `sv_pure 1`.
