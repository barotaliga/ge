// games/shooters_edge/games/q2/net/q2_remote.hpp: the window's join of a Quake II server, joined
// again from the same window (`reconnect`, or `connect` once more), as a player or a spectator.
//
// ge:summary Test: a Quake II server joined again from the same window
// ge:keywords test q2 reconnect rejoin remote-start spectator join
// ge:skill net shooter testing

#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge_q2_rig.hpp"

namespace {

namespace gn = ge::net;
namespace cn = shooters_edge::net;
using q2_rig::rig;

// `reconnect` (or `connect` again) from the same window: the last server's level, and the
// disconnect that ended it, do not carry into the new join and drop it as it signs on.
TEST(joining_again_from_the_same_window_is_not_ended_by_the_last_join) {
  auto r = rig({});
  std::vector<std::string> said;
  const auto steps = [&](cn::Remote& remote, int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      cn::remote_step(remote, 0.0131, said);
      cn::q2_net_frame(r->server, r->now);
    }
  };
  const auto read = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  gn::Transport t1;
  gn::open_sim_transport(t1, r->net, gn::sim_address(9, 27902));
  cn::Remote first;
  first.game = [] { return cn::net_module("q2"); };
  first.read_file = read;
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(first, t1, gn::sim_address(0, cn::kPortQ2), cfg);
  steps(first, 150);
  CHECK_MSG(cn::q2_remote(first).end->stage == cn::ClientStage::active,
            cn::q2_remote(first).end->refused);
  cn::remote_disconnect(first);
  gn::Transport t2;
  gn::open_sim_transport(t2, r->net, gn::sim_address(9, 27903));
  cn::Remote& again = first;  // the window's one Remote, joined again (`reconnect`)
  cfg.spectator = true;       // as a watcher this time
  cn::remote_start(again, t2, gn::sim_address(0, cn::kPortQ2), cfg);
  steps(again, 300);
  CHECK_MSG(cn::q2_remote(again).end != nullptr &&
                cn::q2_remote(again).end->stage == cn::ClientStage::active,
            cn::q2_remote(again).end ? cn::q2_remote(again).end->refused : "gone");
  cn::remote_disconnect(again);
}

}  // namespace
