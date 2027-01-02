// ONE PORT, BOTH KINDS OF CLIENT, MEASURED: a `Q3Host` (q3_host.hpp) on engine/net's simulated
// network under one condition preset and one `sv_protocol`, joined by clients of ours that ask
// for the native link and by clients that ask plainly, as a stock client does. What the host's
// test and the `se-q3-native` lab run. The game between them is a script: each player's state is
// moved by the moves the server ran for it and seen by the others, a numbered print goes to each
// client twice a second and a numbered line comes from each every 1.2 s.
//
// WHAT IS HELD (`faults`, 0 for a session that went as its mode says): a client the mode lets in
// is active at the end, inside the link exactly when it asked and the server offered; its
// numbered commands came once each and in order, both ways; a client the mode keeps out was
// refused in words and never held a slot.
//
// ge:summary One Quake III Arena host with native and classic clients on one port, measured
// ge:keywords q3 host trial native-protocol hybrid classic native-only one-port carried refused
// ge:keywords run_q3_host_trial se-q3-native bytes simulated-network preset
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_host_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace shooters_edge::net {

struct Q3HostTrialOptions {
  std::string preset = "lan";   // engine/net's conditions by name
  std::string protocol;         // sv_protocol's word ("" is hybrid)
  int native_clients = 2;       // ask for the link
  int classic_clients = 2;      // ask plainly
  int other_version = 0;        // of the native ones, how many ask with another version
  bool forget_numbers = false;  // the server knows none of the challenges its clients were given
  double seconds = 8;
  uint32_t seed = 1;
};

struct Q3HostTrialClient {
  bool asked_native = false;
  bool other_version = false;
  bool carried = false;  // its session travels inside the link at the end
  bool active = false;   // in the game at the end
  std::string refusal;   // the last words the server refused it with
  double active_s = -1;  // when it was first in the game
  uint64_t snapshots = 0, deltas = 0, thrown = 0, moves = 0;
  int32_t prints = 0;                    // the server's numbered commands taken
  int32_t says_heard = 0;                // its numbered lines the server took
  uint64_t bytes_out = 0, bytes_in = 0;  // on its socket, the node's own framing counted
};

struct Q3HostTrialReport {
  bool ok = false;  // the session ran (the options made sense)
  std::string error;
  std::vector<Q3HostTrialClient> clients;  // the native ones first
  uint64_t offers = 0, refused_classic = 0;
  int32_t commands_out_of_order = 0;  // must be 0
  int32_t faults = 0;                 // must be 0
  // The first native client's socket, a sample a 100 ms: bytes a second out and in.
  std::vector<double> sample_s, native_in_rate, classic_in_rate;
  uint64_t digest = 0;
};

Q3HostTrialReport run_q3_host_trial(const Q3HostTrialOptions& options);

}  // namespace shooters_edge::net
