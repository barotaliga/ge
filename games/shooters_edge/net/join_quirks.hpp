// The few places where one game's join of a server works unlike the others', held as one value in
// its network row (`NetModule::quirks`, net/net_module.hpp). The shared join (net/remote.cpp,
// net/match_record.cpp) asks it before taking its usual way; a row that leaves it at its defaults
// is joined the usual way. Quake's row (games/q1/net/q1_module.cpp) is today the only one that sets
// any.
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
#include <vector>

#include "net/address.hpp"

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
  bool weapon_model = true;       // `$cl_weaponmodel` names the held weapon's model

  // Hooks; null takes the usual way.
  const ge::hud::NetHistory* (*net_graph)(const Remote&) = nullptr;  // usual: the end's `net`
  bool (*net_icon)(const Remote&) = nullptr;                         // usual: never shown
  void (*each_frame)(Remote&, ge::console::Console&) = nullptr;      // joined or not, every frame
  std::string (*account_tag)(const Remote&) = nullptr;               // usual: none in its info
  bool (*phase)(const Remote&, std::string& status) = nullptr;       // usual: not said this way
  void (*facts)(const Remote&, client::MatchFacts&) = nullptr;       // usual: the module's own path
  std::string (*closed_line)(Remote&, const std::string& path, int64_t bytes,
                             bool plain) = nullptr;  // usual: `record_stopped`
  // The level kept for `record` (net/match_record.hpp) where the game's own recorder keeps it
  // (null answer or hook: in the file's `level`, which the end's `level_record` writes).
  std::vector<uint8_t>* (*level_kept)(Remote&) = nullptr;
  // A word typed for its server (net/remote_words.cpp): a lobby word taken its own way (true: done;
  // usual: sent as it is), and a word the console does not know (1: sent, 0: not its server's
  // word, so the window's own takes it; -1, and usual: sent as it is).
  bool (*lobby_word)(Remote&, const std::string& line) = nullptr;
  int (*rules_word)(Remote&, const std::string& line) = nullptr;
  // The server settings page (net/remote_sheet.hpp): the sheet our server sent this end, null when
  // the server is not ours (usual: the one a module's server offered as it entered), and the info
  // a stock server's settings are read from, null when this end has none (usual: not this way,
  // the server's listings asked instead).
  ge::server::SettingsSheet* (*own_sheet)(Remote&) = nullptr;
  const std::string* (*sheet_info)(const Remote&) = nullptr;

  // WATCHING A BROADCAST (`watch`, net/remote.cpp), by the window's game: opened into `r.watch`
  // and the demo it plays into (false with `error`: refused); its news taken into `r.demo` (false
  // once it refused or ended, `watch_why` saying why); whether it is past asking; closed. Null
  // `watch_open`: the game has no broadcasts to watch.
  bool (*watch_open)(Remote&, const ge::net::Address& to, const std::string& name,
                     const std::string& password, std::string& error) = nullptr;
  bool (*watch_take)(Remote&) = nullptr;
  std::string (*watch_why)(const Remote&) = nullptr;
  bool (*watch_live)(const Remote&) = nullptr;
  void (*watch_close)(Remote&) = nullptr;
};

}  // namespace shooters_edge::net
