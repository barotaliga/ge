// SERVER INFO for a Quake III Arena server joined (the shared SERVER SETTINGS page,
// menu/server_page.hpp): the sheet read from the server info its joined client holds, config
// string 0, which the server sends again whenever one of its settings there changes. The match's
// own settings first (the map, the game type, the limits, the slots, the name), the owner's to
// change over the remote console by their own names (a game type taken at the next map); then
// every other pair the server says of itself, by its own key, under SERVER. Said the same of a
// stock server and of ours: neither has a word a player may say to change a rule.
//
// ge:summary Quake III Arena's SERVER INFO: the joined server's info read into the settings sheet
// ge:keywords q3 server-info serverinfo settings-sheet q3_sheet_from_info config-string-0
// ge:keywords g_gametype capturelimit sv_hostname server-settings
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_remote_test.cpp
#pragma once

#include <string>

#include "server/sheet.hpp"

namespace shooters_edge::net {

struct Remote;

// The server info of the Quake III Arena server joined ("" while none is in yet).
std::string q3_remote_server_info(const Remote& r);
// The sheet's rows from that info (`whole`, the revision moved).
void q3_sheet_from_info(ge::server::SettingsSheet& sheet, const std::string& info);

}  // namespace shooters_edge::net
