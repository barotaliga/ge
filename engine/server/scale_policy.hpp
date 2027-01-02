// WHEN A SERVER STARTS AND WHEN ONE ENDS (docs/servers.md § Servers that start as they are
// needed), as one pure function over what is known of the servers now: no process, no socket, no
// clock of its own, so every rule is a test.
//
// A game has a RANGE of ports, each its own server's (slot 1 on the first), and shows those in use
// and ONE EMPTY one, where a newcomer starts a game of his own: a server that runs with nobody on
// it, else the lowest port that has none. A server is IN USE with people on it, a match, a
// recording an operator started or a TV watched, and while somebody it was started for is on his
// way in.
//
//   START   the port somebody waits at, when no server holds it. A game that sleeps (`sleeps`)
//           has no others, but for a moment when what a port answers has to be learned (`learn`).
//           ANY OTHER keeps the empty one running too, so there is always one to walk into: its
//           first at once, the next kStartUs apart for the whole machine, so nothing a stranger
//           does starts many.
//   END     a server nobody is on, after `close_after_us`; sooner when its place is wanted for
//           somebody who waits, or while the machine is over a limit. Never one in use, and never
//           the empty one of a game that does not sleep.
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
// ge:summary The rules that start and end a game's servers, and which empty one is shown
// ge:keywords server scaling policy autoscale empty-server port-range slot limits cpu memory admission
// ge:keywords max-players player-places seats total-players
// ge:keywords scale_plan start-rate close-after back-off drain
// ge:skill net
// ge:test tests/server_scale_policy_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ge::server {

constexpr int64_t kStartUs = 10'000'000;     // between two starts of empty ones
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
  bool coming = false;    // started for somebody who has not come in yet
  int64_t people_us = 0;  // since when people have been on it without a break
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
  int ports = 1;                     // how many it has: slots 1 to this
  bool sleeps = false;               // no server while nobody wants one
  std::vector<int> wanted;           // the slots somebody waits to join
  int learn = 0;                     // the first slot whose answers are not known yet (0: none)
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
  std::vector<int> empty;        // by game: the slot of the empty one on show (0: none is left)
  std::vector<std::string> why;  // by game: why none was started when one was wanted
  // By game that sleeps: why one started for a player now would be refused, "" when it would not.
  std::vector<std::string> refused;
};

// What to do now. `drain`: nothing starts and every empty server ends.
ScalePlan scale_plan(const std::vector<ScaleGameState>& games, const ScaleLimits& limits,
                     ScaleMemory& memory, bool drain, int64_t now_us);

// The places for players the servers of `g` offer together.
int scale_places(const ScaleGameState& g);
// Whether `why` (ScalePlan::refused) is the limit on places; `never`: one server is over it alone.
bool scale_no_places(const std::string& why, bool& never);

// Whether `s` is in use: shown beside the empty one, and never ended.
bool scale_in_use(const ScaleServer& s);

}  // namespace ge::server
