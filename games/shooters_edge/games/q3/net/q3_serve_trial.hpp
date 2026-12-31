// A TRIAL OF QUAKE III ARENA SERVED: one `Q3Serve` on the simulated network with the rules'
// scripted hall for its level, and clients of both kinds (through the native link, and the
// classic way) that join, play and fight by what their snapshots show them: each turns to the
// nearest player it is sent and fires, or walks on with nobody in sight. One joins late, one
// leaves, and the server's console restarts the map once. They stand still for the last two
// seconds, so nothing compared is still on its way. Everything a client ends up holding
// is compared with the server's own: the numbered texts, its player's score.
//
// ge:summary A scripted Quake III Arena match served over the simulated network, with a report
// ge:keywords q3 serve trial match hall clients late-join leave map-restart frags digest
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_serve_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/q3/net/q3_net_client.hpp"

namespace shooters_edge::server {
struct Q3MapLevel;
}

namespace shooters_edge::net {

using Q3ServeLevel = server::Q3MapLevel;  // q3_serve_level.hpp

struct Q3ServeTrialOptions {
  std::string preset = "lan";
  std::string protocol = "hybrid";
  double seconds = 30;
  uint32_t seed = 1;
  int clients = 4;        // 2 to 6; every second one asks for the link
  double late_s = 4;      // when the last client starts to join (below 0: with the others)
  double leave_s = 22;    // when the second client leaves (below 0: never)
  double restart_s = 15;  // when the console restarts the map (below 0: never)
  // The level played (q3_serve_level.hpp); null: the rules' scripted hall.
  const Q3ServeLevel* level = nullptr;
};

struct Q3ServeTrialClient {
  std::string name;
  bool carried = false, active = false, left = false;
  double active_s = -1;
  uint64_t snapshots = 0, deltas = 0, thrown = 0, moves = 0;
  uint64_t entities_seen = 0;  // summed over its snapshots
  int most_entities = 0;
  int32_t score = 0, server_score = 0;  // as its last snapshot says, and as the rules hold
  int32_t deaths = 0;                   // times its own state turned dead
  int restarts_told = 0;
  int texts_differ = 0;  // numbered texts that differ from the server's at the end
  uint64_t commands = 0;
  uint64_t bytes_in = 0, bytes_out = 0;
};

struct Q3ServeTrialReport {
  bool ok = false;
  std::string error;
  std::vector<Q3ServeTrialClient> clients;
  uint64_t frames = 0, snapshots = 0, entities_sent = 0, kept_back = 0, restarts = 0;
  int32_t level_time = 0;
  int kills = 0, items = 0;  // lines of the rules' log
  int entities_linked = 0;   // at the end
  std::vector<std::string> asked;
  std::string fault;
  int faults = 0;
  // Sampled five times a second.
  std::vector<double> sample_s;
  std::vector<std::vector<double>> seen;   // per client: entities in its newest snapshot
  std::vector<std::vector<double>> score;  // per client: its score as it knows it
  std::vector<double> linked;              // entities the server has linked
  uint64_t digest = 0;
};

// A scripted client's move at its clock `now` (ms) by what its newest snapshot (come at
// `snapshot_ms`) shows: toward the nearest living player seen, firing; with nobody in sight a
// slow turn and a walk, `c` setting each client's own phase; `rest`: standing still.
Q3Command q3_scripted_move(const Q3ClientEnd& end, int c, int32_t now, int32_t snapshot_ms,
                           bool rest);

Q3ServeTrialReport run_q3_serve_trial(const Q3ServeTrialOptions& options);

}  // namespace shooters_edge::net
