// THE se-q3-forward LAB: Quake III Arena through our forwarders (engine/hops/forward). A dedicated
// server plays a match of three scripted players who each came another way: one straight, one of
// our clients through a chain of two forwarders it dialled (what `cl_proxyaddr` asks for), and
// one that speaks only the game's own protocol through a forwarder's fixed route, which is all a
// client that cannot dial needs. Did each get in and play, whose address did the server see,
// does the link under the session ride through the hops, and what does a hop cost in ping?
//
//   --basedir=<install> --map=<name>   one of the game's own maps out of the player's packs
//                                      instead of the fixture's hall
//
// ge:summary The se-q3-forward lab: Quake III Arena clients through a forwarder chain and a face
// ge:keywords lab q3 forward forwarder chain dial fixed-route cl_proxyaddr hop ping stock-client
// ge:skill net labs
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <vector>

#include "bsp/write.hpp"
#include "core/num_text.hpp"
#include "gen3/oob.hpp"
#include "hops/forward/fixed.hpp"
#include "hops/forward/forward.hpp"
#include "lab/chart.hpp"
#include "lab/lab.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "server/server.hpp"
#include "shooters_edge/games/q3/net/q3_dedicated.hpp"
#include "shooters_edge/games/q3/net/q3_host.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"

namespace {

namespace gl = ge::lab;
namespace cn = shooters_edge::net;
namespace gn = ge::net;
namespace gs = ge::server;
namespace fw = ge::forward;
namespace fs = std::filesystem;
using ge::core::num::to_fixed;

// The fixture's hall as a map of the game's family in a scratch install, a place to start for each.
bool write_install(const fs::path& root, std::string& error) {
  namespace br = ge::bsp;
  br::Fixture hall = br::sample_fixture();
  for (const char* at : {"256 192 64", "700 256 64", "256 400 64", "600 120 64"}) {
    br::Entity e;
    e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", at}};
    hall.entities.push_back(e);
  }
  std::vector<uint8_t> bytes;
  if (!br::write_bsp(hall, br::Family::v46, &bytes, &error)) return false;
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "baseq3" / "maps", ec);
  std::ofstream(root / "baseq3" / "maps" / "hall.bsp", std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
  return true;
}

void run(gl::Lab& lab) {
  std::string error;
  std::string root = lab.arg("basedir");
  std::string map = lab.arg("map");
  const double seconds = lab.arg_num("seconds");
  const double hop_ms = lab.arg_num("hop-ms");
  fs::path scratch;
  if (root.empty()) {
    scratch = fs::temp_directory_path() / "ge_lab_se_q3_forward";
    if (!write_install(scratch, error)) {
      lab.fail("se-q3-forward: the fixture's map was not written: " + error,
               "next: read kits/bsp/write.hpp's `write_bsp`; skill: bsp");
      return;
    }
    root = scratch.string();
    map = "hall";
  }

  gs::ServerConfig c;
  c.root = root;
  c.map = map;
  c.hostname = "The lab's";
  c.maxclients = 8;
  c.seed = uint32_t(lab.arg_num("seed"));
  gn::SimNetwork net = gn::make_sim_network(c.seed, {});
  const gn::Address at = gn::sim_address(0, cn::kPortQ3);
  gn::Transport port;
  gn::open_sim_transport(port, net, at);
  gs::Server server;
  const gs::ServerGame& game = cn::q3_dedicated_game();
  if (!gs::server_open(server, game, c, &port, nullptr, error) || server.state == nullptr) {
    lab.fail("se-q3-forward: the server did not open: " + error,
             "next: point --basedir at the folder that holds the game's base folder and name "
             "one of its maps in --map; skill: classic");
    return;
  }
  cn::Q3Serve& serve = cn::q3_dedicated_serve(server.state);
  game.console(server.state, "fraglimit 0");
  game.console(server.state, "timelimit 0");

  // The hops: a chain of two (the first may reach only the second, the second only the server)
  // and one with a fixed route to the server. Every path to and from a hop takes `hop-ms`.
  const gn::Address a_at = gn::sim_address(20, 30000), b_at = gn::sim_address(21, 30000),
                    f_at = gn::sim_address(22, 30000);
  gn::Transport a_port, b_port, f_port;
  gn::open_sim_transport(a_port, net, a_at);
  gn::open_sim_transport(b_port, net, b_at);
  gn::open_sim_transport(f_port, net, f_at);
  uint16_t next_up = 31000;
  const auto opener = [&net, &next_up](uint32_t node) {
    return [&net, &next_up, node](gn::Transport& t) {
      return gn::open_sim_transport(t, net, gn::sim_address(node, next_up++));
    };
  };
  fw::Forward first, second, fixed;
  fw::FixedFace face;
  fw::ForwardConfig fc;
  fc.name = "first";
  fc.allow = {b_at};
  fc.seed = 7;
  fw::forward_init(first, fc, a_port, opener(20));
  fc.name = "second";
  fc.allow = {at};
  fc.seed = 8;
  fw::forward_init(second, fc, b_port, opener(21));
  fc.name = "fixed";
  fc.seed = 9;
  fw::forward_init(fixed, fc, f_port, opener(22));
  face.to = at;
  fw::fixed_route_attach(fixed, face);
  gn::LinkConditions leg;
  leg.latency_ms = hop_ms;
  for (const auto& [from, to] :
       std::vector<std::pair<uint32_t, uint32_t>>{{2, 20}, {20, 21}, {21, 0}, {3, 22}, {22, 0}}) {
    gn::sim_set_path(net, from, to, leg);
    gn::sim_set_path(net, to, from, leg);
  }

  // The players: straight, through the chain it dials, through the fixed route as a client of
  // the game's own protocol only.
  struct Player {
    const char* how = "";
    std::unique_ptr<cn::Q3Join> join = std::make_unique<cn::Q3Join>();
    gn::Transport port;
    int32_t snapshot_ms = 0;
    int64_t active_us = -1;
    std::vector<double> t_s, ping, x, y;
  };
  std::vector<Player> players;
  for (const char* how : {"straight", "our client through two forwarders it dials",
                          "the game's own protocol through a fixed route"}) {
    players.emplace_back();
    players.back().how = how;
  }
  for (size_t i = 0; i < players.size(); i++) {
    Player& p = players[i];
    gn::open_sim_transport(p.port, net, gn::sim_address(uint32_t(i + 1), cn::kPortQ3));
    cn::Q3ClientConfig cc;
    cc.info = std::string("\\name\\Player") + char('A' + i) + "\\rate\\25000\\snaps\\20";
    cc.packs = serve.host.end.packs;
    const uint64_t seed = uint64_t{7} + uint64_t(i);
    if (i == 1) {
      const std::vector<gn::Address> hops = {a_at, b_at};
      cn::q3_join_start_through(*p.join, p.port, cc, hops, at, true, seed, server.now_us);
    } else {
      cn::q3_join_start(*p.join, p.port, cc, i == 2 ? f_at : at, i != 2, seed, server.now_us);
    }
  }

  const int64_t until = int64_t(seconds * 1e6);
  while (server.now_us < until) {
    gn::sim_advance(net, server.now_us);
    const int32_t now = int32_t(server.now_us / 1000);
    for (size_t i = 0; i < players.size(); i++) {
      Player& p = players[i];
      cn::Q3Join& j = *p.join;
      cn::q3_join_frame(j, server.now_us);
      for (const cn::Q3ClientEvent& e : j.end.events) {
        if (e.kind != cn::Q3ClientEvent::Kind::snapshot) continue;
        p.snapshot_ms = now;
        const cn::Q3Snapshot& s = j.end.stream.newest;
        p.t_s.push_back(double(server.now_us) / 1e6);
        p.ping.push_back(double(j.end.ping_ms));
        p.x.push_back(s.player.origin[0]);
        p.y.push_back(s.player.origin[1]);
      }
      j.end.events.clear();
      if (p.active_us < 0 && j.end.stage == cn::Q3ClientStage::active) p.active_us = server.now_us;
      if (j.end.stage >= cn::Q3ClientStage::primed)
        cn::q3_client_move(j.end, cn::q3_scripted_move(j.end, int(i), now, p.snapshot_ms, false),
                           now);
      cn::q3_join_flush(j, server.now_us);
    }
    fw::forward_update(first, server.now_us);
    fw::forward_update(second, server.now_us);
    fw::forward_update(fixed, server.now_us);
    gs::server_frame(server);
  }

  // What the server saw of each, and what each got.
  gl::LabTable table{"three ways into the same match",
                     {"player", "in the game after (s)", "snapshots", "moves sent",
                      "the server's ping at the end (ms)", "the address the server saw",
                      "inside the engine's link", "left the game"},
                     {}};
  bool all_in = true;
  std::vector<double> end_ping;
  for (size_t i = 0; i < players.size(); i++) {
    const Player& p = players[i];
    const cn::Q3ClientEnd& end = p.join->end;
    std::string seen = "not in";
    for (const cn::Q3ServerSlot& slot : serve.host.end.slots)
      if (slot.state >= cn::Q3SlotState::primed &&
          slot.name == std::string("Player") + char('A' + i))
        seen = gn::to_string(slot.address);
    const bool in = end.stage == cn::Q3ClientStage::active && p.t_s.size() > 20;
    all_in = all_in && in;
    // The mean of the last second's pings.
    double sum = 0;
    int n = 0;
    for (size_t k = p.ping.size(); k > 0 && n < 20; k--, n++) sum += p.ping[k - 1];
    end_ping.push_back(n > 0 ? sum / n : 0);
    table.rows.push_back({std::string("Player") + char('A' + i) + ": " + p.how,
                          p.active_us < 0 ? "never" : to_fixed(double(p.active_us) / 1e6, 2),
                          std::to_string(end.snapshots), std::to_string(end.moves_out),
                          to_fixed(end_ping.back(), 0), seen,
                          cn::q3_join_carried(*p.join) ? "yes" : "no", in ? "no" : "yes"});
    const std::string key = std::string(1, char('a' + i));
    lab.metric(key + ".snapshots", double(end.snapshots), "count");
    lab.metric(key + ".ping", end_ping.back(), "ms");
  }
  lab.table(table);
  gl::LabTable hops{"the hops", {"hop", "clients", "bytes in", "bytes out", "refused"}, {}};
  for (const fw::Forward* f : {&first, &second, &fixed})
    hops.rows.push_back({f->config.name, std::to_string(f->clients.size()),
                         std::to_string(f->stats.bytes_in), std::to_string(f->stats.bytes_out),
                         std::to_string(f->stats.refused)});
  hops.rows.push_back({"fixed: clients proven, answers held back", std::to_string(face.proven),
                       std::to_string(face.held_back), "", ""});
  lab.table(hops);
  const cn::Q3Join& chained = *players[1].join;
  lab.metric("route-dialled", chained.dial.state == fw::DialState::routed ? 1 : 0, "flag");
  lab.metric("chain-carried", cn::q3_join_carried(chained) ? 1 : 0, "flag");

  if (!all_in || !serve.fault.empty())
    lab.fail(
        "se-q3-forward: not every player got into the match and stayed (" +
            (chained.route_failed.empty() ? std::string("see the table") : chained.route_failed) +
            ")",
        "next: run make test T=shooters_edge_q3_forward, then read "
        "games/shooters_edge/games/q3/net/q3_host.cpp's `q3_join_frame`; skill: net");
  else if (chained.dial.state != fw::DialState::routed || !cn::q3_join_carried(chained))
    lab.fail(
        "se-q3-forward: the chained player's route or its link did not hold",
        "next: read engine/hops/forward/forward.hpp's dial and q3_host.cpp's tunnel; skill: net");
  else if (hop_ms > 0 &&
           (end_ping[1] < end_ping[0] + 3 * hop_ms || end_ping[2] < end_ping[0] + hop_ms))
    lab.fail(
        "se-q3-forward: a player behind hops has the ping of one who is not, so its "
        "datagrams did not go by the hops",
        "next: check the hops' datagram counts in the table; skill: net");

  if (!players[0].t_s.empty()) {
    const std::string sub = map + ", every leg to or from a hop " + to_fixed(hop_ms, 0) + " ms";
    gl::LineChart ping;
    ping.frame = {"THE SERVER'S PING FOR EACH WAY IN", sub, "seconds on the clock", "ping (ms)"};
    ping.spikes = false;
    gl::LineChart above;
    above.frame = {"EACH PLAYER'S WALK AS ITS OWN SNAPSHOTS TOLD IT", sub, "x (units)",
                   "y (units)"};
    above.frame.height = 720;
    above.points = true;
    above.spikes = false;
    for (size_t i = 0; i < players.size(); i++) {
      const Player& p = players[i];
      ping.traces.push_back({p.how, p.t_s, p.ping});
      above.traces.push_back({p.how, p.x, p.y});
    }
    lab.shot({"ping",
              ping.frame.title,
              "The ping the server works out for each player and sends in every snapshot. A "
              "forwarder copies datagrams and adds only its legs: three legs each way for the "
              "chain of two, two for the fixed route, against one straight.",
              "three flat bands, the chain's highest and the straight player's lowest, with no "
              "spikes where a hop held anything back",
              {{"map", map}}},
             gl::to_picture(gl::line_chart(ping).plot));
    lab.shot({"walks",
              above.frame.title,
              "Where each player's own snapshots put it, seen from above: all three play the "
              "same match, whichever way their datagrams went.",
              "three unbroken trails over the map's floors",
              {{"map", map}}},
             gl::to_picture(gl::line_chart(above).plot));
  }
  fw::forward_close(first);
  fw::forward_close(second);
  fw::forward_close(fixed);
  gs::server_close(server);
  if (!scratch.empty()) {
    std::error_code ec;
    fs::remove_all(scratch, ec);
  }
}

const gl::LabSpec kSpec{
    "se-q3-forward",
    gl::LabKind::sim,
    "game:shooters_edge",
    "games/shooters_edge/games/q3/net/q3_host (a Quake III Arena client through forwarders): a "
    "chain "
    "dialled before the game's handshake, and a fixed route for a client that cannot dial",
    "net",
    "Do Quake III Arena clients reach our server through a chain of two forwarders and through "
    "one forwarder's fixed route, and play as the one who came straight?",
    {
        {"seed", "1", "the server's and the network's seed"},
        {"seconds", "12", "the match's length"},
        {"hop-ms", "20", "the latency of every leg to or from a hop"},
        {"basedir", "", "an install whose packs hold --map (empty: the fixture's hall)"},
        {"map", "", "with --basedir: the map served"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
