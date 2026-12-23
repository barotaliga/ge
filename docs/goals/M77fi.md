Status: done
Milestone: **A server that checks packs: a player's own spare packs do not put him out, and one put out reads why**: two faults of the third generation's kit
Exit: our client with a pack the server does not list joins a checking server, ours and an original's, for Quake III Arena and Return to Castle Wolfenstein; the original's client put out by ours shows the server's words; held by `tests/shooters_edge_q3_remote_servers_test.cpp` and `tests/gen3_*_test.cpp`
Labs: `se-rtcw-interop` (`--keep=1`), `se-q3-interop`

**Built (2026-12-23).**

- **A client reads and proves the packs the server names, and no others.** `packs_listed`
  (`kits/gen3/packs.hpp`) cuts the player's packs to the server's list before the proof is made;
  `packs_unlisted` names the sources to pass over, and the window shuts them in the search path
  (`vfs::shut_sources`) until the player leaves. They stay mounted, so nothing is read again on the
  way out.
- **One put out while loading reads why.** A slot let go before it was in the game gets its next
  snapshot at once and marked as in the game (`ServerSlot::dropped_early`), so an original client runs
  the words that came with it.
- The refusal says what to do: put the game's own pk3 files back, or fetch the server's.

**Checked on Return to Castle Wolfenstein**, `mp_beach` at `sv_pure 1`, the original's server and ours
side by side:

| Client | The original's server | Ours |
| --- | --- | --- |
| Ours, the game's packs | plays | plays |
| Ours, one more pack of his own | plays | plays |
| Ours, `mp_bin.pk3` changed | put out | put out |
| The original's, programs from elsewhere | put out, its error page gives the server's words | the same, with our words |

**Checked on Quake III Arena**, `q3dm1` at `sv_pure 1`, our window and the original's client, each on
the original's server and on ours: with the game's packs and with one more of the player's own both
play; with `pak6.pk3` changed both are put out and read the server's words.
