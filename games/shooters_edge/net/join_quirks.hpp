// The few places where one game's join of a server works unlike the others', held as one value in
// its network row (`NetModule::quirks`, net/net_module.hpp). The shared join (net/remote.cpp,
// net/match_record.cpp) asks it before taking its usual way; a row that leaves it at its defaults
// is joined the usual way. Quake's row (q1/net/q1_module.cpp) is today the only one that sets any.
//
// ge:summary Where one game's join differs from the others': flags and hooks a network row sets,
// ge:summary each at the usual way by default
// ge:keywords join-quirks net-module module-table client-port skins match-phase match-facts
// ge:keywords record-closed account-tag net-graph
// ge:skill shooter net
// ge:test tests/shooters_edge_game_module_test.cpp
#pragma once

#include <cstdint>
#include <string>

namespace ge::console {
class Console;
}  // namespace ge::console
namespace ge::hud {
struct NetHistory;
}  // namespace ge::hud
namespace ge::server {
struct SettingsSheet;
}  // namespace ge::server
namespace shooters_edge::client {
struct MatchFacts;
}  // namespace shooters_edge::client

namespace shooters_edge::net {

struct Remote;

struct JoinQuirks {
  // Switches, true for the usual way.
  bool client_port = true;    // `net_clientport` picks the client's port (false: any free one)
  bool skins_by_look = true;  // `skins` lists the players' looks (false: their skins, all slots)
  bool counts_unanswered = true;  // `remote_unanswered` counts its moves for the lag graph
  bool rules_words = true;        // the game's own words (`use`, `inven`) go to its server

  // Hooks; null takes the usual way.
  const ge::hud::NetHistory* (*net_graph)(const Remote&) = nullptr;  // usual: the end's `net`
  bool (*net_icon)(const Remote&) = nullptr;                         // usual: never shown
  void (*each_frame)(Remote&, ge::console::Console&) = nullptr;      // joined or not, every frame
  std::string (*account_tag)(const Remote&) = nullptr;               // usual: none in its info
  bool (*phase)(const Remote&, std::string& status) = nullptr;       // usual: not said this way
  void (*facts)(const Remote&, client::MatchFacts&) = nullptr;       // usual: the module's own path
  std::string (*closed_line)(Remote&, const std::string& path, int64_t bytes,
                             bool plain) = nullptr;  // usual: `record_stopped`
  // The server settings page (net/remote_sheet.hpp): the sheet our server sent this end, null when
  // the server is not ours (usual: the one a module's server offered as it entered), and the info
  // a stock server's settings are read from, null when this end has none (usual: not this way,
  // the server's listings asked instead).
  ge::server::SettingsSheet* (*own_sheet)(Remote&) = nullptr;
  const std::string* (*sheet_info)(const Remote&) = nullptr;
};

}  // namespace shooters_edge::net
