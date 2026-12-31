// games/shooters_edge/games/q2/net: the window's prediction on a server of Quake II. It predicts
// its own moves, runs the other players forward on our server and on a stock one, keeps a turning
// runner closer with the moves between frames, and sends a stock client no other players' moves.
//
// ge:summary Test: the window's prediction on a Quake II server: its own moves, the other players
// ge:summary run on
// ge:keywords test q2 predict prediction other-players run-forward moves-between-frames
// ge:keywords stock-server
// ge:skill net shooter testing

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <vector>
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/cvar.hpp"
#include "hops/forward/forward.hpp"
#include "net/conditions.hpp"
#include "net/rendezvous.hpp"
#include "net/sim_network.hpp"
#include "net/tunnel.hpp"
#include "shooters_edge/classic/content/downloads.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/listen/listen_record.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/games/q1/net/qw_wire.hpp"
#include "shooters_edge/games/q2/client/q2_record.hpp"
#include "shooters_edge/games/q2/net/q2_admin.hpp"
#include "shooters_edge/games/q2/net/q2_browse.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_wire.hpp"
#include "shooters_edge/net/match_record.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge_q2_rig.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/partial.hpp"
#include "vfs/search.hpp"
#include "vfs/unpack.hpp"

namespace {
namespace sh = ge::shooter;
namespace gn = ge::net;
namespace sv = shooters_edge::server;
namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
using q2_rig::box;
using q2_rig::entity;
using q2_rig::hall;
using q2_rig::join;
using q2_rig::Rig;
using q2_rig::rig;
using q2_rig::run;

sh::MoveCmd forward(int /*tick*/) {
  sh::MoveCmd m;
  m.forward = 300;
  return m;
}
}  // namespace

TEST(the_window_predicts_its_moves_on_a_server_of_the_q2) {
  auto r = rig({}, "broadband");
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::vector<std::string> said;
  float most_correction = 0, highest = -1e9f;
  int predicted = 0, most_replayed = 0;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      if (cn::remote_step(remote, 0.0131, said) == cn::RemoteStep::new_level)
        cn::remote_world(remote, nullptr, r->map.get());  // as the window does, the level loaded
      cn::q2_net_frame(r->server, r->now);
      const cn::Q2Predict& p = cn::q2_remote(remote).ahead;
      if (!p.predicted) continue;
      predicted++;
      most_replayed = std::max(most_replayed, p.replayed);
      most_correction = std::max(most_correction, sh::length(p.smooth.correction));
      highest = std::max(highest, p.origin.z);
    }
  };
  steps(200);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  CHECK(predicted > 0);
  // Walking and jumping: the drawn place leads the server's by the moves in flight, and the
  // server's frames prove every prediction right (the same move, bit for bit): no correction.
  const sh::Vec3f start = cn::q2_remote(remote).ahead.origin;
  remote.hands.forward = 300;
  remote.hands.buttons = sh::kButtonJump;
  steps(150);
  remote.hands = {};
  steps(100);
  CHECK_MSG(most_replayed >= 2, std::to_string(most_replayed) + " moves ahead at most");
  CHECK_MSG(most_correction == 0, std::to_string(most_correction) + " units corrected");
  const sh::Vec3f moved = cn::q2_remote(remote).ahead.origin - start;
  CHECK_MSG(sh::length(moved) > 100, "walked " + std::to_string(sh::length(moved)));
  CHECK_MSG(highest > start.z + 20, "rose " + std::to_string(highest - start.z));  // it jumped
  // Standing still, the prediction is the server's place exactly.
  const cl::DemoState& st = remote.demo.state;
  const cl::Q2View& v = remote.demo.views[static_cast<size_t>(remote.demo.last_frame & 15)];
  CHECK(cn::q2_remote(remote).ahead.origin.x == static_cast<float>(v.origin[0]) * 0.125f);
  CHECK(cn::q2_remote(remote).ahead.origin.y == static_cast<float>(v.origin[1]) * 0.125f);
  CHECK(cn::q2_remote(remote).ahead.origin.z == static_cast<float>(v.origin[2]) * 0.125f);
  CHECK(st.eye.z > cn::q2_remote(remote).ahead.origin.z);
  // cl_showmiss: none so far; a base knocked 10 units aside is a miss the next frame shows and the
  // window prints, once.
  CHECK(cn::q2_remote(remote).ahead.misses == 0);
  std::vector<std::string> printed;
  remote.trace.print = [&printed](const std::string& line) { printed.push_back(line); };
  cn::q2_remote(remote).ahead.show_misses = true;
  cn::q2_remote(remote).ahead.base.origin[0] =
      static_cast<int16_t>(cn::q2_remote(remote).ahead.base.origin[0] + 80);
  steps(20);
  CHECK_MSG(cn::q2_remote(remote).ahead.misses == 1,
            std::to_string(cn::q2_remote(remote).ahead.misses) + " misses");
  CHECK_MSG(printed.size() == 1 && printed[0].rfind("prediction miss on ", 0) == 0 &&
                printed[0].substr(printed[0].size() - 4) == ": 10",
            printed.empty() ? "nothing printed" : printed[0]);
  remote.trace.print = nullptr;
  // cl_predict_crouch 2: a duck lowers the eye the frame it goes down, ahead of the server's
  // frames, which catch up; 0: the eye stays the server's.
  const auto crouch = [&](int mode) {
    cn::q2_remote(remote).ahead.crouch = mode;
    remote.hands.up = -400;
    float lowest = 0;
    for (int i = 0; i < 40; i++) {
      steps(1);
      lowest = std::min(lowest, cn::q2_remote(remote).ahead.eye_shift);
    }
    const float last = cn::q2_remote(remote).ahead.eye_shift;
    remote.hands = {};
    steps(40);
    return std::pair{lowest, last};
  };
  const auto [ducked, caught_up] = crouch(2);
  CHECK_MSG(ducked == ge::classic::kSqViewDucked - ge::classic::kSqViewStand,
            "the eye moved " + std::to_string(ducked));
  CHECK_MSG(caught_up == 0, std::to_string(caught_up) + " once the server ducked too");
  CHECK(crouch(0).first == 0);
  // cl_predict 0: the server's place drawn.
  remote.predict = false;
  steps(5);
  CHECK(!cn::q2_remote(remote).ahead.predicted && !remote.predicted);
}

TEST(the_window_runs_the_other_players_forward_on_our_server_of_the_q2) {
  auto r = rig({}, "broadband");
  bool go = false;
  cn::Q2ClientConfig bob;
  bob.name = "bob";
  bob.brain = [&go](int) {
    sh::MoveCmd m;
    m.forward = go ? 300 : 0;
    return m;
  };
  join(*r, bob);
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::vector<std::string> said;
  const sv::Q2Server* game = sv::q2_of(r->rules);
  // Each step: how far the drawn bob is from where the server has him now.
  double off = 0;
  int drawn = 0, most_others = 0;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      for (auto& c : r->clients) cn::q2_client_tick(*c, r->now);
      if (cn::remote_step(remote, 0.013, said) == cn::RemoteStep::new_level)
        cn::remote_world(remote, nullptr, r->map.get());
      cn::q2_net_frame(r->server, r->now);
      most_others = std::max(most_others, remote.others);
      const cl::DemoState& st = remote.demo.state;
      for (int k = 0; k < sh::kMaxClients; k++) {
        if (r->server.clients[k].name != "bob" || static_cast<size_t>(k) >= st.players.size() ||
            !st.players[static_cast<size_t>(k)].present)
          continue;
        const ge::classic::Q2State& m = game->players[k].move;
        const sh::Vec3f at{static_cast<float>(m.origin[0]) * 0.125f,
                           static_cast<float>(m.origin[1]) * 0.125f,
                           static_cast<float>(m.origin[2]) * 0.125f};
        off += sh::length(st.players[static_cast<size_t>(k)].origin - at);
        drawn++;
      }
    }
  };
  steps(200);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  CHECK(cn::q2_remote(remote).end->moves_read >
        0);  // our server sends the moves to a client that asks
  go = true;
  steps(30);  // up to speed
  off = 0;
  drawn = 0;
  steps(70);
  const double ahead = off / std::max(drawn, 1);
  CHECK_MSG(most_others >= 1, "no other player run forward");
  // cl_predict_players 0: drawn between the frames, a frame and a round trip behind.
  remote.predict_players = false;
  off = 0;
  drawn = 0;
  steps(70);
  const double behind = off / std::max(drawn, 1);
  CHECK(remote.others == 0);
  CHECK_MSG(drawn > 0 && ahead * 2 < behind, "run forward " + std::to_string(ahead) +
                                                 " units off, between frames " +
                                                 std::to_string(behind));
}

// How far, on average, the window draws a runner circling at full speed from where the server
// has him at each step, with the moves between the frames (`between`) or at the frames only.
double circling_off(bool between, int* moves_read) {
  cn::Q2NetConfig sc;
  sc.moves_between = between;
  auto r = rig(sc, "broadband");
  bool go = false;
  cn::Q2ClientConfig bob;
  bob.name = "bob";
  bob.brain = [&go](int tick) {
    sh::MoveCmd m;
    m.forward = go ? 300 : 0;
    m.angles.y = static_cast<float>((tick * 3) % 360);  // a full turn in about 1.6 s
    return m;
  };
  join(*r, bob);
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::vector<std::string> said;
  const sv::Q2Server* game = sv::q2_of(r->rules);
  double off = 0;
  int drawn = 0;
  const auto steps = [&](int n, bool count) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      for (auto& c : r->clients) cn::q2_client_tick(*c, r->now);
      if (cn::remote_step(remote, 0.013, said) == cn::RemoteStep::new_level)
        cn::remote_world(remote, nullptr, r->map.get());
      cn::q2_net_frame(r->server, r->now);
      const cl::DemoState& st = remote.demo.state;
      for (int k = 0; count && k < sh::kMaxClients; k++) {
        if (r->server.clients[k].name != "bob" || static_cast<size_t>(k) >= st.players.size() ||
            !st.players[static_cast<size_t>(k)].present)
          continue;
        const ge::classic::Q2State& m = game->players[k].move;
        const sh::Vec3f at{static_cast<float>(m.origin[0]) * 0.125f,
                           static_cast<float>(m.origin[1]) * 0.125f,
                           static_cast<float>(m.origin[2]) * 0.125f};
        off += sh::length(st.players[static_cast<size_t>(k)].origin - at);
        drawn++;
      }
    }
  };
  steps(200, false);
  go = true;
  steps(30, false);
  steps(150, true);
  *moves_read = static_cast<int>(cn::q2_remote(remote).end->moves_read);
  CHECK(drawn > 0);
  return off / std::max(drawn, 1);
}

TEST(the_moves_between_frames_keep_a_turning_runner_closer) {
  int at_frames = 0, between = 0;
  const double frames_off = circling_off(false, &at_frames);
  const double between_off = circling_off(true, &between);
  CHECK_MSG(between > at_frames * 2,
            std::to_string(between) + " moves messages against " + std::to_string(at_frames));
  CHECK_MSG(between_off < frames_off, "between frames " + std::to_string(between_off) +
                                          " units off, at frames only " +
                                          std::to_string(frames_off));
}

TEST(a_stock_server_s_players_run_on_from_its_frames) {
  auto r = rig({}, "broadband");
  bool go = false;
  cn::Q2ClientConfig bob;
  bob.name = "bob";
  bob.brain = [&go](int) {
    sh::MoveCmd m;
    m.forward = go ? 300 : 0;
    return m;
  };
  join(*r, bob);
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::vector<std::string> said;
  const sv::Q2Server* game = sv::q2_of(r->rules);
  double off = 0;
  int drawn = 0, most_others = 0;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      for (auto& c : r->clients) cn::q2_client_tick(*c, r->now);
      if (cn::remote_step(remote, 0.013, said) == cn::RemoteStep::new_level)
        cn::remote_world(remote, nullptr, r->map.get());
      for (cn::Q2NetClient& c : r->server.clients)
        if (c.name == "eve") c.told_moves = false;  // as a stock server: no moves sent
      cn::q2_net_frame(r->server, r->now);
      most_others = std::max(most_others, remote.others);
      const cl::DemoState& st = remote.demo.state;
      for (int k = 0; k < sh::kMaxClients; k++) {
        if (r->server.clients[k].name != "bob" || static_cast<size_t>(k) >= st.players.size() ||
            !st.players[static_cast<size_t>(k)].present)
          continue;
        const ge::classic::Q2State& m = game->players[k].move;
        const sh::Vec3f at{static_cast<float>(m.origin[0]) * 0.125f,
                           static_cast<float>(m.origin[1]) * 0.125f,
                           static_cast<float>(m.origin[2]) * 0.125f};
        off += sh::length(st.players[static_cast<size_t>(k)].origin - at);
        drawn++;
      }
    }
  };
  steps(200);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  go = true;
  steps(30);
  off = 0;
  drawn = 0;
  steps(70);
  const double run_on = off / std::max(drawn, 1);
  CHECK(cn::q2_remote(remote).end->moves_read == 0);
  CHECK_MSG(most_others >= 1, "no other player run on");
  remote.predict_players = false;
  off = 0;
  drawn = 0;
  steps(70);
  const double between = off / std::max(drawn, 1);
  CHECK_MSG(
      drawn > 0 && run_on * 2 < between,
      "run on " + std::to_string(run_on) + " units off, between frames " + std::to_string(between));
}

TEST(a_stock_client_is_not_sent_the_other_players_moves) {
  auto r = rig({});
  cn::Q2ClientConfig a;
  a.name = "a";
  a.brain = forward;
  cn::Q2ClientConfig b = a;
  b.name = "b";
  b.ask_moves = true;
  cn::Q2ClientEnd& ca = join(*r, a);
  cn::Q2ClientEnd& cb = join(*r, b);
  run(*r, 200);
  CHECK(ca.stage == cn::ClientStage::active && cb.stage == cn::ClientStage::active);
  CHECK(ca.moves_read == 0 && ca.demo.other_moves.empty());
  CHECK(cb.moves_read > 0);
  CHECK(cb.demo.other_moves.size() == 1);
}

// The easy jump on a server of Quake II: the user info says `cl_speedjump 1`, our server tells
// the share (its pm_speedjump), and the hands strafe for forward and jump held, past the run's 300.
