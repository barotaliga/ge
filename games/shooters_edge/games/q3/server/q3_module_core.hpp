// WHAT EVERY HOSTED QUAKE III ARENA MODULE SHARES: the shared answers (kits/gen3/module_core.hpp)
// under the names the game's hosts use: a mod's compiled rules (q3_mod_host.hpp), its client game
// (games/q3/client/q3_cgame_host.hpp) and its menus each keep a table that points their call
// numbers at these answers (`q3vm::register_setting`, `q3vm::open_file` ...).
//
// ge:summary What every hosted Quake III Arena module shares: the shared answers under its names
// ge:keywords q3 module-core q3modulecore q3modhost q3vm hosted-module cgame qagame ui
// ge:skill quakec gen3
// ge:test tests/shooters_edge_q3_cgame_host_test.cpp
#pragma once

#include "gen3/module_core.hpp"

namespace shooters_edge::server {

using Q3ModHost = ge::gen3::ModHost;
using Q3ModuleCore = ge::gen3::ModuleCore;
namespace q3vm = ge::gen3::hosted;

}  // namespace shooters_edge::server
