// ONE MEASURED QUAKE III ARENA SESSION: our server end (q3_net_server.hpp) and scripted client
// ends (q3_net_client.hpp) on engine/net's simulated network under one condition preset. What
// the ends' tests and the `se-q3-net` lab run. The game between them is a script, there to put
// every part of the protocol to work and to know what each end must hold:
//
//   a world of entities on circles, one in four moving, each coming into and out of each
//   client's view by turns
//   each player moved by the moves the server ran for it, and seen by the others
//   a numbered `print` to each client twice a second; a numbered `say` from each client
//   a config string for each player in; one long enough to go in pieces
//   a new level part way (every client is sent the new game state)
//   one client leaving and coming back; one client dropped by the server
//
// WHAT IS HELD, each a count that must end at 0 (`faults`): every snapshot a client could use
// equals, field for field, what the server built for that message; numbered commands arrive
// once each, in order, both ways; at the end every client still in holds the server's config
// strings and is active.
//
// THE DIGEST folds every client's counts, its strings and its newest snapshot, and the
// network's own counts: a session replays to the bit from its options.
//
// ge:summary One Quake III Arena session over the simulated network, measured and checked
// ge:keywords q3 trial session simulated-network preset loss snapshot-equal commands-in-order
// ge:keywords level-change reconnect kick digest run_q3_trial se-q3-net
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_net_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace shooters_edge::net {

struct Q3TrialOptions {
  std::string preset = "lan";  // engine/net's conditions by name
  int clients = 4;             // 1 to 8
  double seconds = 12;
  uint32_t seed = 1;
  int entities = 48;   // the world's
  bool events = true;  // the new level, the client that leaves and returns, the one dropped
  int packet_repeats = 1;
};

// One client's session, its connections added together.
struct Q3TrialClient {
  std::string stage;         // at the end
  bool should_be_in = true;  // false for the one the server dropped
  double connected_s = -1;   // the session's clock at its first channel, its first game state,
  double primed_s = -1;      // and its first snapshot in the game
  double active_s = -1;
  int64_t game_states = 0, snapshots = 0, deltas = 0, thrown = 0;
  int64_t messages_out = 0, moves_made = 0, moves_out = 0, moves_run = 0;  // out: repeats counted
  int64_t prints = 0, says = 0;            // numbered commands that arrived, each way
  int64_t print_sends = 0, say_sends = 0;  // commands written into messages, repeats counted
  int64_t bytes_in = 0, bytes_out = 0;
  int64_t refusals = 0;
};

struct Q3TrialReport {
  bool ok = false;    // the session ran and `faults` is 0
  std::string error;  // the first fault, in words
  std::string preset;
  double seconds = 0;
  std::vector<Q3TrialClient> clients;
  int64_t faults = 0;
  int64_t snapshots_checked = 0, snapshots_unequal = 0;
  int64_t commands_out_of_order = 0, strings_unequal = 0, not_active = 0;
  int64_t game_states_sent = 0, challenges = 0, connects = 0, strangers = 0;
  int64_t net_sent = 0, net_lost = 0, net_duplicated = 0;
  uint64_t digest = 0;
  // The first client's link along the session's clock: the bytes of each usable snapshot's
  // message, its channel headers in (whole and delta apart); and every client's stage whenever
  // it changed.
  std::vector<double> whole_s, whole_bytes, delta_s, delta_bytes;
  struct StageChange {
    double s = 0;
    int client = 0;
    int stage = 0;  // Q3ClientStage's number
  };
  std::vector<StageChange> stages;
  // The script's own moments on the same clock (the long string, the new level, ...).
  struct Moment {
    double s = 0;
    std::string what;
  };
  std::vector<Moment> moments;
};

Q3TrialReport run_q3_trial(const Q3TrialOptions& options);

}  // namespace shooters_edge::net
