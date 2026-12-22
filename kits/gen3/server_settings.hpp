// THE SETTINGS A SERVED MATCH'S OWNER KEEPS beside its rules': who may join and how fast (seats
// kept by a password, ping limits, rates, flood protection), the packs' checks and sending, how
// long a silent or a dropped client is kept, the masters told, the lines a match starts with.
// Every game on the technology has them under the same names; a game hands in its own defaults and
// the ones it has not (`ServerDefaults`), binds them once, and each pass puts them where the server
// end reads them.
//
// - `bind_server_settings` registers them on the server's console, written into a
//   `ServerSettings` that must stay where it is.
// - `server_settings_apply` copies what the end reads as it stands (`ServerConfig`): a setting
//   typed while the match runs holds from the next pass.
// - `setting_line` is a console line that names a setting: `name`, `name value`, `set name value`.
// - What only the server writes (whether a match runs, whether it stands under a menu, the map
//   file's checksum, the last error) is told with `server_state_told`.
//
// ge:summary A served match's own settings for any game: bound with its defaults, put to the end
// ge:keywords server-settings sv_pure sv_maxrate sv_minping sv_maxping sv_privateclients
// ge:keywords sv_privatepassword sv_floodprotect sv_zombietime sv_reconnectlimit sv_keywords
// ge:keywords sv_allowdownload sv_download_maxrate sv_padpackets sv_killserver sv_master1 sv_public
// ge:keywords sv_lanforcerate sv_mapstart sv_timeout sv_fps server-defaults setting_line
// ge:skill gen3 net console
// ge:test tests/gen3_server_settings_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "console/cvar.hpp"
#include "gen3/server_end.hpp"

namespace ge::gen3 {

inline constexpr size_t kServerMasters = 5;  // sv_master1 to sv_master5

// What a game's server starts from; the names and meanings are every game's.
struct ServerDefaults {
  int32_t fps = 20;           // the rules' frames a second
  bool pure = true;           // clients' packs are checked
  bool sends = false;         // a client is sent a pack it lacks
  int32_t timeout_s = 200;    // silence that drops a client
  int32_t download_rate = 0;  // a downloading client's own ceiling, bytes a second (0: none)
  std::array<std::string_view, kServerMasters> masters = {};
  // What the reference says of the masters' defaults, and the port a name without one means.
  std::string_view masters_note = "\"\": none (the default)";
  uint16_t master_port = 27950;
  // The settings above this game's server has not, by name: none of them is registered, and each
  // keeps the value it starts with.
  std::vector<std::string_view> without = {};
};

struct ServerSettings {
  int32_t fps = 20;                         // sv_fps, from the next map
  bool pure = true, sends = false;          // sv_pure (from the next map), sv_allowdownload
  int32_t max_rate = 0, download_rate = 0;  // sv_maxrate, sv_download_maxrate
  bool lan_unpaced = true;                  // sv_lanforcerate
  bool flood_protect = true;                // sv_floodprotect
  int32_t min_ping = 0, max_ping = 0;       // sv_minping, sv_maxping (ms)
  int32_t timeout_s = 200, zombie_s = 2, reconnect_s = 3;
  int32_t reserved = 0;           // sv_privateclients
  std::string reserved_password;  // sv_privatepassword
  std::string keywords;           // sv_keywords
  bool kill = false;              // sv_killserver: everyone is let go at the next pass
  // sv_mapstart: the lines run once a match a `map` line (or the server's start) began is up.
  std::string map_start;
  int32_t pad_packets = 0;                       // sv_padpackets
  bool show_packets = false, show_drop = false;  // showpackets, showdrop
  bool listed = true;                            // sv_public: the masters told it is up
  std::array<std::string, kServerMasters> masters;
};

// The settings registered on `cvars` and bound to `s`, which must outlive them where it is.
void bind_server_settings(ge::console::Cvars& cvars, ServerSettings& s, const ServerDefaults& from);

// What the end reads of `s` as it stands. `standing`: the match stands under a window's menu, so
// nobody's silence counts against them. The rest of `config` (its seats, the remote console's
// password, a single-player game's hiding) is the owner's.
void server_settings_apply(const ServerSettings& s, bool standing, ServerConfig& config);

// What only the server writes.
void server_state_told(ge::console::Cvars& cvars, bool running, std::string_view map_checksum);

// A line that names a setting of `cvars`, already cut in words: said when no value is given, set
// when one is, `set`, `seta` or `sets` in front or not. `set` with a name nobody registered makes a
// setting of the config's own, and a value of several words is one line (`set nextmap vstr d2`).
// False when it is no such line.
bool setting_line(ge::console::Cvars& cvars, const std::vector<std::string>& words,
                  std::vector<std::string>& said);

// Whether one of `names` waits for a map: a restart in place cannot take it up, so the map has to
// start again from its file.
bool waits_for_map(const ge::console::Cvars& cvars, std::initializer_list<std::string_view> names);

}  // namespace ge::gen3
