Status: done
Milestone: **The server features left in one game's module, for every game on the third generation's kit**: what `M77ci` listed and did not move
Exit: each row below of `porting/shooters-edge/rtcw-ledger-server.md` is done or not taken with its reason; Quake III Arena's server behaves as before
Labs: none (`tests/gen3_bot_server_test.cpp`, `gen3_server_end_test.cpp`, `gen3_vm_words_test.cpp`, `shooters_edge_gen3_file_words_test.cpp`; `shooters_edge_q3_dedicated_test.cpp` holds the first game's server)

**Built (2026-12-27).**

- `kits/gen3/bot_server.hpp`: the bots' settings registered from a game's `BotServerDefaults` (its
  values, and `without`: the ones it has not) and read together (`bot_server_settings`);
  `bot_miniplayers` is the other spelling of `bot_minplayers`.
- `kits/gen3/server_names.hpp`: `rconpassword` and `cvar_restart`, handed to the server core as
  they are.
- `kits/gen3/vm_words.hpp`: `vminfo` and `vmprofile` at a served match (`vm_line`) and in a window.
- `games/shooters_edge/net/gen3_file_words.hpp`: `path`, `dir`, `fdir`, `whereis` at a served match.
- The server end (`kits/gen3/server_end_impl.hpp`): on a server that checks packs a client that
  moves for ten seconds without its proof is let go in words (it stayed half in until it left);
  a file asked for before the level was told lets the client go; a message that does not read is
  noted while `showdrop` is on.
- Found there already: the bot map held to its map file, the answer to `echo`, the refusals, a bot's
  mark (`ServerEnd::bots`).

A game on it: `add_bot_server_settings` where its rules bind their settings, `kServerSettingNames` and
`kServerCommandNames` on its `ServerGame`, and `gen3_file_line` and `vm_line` tried in its console
line; Quake III Arena's `games/q3/net/q3_dedicated*.cpp` shows each. The server end's part needs nothing.

**Return to Castle Wolfenstein's half (2026-12-27).** Its match server registers the bots' settings
with the ones its bots have (`bot_enable`, `bot_minplayers`, `bot_thinktime`; they never chat, blast
jump, throw a hook or read character files), takes the kit's spellings, and answers the file words
and `vminfo`, as its campaign's server does (`tests/rtcw_match_dedicated_test.cpp`).

Next: M77dw.
