// THE THIRD GENERATION'S JOIN SETTINGS, the same in every game on that technology: what the window
// sends a server, how it reads one, what it tells of the player and what it writes of a download,
// under the names the games' configs and menus use. A game calls `add_gen3_join_cvars` while it is
// the game loaded, then registers what only it has. The shared join (net/gen3_remote.hpp) reads
// them by name.
//
// - **The link**: `cl_maxpackets` (the shared `cl_c2spps`, 30 the default), `cl_packetdup`,
//   `cl_nodelta`, `cl_timenudge` (-30 to 30 ms), `cl_timeout`, `net_qport`; `cl_maxping` and
//   `cl_serverstatusresendtime` for the lists and the status asked; `rconaddress`, the spelling of
//   `rcon_address` where the window has it.
// - **Printed**: `cl_shownet`, `cl_showsend`, `cl_showtimedelta`.
// - **The player**: `snaps`, `handicap`, `sex`, `cl_anonymous`; the game sends them itself.
// - **Downloads**: `cl_allowdownload` (off as the games ship); read-only, written while joined,
//   `cl_currentserveraddress`, `cl_downloadname`, `cl_downloadsize`, `cl_downloadcount`,
//   `cl_downloadtime`.
// - **The window's state**, read-only (`kSessionStateNames`, client/window/session.hpp):
// `cl_running`,
//   `cl_paused`, `sv_running`, `sv_paused`.
// - **The run ahead**, `add_gen3_predict_cvars`: `cg_nopredict` (own moves drawn as answered, not
//   ahead), `cg_errordecay` (100 ms: how long a wrong guess glides away), `cg_showmiss` (printed).
// - `activeaction`: commands run once when next in a level.
//
// ge:summary The join settings every game of the third generation shares: link, player, downloads
// ge:keywords gen3 cvars join-settings add_gen3_join_cvars cl_maxpackets cl_timenudge cl_packetdup
// ge:keywords cl_nodelta cl_shownet cl_showsend cl_allowdownload cl_maxping cl_timeout net_qport
// ge:keywords snaps handicap sex cl_anonymous activeaction rconaddress cl_running sv_running
// ge:keywords add_gen3_predict_cvars cg_nopredict cg_errordecay cg_showmiss prediction
// ge:skill console net
// ge:test tests/shooters_edge_gen3_join_cvars_test.cpp
#pragma once

#include "console/console.hpp"

namespace shooters_edge::client {

// The defaults the games ship differently.
struct Gen3JoinDefaults {
  int snaps = 20;  // snapshots a second asked for
};

void add_gen3_join_cvars(ge::console::Console& c, const Gen3JoinDefaults& defaults = {});
// The run ahead of the server's answers (`cg_nopredict`, `cg_errordecay`, `cg_showmiss`): each
// game's join reads them by name and calls this beside the join's.
void add_gen3_predict_cvars(ge::console::Console& c);

}  // namespace shooters_edge::client
