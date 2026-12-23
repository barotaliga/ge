// The trial of the features that keep order (order_trial.hpp).
//
// voice: agent (the trial's report, read by its lab and tests; docs/architecture.md § Player text).
//
// ge:summary The order trial defined: the script, the players' clients, the fold
// ge:keywords server order trial script fold
// ge:skill net
// ge:test tests/server_order_test.cpp
#include "server/order_trial.hpp"

#include <memory>

#include "core/num.hpp"
#include "net/sim_network.hpp"
#include "server/order.hpp"
#include "server/sample.hpp"

namespace ge::server {

namespace gn = ge::net;

namespace {

constexpr uint32_t kServerNode = 1, kFirstClient = 10;
constexpr uint16_t kClientPort = 40000;
constexpr int kRed = 0, kBlue = 1;

uint64_t fold(uint64_t h, const std::string& s) {
  for (const char c : s) h = (h ^ static_cast<uint8_t>(c)) * 1099511628211ull;
  return (h ^ s.size()) * 1099511628211ull;
}

struct Guest {
  std::string name;
  uint32_t node_id = 0;
  bool moves = false;
  gn::Transport t;
  gn::Node node;
  gn::SessionClient client;
};

struct Trial {
  OrderTrial out;
  gn::SimNetwork net;
  gn::Transport sock;
  Server server;
  Features features;
  OrderFeatures order;
  std::vector<std::unique_ptr<Guest>> guests;
  uint32_t seed = 1;
  double t = 0;

  void note(const std::string& who, const std::string& text, bool sent) {
    out.lines.push_back({t, who, text, sent});
  }
  // `name` joins from machine `node_id`, by a port not used before.
  void join(const std::string& name, uint32_t node_id, uint16_t port, bool moves) {
    auto g = std::make_unique<Guest>();
    g->name = name;
    g->node_id = node_id;
    g->moves = moves;
    gn::open_sim_transport(g->t, net, gn::sim_address(node_id, port));
    gn::NodeConfig nc;
    nc.protocol = server.game->protocol;
    nc.channels.count = 1;
    nc.channels.delivery[0] = gn::Delivery::reliable;
    nc.seed = uint64_t{seed} * 1000 + uint64_t{node_id} * 7 + port;
    gn::node_init(g->node, nc, g->t);
    gn::session_client_init(g->client, g->node, 0);
    gn::session_client_join(g->client, sock.local, name.c_str(), 0, server.now_us);
    note(name, "(joins)", true);
    guests.push_back(std::move(g));
  }
  Guest* guest(const std::string& name) {
    for (auto& g : guests)
      if (g->name == name) return g.get();
    return nullptr;
  }
  int seat(const std::string& name) { return feature_player(features, name); }

  void frame() {
    const int64_t now = server_next_us(server);
    gn::sim_advance(net, now);
    server_frame(server);
    t = static_cast<double>(now) / 1e6;
    for (auto& g : guests) {
      // The sample game takes no commands: a mover's keys are told as its endpoint would.
      if (const int s = seat(g->name); g->moves && s != gn::kNoPlayer)
        order_moved(order, features, s, 0, static_cast<int>(t * 2) % 2 == 0 ? 400 : -400, 0, 0);
      gn::node_update(g->node, now);
      gn::session_client_update(g->client, now);
      for (const gn::SessionEvent& e : g->client.events) hear(*g, e);
      gn::node_flush(g->node, now);
    }
  }
  void hear(const Guest& g, const gn::SessionEvent& e) {
    if (e.type == gn::SessionEventType::kicked) {
      note(g.name, "(removed)", false);
      if (g.name == "Cy") out.idle_removed = true;
      return;
    }
    if (e.type != gn::SessionEventType::print && e.type != gn::SessionEventType::chat) return;
    const std::string text(gn::session_text(g.client.event_bytes, e), e.size);
    if (e.type == gn::SessionEventType::chat) {
      if (g.name == "Ana") {
        out.lines_through++;
        note(g.name, "hears: " + text, false);
      }
      return;
    }
    note(g.name, text, false);
    if (text.find("will be dropped for idling") != std::string::npos) {
      if (g.name == "Cy") out.idle_warned = true;
      if (g.moves) out.moving_kept = false;
    }
    if (text == "Cy was dropped for idling.") out.others_told = true;
    if (text.rfind("You are talking too much.", 0) == 0) out.talk_told = g.name == "Bo";
  }
};

}  // namespace

OrderTrial run_order_trial(const OrderTrialConfig& tc) {
  const auto trial = std::make_unique<Trial>();
  Trial& r = *trial;
  r.seed = tc.seed;
  const ServerGame& game = sample_game();
  console::Console con(true);
  ServerConfig c;
  add_server_cvars(con.cvars(), c, game);
  r.order.sides = {"Red", "Blue"};
  r.features.list = order_features(r.order);
  features_attach(r.features, con);
  con.execute(
      "set sv_maxclients 8; set sv_idlekick_time \"8 3\"; set sv_talkdebt 3; set sv_lives 2; "
      "set sv_playcaps \"4 0 1\"",
      console::Source::local);
  c.offline = false;
  c.hostname = "Order Night";
  r.net = gn::make_sim_network(tc.seed, tc.link);
  gn::open_sim_transport(r.sock, r.net,
                         gn::sim_address(kServerNode, static_cast<uint16_t>(c.port)));
  r.server.features = &r.features;
  if (!server_open(r.server, game, c, &r.sock, nullptr, r.out.error)) return r.out;
  r.out.moving_kept = true;

  constexpr double kSeconds = 16;
  const auto frames = static_cast<int64_t>(core::num::round(kSeconds / r.server.frame_s));
  int step = 0;
  bool red_refused = false, spent = false;
  // THE SCRIPT: what happens once the server's clock is past each time.
  const auto due = [&](int n, double at) {
    if (step != n || r.t < at) return false;
    step++;
    return true;
  };
  for (int64_t n = 0; n < frames; n++) {
    r.frame();
    if (due(0, 0.5)) {
      r.join("Ana", kFirstClient, kClientPort, true);
      r.join("Bo", kFirstClient + 1, kClientPort, true);
      r.join("Cy", kFirstClient + 2, kClientPort, false);
    }
    if (due(1, 3)) {
      order_round(r.order);
      order_join_side(r.order, r.features, r.seat("Ana"), kRed);
      red_refused = !order_join_side(r.order, r.features, r.seat("Bo"), kRed);
      r.out.side_refused =
          red_refused && order_join_side(r.order, r.features, r.seat("Bo"), kBlue);
    }
    if (due(2, 4)) {
      for (int i = 1; i <= 5; i++) {
        const std::string line = "line " + std::to_string(i);
        gn::session_client_chat(r.guest("Bo")->client, gn::ChatScope::all, gn::kNoPlayer,
                                line.c_str(), line.size());
        r.note("Bo", line, true);
      }
    }
    if (due(3, 6)) {
      const int ana = r.seat("Ana");
      spent = order_spawn(r.order, r.features, ana) && order_spawn(r.order, r.features, ana) &&
              !order_spawn(r.order, r.features, ana);
    }
    if (due(4, 7)) {
      Guest& ana = *r.guest("Ana");
      gn::session_client_leave(ana.client, r.server.now_us);
      gn::node_flush(ana.node, r.server.now_us);
      r.note("Ana", "(leaves)", true);
    }
    if (due(5, 9)) {
      std::erase_if(r.guests, [](const auto& g) { return g->name == "Ana"; });
      r.join("Ana", kFirstClient, kClientPort + 1, true);
      r.join("Dee", kFirstClient + 3, kClientPort, true);
    }
    if (due(6, 13)) {
      const int ana = r.seat("Ana");
      const bool in = order_join_side(r.order, r.features, ana, kRed);
      r.out.lives_kept = spent && in && !order_spawn(r.order, r.features, ana);
      order_round(r.order);
      r.out.lives_back = order_spawn(r.order, r.features, ana);
    }
  }
  OrderTrial& out = r.out;
  out.seated_end = gn::session_player_count(r.server.session, false);
  uint64_t h = 1469598103934665603ull;
  for (const AdminLine& l : out.lines)
    h = fold(fold(fold(h, std::to_string(static_cast<int64_t>(l.at_s * 1e3))), l.player), l.text);
  out.digest = fold(h, std::to_string(out.seated_end));
  out.ok = out.idle_warned && out.idle_removed && out.others_told && out.moving_kept &&
           out.lines_through >= 3 && out.lines_through < 5 && out.talk_told && out.side_refused &&
           out.lives_kept && out.lives_back;
  server_close(r.server);
  gn::close_transport(r.sock);
  for (auto& g : r.guests) gn::close_transport(g->t);
  return out;
}

}  // namespace ge::server
