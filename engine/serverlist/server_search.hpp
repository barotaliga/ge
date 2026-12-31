// A SEARCH THROUGH SERVERS, as a player types it: every word must be found, a part of a word is
// enough, and capitals, accents and a name's colours do not matter.
//
//   dm3 ktx                the words anywhere: name, map, map's title, mode, mod, players, teams,
//                          address
//   "red alert"  -bots     one text; what has it left out
//   player:nabbe           in that one place; also name: map: mod: mode: team: address: country:
//   friend:                a friend is on; friend:nab, that one
//   ping:<40  players:>0   figures, also bots: free: watchers: left: (minutes left), each with
//                          < > <= >= or as it stands
//   is:playing             also favourite recent empty full locked warmup watchable downloads bots
//   timelimit:20           any setting the servers send, by its name: its text or its figure
//   *version:"mvdsv 1"     (fraglimit:>20)
//
// A word half typed (`map:`, `ping:<`, a lone `-`) asks for nothing yet. A setting no server sends
// finds nothing, and `unknown_settings` names it for the page's state line.
//
// A SERVER IS READ ONCE into a `ServerCard` when it answers and searched as often as the player
// types: fifteen hundred in well under a millisecond a word (`labs browser`).
//
// ge:summary A player's search words matched against servers: players, maps, mods, settings
// ge:keywords server-search server-browser search words player map mod mode ping players free
// ge:keywords server-card favourite-mark full-mark friend server-settings any-key compare
// ge:keywords unknown-setting
// ge:skill net
// ge:test tests/serverlist_server_search_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/search_words.hpp"
#include "net/server_list.hpp"

namespace ge::serverlist {

// The places a word is looked for, in the order their text is kept.
enum ServerField : uint8_t {
  kServerName,
  kServerMap,
  kServerMapTitle,
  kServerMode,
  kServerMod,
  kServerPlayers,
  kServerTeams,
  kServerAddress,
  kServerCountry,
  kServerFieldCount,
  kServerSetting,  // not in the text: a word matched one of its settings
  kServerFigure,   // a figure or a mark
};

// What only the page knows of a server; `is:` asks for them.
inline constexpr uint32_t kMarkFavourite = 1, kMarkRecent = 2, kMarkWatchable = 4,
                          kMarkDownloads = 8;

// How a game's words are read: a decorated name as plain text, a map's title. Either may be null.
struct ServerWords {
  std::function<std::string(std::string_view)> plain;
  std::function<std::string(std::string_view)> map_title;
};

struct ServerCard {
  std::string text;  // each field's, ended by a zero byte; players and teams a line each
  std::array<uint32_t, kServerFieldCount> ends{};
  std::vector<int> players;                                   // each line's place in the roster
  std::vector<std::pair<std::string, std::string>> settings;  // plain letters
  int ping_ms = -1, people = 0, bots = 0, slots = 0, watchers = 0;
  int minutes_left = -1;  // -1: not said
  bool locked = false, warmup = false, playing = false;
};
ServerCard read_server_card(const net::ServerInfo& info, const net::Address& address, int ping_ms,
                            const ServerWords& how);

// One word read.
struct ServerTerm {
  enum class Kind : uint8_t { text, figure, mark, setting, friends };
  enum class Figure : uint8_t { ping, people, bots, free, watchers, left };
  enum class Mark : uint8_t {
    favourite,
    recent,
    empty,
    full,
    locked,
    warmup,
    playing,
    watchable,
    downloads,
    bots
  };
  Kind kind = Kind::text;
  bool leave_out = false;
  uint16_t fields = 0;  // text: where
  std::string text;     // text, friends, setting: what
  std::string setting;  // setting: which
  Figure figure = Figure::ping;
  Mark mark = Mark::favourite;
  bool compares = false;      // setting: against `low` to `high`, else as text
  int64_t low = 0, high = 0;  // both in it
};

// A line of words, read once for all the servers.
struct ServerQuestion {
  std::vector<ServerTerm> terms;
  bool empty() const { return terms.empty(); }
};
ServerQuestion read_server_question(std::string_view typed);

// The marks (kMark...) its words look at.
uint32_t marks_in(const ServerQuestion& asked);

struct ServerMatch {
  bool found = false;
  uint16_t fields = 0;  // where: a bit per ServerField
  int player = -1;      // the first player a word found, in the roster
  bool in(ServerField f) const { return (fields >> f & 1) != 0; }
};
// `marks`: the server's kMark values together. `friends`: plain letters whole.
ServerMatch match_server(const ServerQuestion& asked, const ServerCard& card, uint32_t marks,
                         std::span<const std::string> friends);
// The first friend on the server, in the roster; -1 none.
int friend_on(const ServerCard& card, std::span<const std::string> friends);

// The settings the question names that no card sends, as typed.
std::vector<std::string> unknown_settings(const ServerQuestion& asked,
                                          std::span<const ServerCard* const> cards);

}  // namespace ge::serverlist
