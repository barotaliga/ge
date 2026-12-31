Status: done
Milestone: **A served match's console and settings for every game on the third generation's kit**: what a server's owner types and sets is the kit's, over each game's own defaults
Exit: Quake III Arena's dedicated server runs on the kit's server settings, console lines, map line, rotation, masters, match log and told packs with nothing about it changed; a second game binds them with its own defaults, leaving out the ones it has not
Labs: none (`tests/gen3_server_settings_test.cpp`, `gen3_server_desk_test.cpp`, `gen3_match_log_test.cpp`, `gen3_contents_test.cpp`; `shooters_edge_q3_dedicated_test.cpp` holds the first game's server)

**Built (2026-12-22).**

- `kits/gen3/server_settings.hpp`: `ServerSettings` bound by `bind_server_settings` from the game's
  `ServerDefaults` (masters, port, pure, sends, rates, and `without`: the settings it has not):
  private slots, ping limits, rates, flood protection, timeouts, masters, keywords, `sv_mapstart`,
  `sv_killserver`, the packet prints. `server_settings_apply` puts them where the server end reads
  them each pass; `setting_line` is a typed line that names a setting. New: `sv_download_maxrate`
  (`sv_dl_maxrate` is its other spelling), the rate of a client a pack goes down to.
- `kits/gen3/server_desk.hpp`: `status`, `serverinfo`, `systeminfo`, `dumpuser`, `kick` (a name,
  `all`, `allbots`), `clientkick`, `say`, `heartbeat`, `killserver`, and the remote console's lines
  run. `ServerDesk` holds the game's few answers: a bot let go, its name, why a player is kicked.
- `kits/gen3/map_line.hpp`: the line that names a map, only read, so the game may refuse or change
  it; the rotation, moved only when the game asks for the next map.
- `kits/gen3/masters.hpp`: the masters looked up when named and told when it is time.
- `kits/gen3/match_log.hpp`: `g_log` and `g_logsync`, the log written as the match goes.
- `games/shooters_edge/net/gen3_packs_told.hpp`: the packs a level's clients are told and sent, a
  map pack under its alias among them.
- `kits/gen3/contents.hpp`: the surface flags every game's rules read.

A game on it: bind the settings after its rules', keep `ServerDesk` and `ToldMasters` beside its
served match, and each pass call `server_settings_apply`, `server_run_rcons` and `masters_beat`;
Quake III Arena's `games/q3/net/q3_dedicated*.cpp` shows each call.

Next: M77i hosts its matches on these. The server rows not moved are listed in M77eg; what the older games'
servers could take is M77eh.
