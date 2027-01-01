// WHEN A SERVER STARTS AND WHEN ONE ENDS (docs/servers.md § Servers that start as they are
// needed), as one pure function over what is known of the servers now: no process, no socket, no
// clock of its own, so every rule is a test.
//
// A GAME THAT SLEEPS (`sleeps`) has no server while nobody wants one. One starts when somebody
// waits to join and no server has room, or for a moment when what it answers has to be learned
// (`learn`); any of them ends after `close_after_s` with nobody on it, or sooner
// when its place is wanted for somebody. No spare, no home.
//
// ANY OTHER has a HOME (slot 1), started first and never ended, so its port always answers, and at
// most one EMPTY SPARE beside the servers in use. The OPEN server, the one strangers are sent to,
// is the fullest one a newcomer can play on: friends who join one after the other land together,
// and servers empty out instead of thinning out.
//
//   START   a spare, once people have been on the open server kPeopleUs (or it has been full or in
//           a match that takes no one kFullUs) and no empty server is left. One at a time, kStartUs
//           apart for the whole machine, so nothing a stranger does starts many; a game with
//           no room left goes first and waits kFullStartUs.
//   END     an extra nobody is on, kept `close_after_s` while another empty one is there; at once
//           while the machine is over a limit. Never the home, never one with a person, a match, a
//           recording an operator started or someone watching its TV.
//   REFUSE  a start that would pass a limit: the most servers in all and of the game, the most
//           places for players in all and of the game, the most processor and the most memory. A
//           server counts with every place it offers, taken or not, since it may fill: ten duels
//           are not ten team games. Until one has been up its size is unknown and counts as one.
//           What a server will take is what this game's busy ones have taken (`ScaleCost`), and
//           every running server is counted at no less, so the ones already being played on keep
//           their room as they fill. `why` says which limit, in words for a log and a status page.
//
// Bots are nobody here: a server of bots alone is empty.
//
// ge:summary The rules that start, open and end a game's servers within the host's limits
// ge:keywords server scaling policy autoscale spare home open-server limits cpu memory admission
// ge:keywords max-players player-places seats total-players
// ge:keywords scale_plan start-rate close-after back-off drain
// ge:skill net
// ge:test tests/server_scale_policy_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ge::server {

constexpr int64_t kPeopleUs = 10'000'000;    // people this long on the open server want a spare
constexpr int64_t kFullUs = 2'000'000;       // a full one this long does
constexpr int64_t kStartUs = 10'000'000;     // between two starts of extras
constexpr int64_t kFullStartUs = 2'000'000;  // the same when a game has no room left anywhere
constexpr int64_t kWakeStartUs = 1'000'000;  // the same when somebody waits to join
constexpr int64_t kIdleUs = 5'000'000;       // empty this long, one gives way to somebody who waits
constexpr int64_t kStartingUs = 60'000'000;  // a server that has said nothing this long failed
constexpr int64_t kOverUs = 10'000'000;      // over a limit this long ends empty extras

// One server as it is known now. Times are the caller's clock; 0: not now.
struct ScaleServer {
  int slot = 0;
  bool ready = false;    // it has reported
  bool closing = false;  // asked to end
  int people = 0, seats = 0;
  int bots = 0;           // in seats people could have
  bool match = false;     // a match a newcomer cannot play in
  bool held = false;      // recorded by hand, or watched
  bool brief = false;     // started only to be asked, and it has been: ends at once when empty
  int64_t people_us = 0;  // since when people have been on it without a break
  int64_t full_us = 0;    // since when nobody more could play
  int64_t empty_us = 0;   // since when it has been empty
  double cpu = 0;         // cores used, averaged
  double memory_mb = 0;
};

// What one server of a game takes: an estimate until one has been played on.
struct ScaleCost {
  double idle_cpu = 0.02, busy_cpu = 0.10;  // cores
  double memory_mb = 150;
  int seats = 0;  // the places for players it offers (0: none has been up yet)
};

struct ScaleGameState {
  std::string id;
  int most = 0;          // its own limit (0: none but the host's)
  int most_players = 0;  // the same for its servers' places together
  ScaleCost cost;
  bool sleeps = false;               // no server while nobody wants one
  bool wanted = false;               // somebody waits to join
  bool learn = false;                // what its port answers is not known yet
  int64_t not_before_us = 0;         // a failed start waits (the caller's back-off)
  std::vector<ScaleServer> servers;  // running ones, any order
};

struct ScaleLimits {
  int most = 16;
  int most_players = 0;  // places for players, every server's together (0: no limit)
  double cpu = 1;        // cores
  double memory_mb = 1024;
  int64_t close_after_us = 300'000'000;
};

// The rules' own memory between two calls.
struct ScaleMemory {
  int64_t last_start_us = -1;
  int64_t over_us = 0;  // since when the machine has been over a limit (0: it is not)
};

struct ScaleAct {
  enum class Kind : uint8_t { start, close };
  Kind kind = Kind::start;
  int game = 0;  // index into the games
  int slot = 0;
};

struct ScalePlan {
  std::vector<ScaleAct> acts;
  std::vector<int> open;         // by game: the open server's slot (0: none ready)
  std::vector<std::string> why;  // by game: why no spare was started when one was wanted
  // By game that sleeps: why one started for a player now would be refused, "" when it would not.
  std::vector<std::string> refused;
};

// What to do now. `drain`: nothing starts and every empty server ends, the home too.
ScalePlan scale_plan(const std::vector<ScaleGameState>& games, const ScaleLimits& limits,
                     ScaleMemory& memory, bool drain, int64_t now_us);

// The places for players the servers of `g` offer together.
int scale_places(const ScaleGameState& g);
// Whether `why` (ScalePlan::refused) is the limit on places; `never`: one server is over it alone.
bool scale_no_places(const std::string& why, bool& never);

// Whether a newcomer can play on `s`.
bool scale_joinable(const ScaleServer& s);

}  // namespace ge::server
