// THIS GENERATION'S OWN SPELLINGS of what every server has under our names: the settings and the
// console commands a server of any game on the technology hands to the server core
// (`ServerGame::names`, `ServerGame::command_names`), so its owner may type and write in a config
// what the original read.
//
// ge:summary The generation's spellings of the server core's settings and commands, for any game
// ge:keywords server-names rconpassword rcon_password cvar_restart resetall setting-name
// ge:keywords command-name spelling synonym
// ge:skill gen3 console
// ge:test tests/gen3_bot_server_test.cpp
#pragma once

#include "server/server.hpp"

namespace ge::gen3 {

inline constexpr ge::server::SettingName kServerSettingNames[] = {
    {"rconpassword", "rcon_password"},
};
inline constexpr ge::server::CommandName kServerCommandNames[] = {
    {"cvar_restart", "resetall"},
};

}  // namespace ge::gen3
