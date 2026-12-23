// THE TRIAL OF THE FEATURES THAT KEEP ORDER (order.hpp) on a dedicated server over the simulated
// network, for the tests and the `server-core` lab. Two sides, four players at most, one side at
// most one ahead, two lives a round, idle 8 s with a warning 3 s before, a talk debt of 3 s.
//
// Ana, Bo and Cy join and move about; Ana takes red and Bo is refused red (it would be two ahead)
// and takes blue. Cy asks nothing and does nothing: warned, then removed. Bo talks five lines at
// once and the last ones come back to him alone. Ana uses both her lives, leaves, and comes back in
// the same round to none; the next round gives them back. Dee, the last to join, plays; with four in
// the match a fifth would watch, which the caps' own test holds.
//
// ge:summary The order trial: idle warned and removed, talk refused, lives kept, a side refused
// ge:keywords server order trial idle talk-debt lives caps run_order_trial simulated-network
// ge:skill net
// ge:test tests/server_order_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "net/conditions.hpp"
#include "server/admin_trial.hpp"

namespace ge::server {

struct OrderTrialConfig {
  net::LinkConditions link;
  uint32_t seed = 1;
};

struct OrderTrial {
  bool ok = false;
  std::string error;
  std::vector<AdminLine> lines;  // what each player said and was told, in time order
  bool idle_warned = false, idle_removed = false, others_told = false;
  bool moving_kept = false;   // who moved was never warned
  int lines_through = 0;      // of the five Bo sent at once
  bool talk_told = false;     // he, and he alone, was told
  bool side_refused = false;  // Bo refused red, told, and taken on blue
  bool lives_kept = false;    // Ana back in the round with none
  bool lives_back = false;    // and with them again in the next
  int seated_end = 0;
  uint64_t digest = 0;
};

OrderTrial run_order_trial(const OrderTrialConfig& config);

}  // namespace ge::server
