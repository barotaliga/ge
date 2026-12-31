// THE VIEW THROUGH A TELEPORTER: a player who walks in at any pitch, his mouse moving all the
// while, comes out facing the exit with the mouse free at once, on Quake II's and Quake III Arena's
// rules, in the window's own game, for a client that hears of the turn a round trip later, and
// joined to a server that adds the turn itself. Looking straight down never turns the view by
// itself.
//
// ge:summary Test: a teleport's turn of the view: the mouse stays free, the pitch keeps its range
// ge:keywords test teleport view-turn stuck-view delta-angles turns-taken held-turn pitch-limit
// ge:keywords look-down mouse listen-server remote-hands spawn
// ge:skill shooter net testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q2/net/q2_net.hpp"
#include "shooters_edge/games/q2/net/q2_net_server.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "shooters_edge/net/module_listen.hpp"
#include "shooters_edge/net/remote.hpp"
#include "vfs/pak.hpp"

namespace {

namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace gn = ge::net;
namespace sv = shooters_edge::server;
namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;

// Degrees from `b` to `a`, within half a turn.
double from_to(double b, double a) { return std::remainder(a - b, 360.0); }

// A floor with a start looking along +x at a teleporter 200 in front; its exit, far off, looks +y.
std::vector<uint8_t> pad_hall() {
  br::BrushWorld w;
  w.models.resize(2);
  const auto box = [&](size_t m, float x0, float y0, float z0, float x1, float y1, float z1) {
    const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
    w.models[m].push_back(br::box_brush(lo, hi, sh::kSqSolid, "world/wall"));
  };
  box(0, -1024, -1024, -16, 1024, 1024, 0);
  box(1, 200, -64, 0, 232, 64, 96);
  const auto add = [&](std::vector<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    w.entities.push_back(e);
  };
  for (const char* kind : {"info_player_start", "info_player_deathmatch"})
    add({{"classname", kind}, {"origin", "0 0 26"}, {"angle", "5"}});
  add({{"classname", "trigger_teleport"}, {"model", "*1"}, {"target", "far"}});       // Quake III's
  add({{"classname", "misc_teleporter"}, {"origin", "216 0 0"}, {"target", "far"}});  // Quake II's
  add({{"classname", "misc_teleporter_dest"},
       {"origin", "-500 -500 26"},
       {"targetname", "far"},
       {"angle", "90"}});
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  return bytes;
}

std::shared_ptr<const br::Map> pad_map() {
  std::string error;
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(pad_hall(), map.get(), &error), error);
  return map;
}

sv::RulesRunner rules_of(const std::string& game) {
  sv::RulesRunner r;
  if (game == "q2") {
    sv::Q2ServerOptions opt;
    opt.clients_take_view = true;
    r = sv::q2_runner(sv::make_q2_server(opt));
    r.console("deathmatch 1");
  } else {
    sv::Q3ServerOptions opt;
    opt.clients_take_view = true;
    r = sv::q3_runner(sv::make_q3_server(opt));
  }
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = pad_map();
  std::string error;
  CHECK_MSG(r.start(map, error), error);
  r.connect(0, "one", false, false);
  return r;
}

sh::Vec3f view_of(const sv::RulesRunner& r) {
  if (sv::Q2Server* q2 = sv::q2_of(r)) return q2->players[0].view_angles;
  const float* v = sv::q3_of(r)->game.clients[0].ps.view_angles;
  return {v[0], v[1], v[2]};
}

// How the mouse moves in frame `i`: always turning left, up and down by turns.
sh::Vec3f mouse(int i) { return {i % 20 < 10 ? 0.9f : -0.9f, 0.7f, 0}; }

}  // namespace

// The window's own game: he walks in looking `pitch` down, the mouse moving every frame.
TEST(the_mouse_is_free_the_frame_after_a_teleport_in_the_windows_own_game) {
  std::string error;
  std::vector<uint8_t> pak;
  CHECK_MSG(ge::vfs::write_pak({{"maps/fixture.bsp", pad_hall()}}, &pak, &error), error);
  ge::quakec::Progs baseline;
  CHECK_MSG(cl::baseline_progs(baseline, error), error);
  for (const float pitch : {0.0f, 60.0f, 85.0f, -80.0f}) {
    const std::string where = "at pitch " + std::to_string(pitch);
    cl::SearchPath files;
    CHECK(cl::add_archive(files, "pak0.pak", pak, error));
    std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "fixture", error);
    CHECK_MSG(map != nullptr, error);
    cl::Listen l;
    CHECK_MSG(cl::listen_start(l, baseline, std::move(map), cn::game_listen_options("q2"), error),
              error);
    for (int i = 0; i < 40; i++) cl::listen_frame(l, {});
    l.view.x = pitch;
    sh::MoveCmd ahead;
    ahead.forward = 400;
    int turns = 0, since = 0;
    for (int i = 0; i < 200; i++) {
      const sh::Vec3f by = mouse(i);
      l.view.x = std::clamp(l.view.x + by.x, -87.0f, 87.0f);
      l.view.y += turns == 0 ? 0 : by.y;  // straight into it first
      const sh::Vec3f his = l.view;
      cl::listen_frame(l, turns == 0 ? ahead : sh::MoveCmd{});
      const double off = std::fabs(from_to(his.x, l.view.x)) + std::fabs(from_to(his.y, l.view.y));
      if (off > 0.02) {
        turns++;
        CHECK_MSG(
            std::fabs(l.view.x) < 0.1 && std::fabs(from_to(90, l.view.y)) < 0.1,
            where + ": turned to " + std::to_string(l.view.x) + " " + std::to_string(l.view.y));
      } else if (turns > 0) {
        since++;
      }
    }
    CHECK_MSG(turns == 1 && since > 60,
              where + ": the view was turned " + std::to_string(turns) + " times");
    // What the rules fire along is what he sees (Quake II holds the pitch level as he lands).
    const sh::Vec3f fires = view_of(*l.rules);
    CHECK_MSG(
        std::fabs(from_to(fires.y, l.view.y)) < 0.1 && std::fabs(from_to(fires.x, l.view.x)) < 0.1,
        where + ": fires along " + std::to_string(fires.x) + " " + std::to_string(fires.y));
  }
}

// Past the pitch a game's move allows nothing is stored up: back up at once, no turn of its own.
TEST(looking_straight_down_never_holds_the_view) {
  std::string error;
  std::vector<uint8_t> pak;
  CHECK_MSG(ge::vfs::write_pak({{"maps/fixture.bsp", pad_hall()}}, &pak, &error), error);
  ge::quakec::Progs baseline;
  CHECK_MSG(cl::baseline_progs(baseline, error), error);
  {
    cl::SearchPath files;
    CHECK(cl::add_archive(files, "pak0.pak", pak, error));
    std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, "fixture", error);
    cl::Listen l;
    CHECK_MSG(cl::listen_start(l, baseline, std::move(map), cn::game_listen_options("q2"), error),
              error);
    for (int i = 0; i < 40; i++) cl::listen_frame(l, {});
    for (const float way : {1.0f, -1.0f}) {
      for (int i = 0; i < 90; i++) {
        l.view.x = std::clamp(l.view.x + 3 * way, -89.0f, 89.0f);
        cl::listen_frame(l, {});
      }
      const float held = l.view.x;
      CHECK_MSG(held * way > 87, "held at " + std::to_string(held));
      l.view.x -= 5 * way;
      cl::listen_frame(l, {});
      CHECK(std::fabs(l.view.x - (held - 5 * way)) < 0.02);
      CHECK_MSG(std::fabs(view_of(*l.rules).x - l.view.x) < 0.1,
                "fires at pitch " + std::to_string(view_of(*l.rules).x));
    }
  }
}

// A client that hears of a turn some frames late (a QuakeWorld-protocol one): the moves he made
// before it go the way he now faces, those after it are the view he has, and neither turns again.
TEST(a_turn_told_late_is_added_until_the_client_has_taken_it) {
  for (const char* game : {"q2", "q3"})
    for (const size_t late : {0, 6}) {  // frames there and back
      sv::RulesRunner r = rules_of(game);
      const sv::RulesCommon::Turn& told = r->turns[0];
      std::deque<sv::RulesCommon::Turn> on_its_way(late);
      sh::Vec3f view;
      uint32_t taken = 0, seen = 0;
      int turns = 0, turned_at = 0;
      double worst = 0;
      for (int i = 0; i < 260; i++) {
        on_its_way.push_back(told);
        const sv::RulesCommon::Turn news = on_its_way.front();
        on_its_way.pop_front();
        if (news.count > taken) {
          taken = news.count;
          view = news.angles;
          turns++;
        }
        const sh::Vec3f by = mouse(i);
        if (i < 200) view.x += by.x;
        if (i == 200) view.x = 89;  // straight down, past what Quake III's move allows
        if (i == 230) view.x = 80;  // and back
        if (turns > 1) view.y += by.y;
        sh::Packet p;
        p.sequence = static_cast<uint32_t>(i) + 1;
        p.turns_taken = taken;
        p.cmds[2].msec = 13;
        p.cmds[2].angles = view;
        p.cmds[2].forward = turns == 1 ? 400 : 0;
        r.frame(&p, 1);
        if (told.count != seen) {  // turned in this frame
          seen = told.count;
          turned_at = i;  // Quake II's rules hold the pitch level for 20 moves from here
          continue;
        }
        const sh::Vec3f has = view_of(r);
        const float most = r->pitch_limit > 0 ? r->pitch_limit : 89;
        const float named = std::clamp(view.x, -most, most);
        if (taken == told.count)  // he has every turn: what he names is what he gets
          worst = std::max({worst, i - turned_at < 22 ? 0 : std::fabs(from_to(named, has.x)),
                            std::fabs(from_to(view.y, has.y))});
        else  // not yet: faces the exit (or the spawn's way) all the same
          worst = std::max(worst, std::fabs(from_to(told.angles.y, has.y)) - 0.01);
      }
      CHECK_MSG(turns == 2, std::string(game) + ": " + std::to_string(turns) + " turns told");
      CHECK_MSG(worst < 0.1, std::string(game) + ": off by " + std::to_string(worst));
    }
}

// Joined to a server that adds the turn itself: after a teleport walked into looking 80 down (or
// up) the mouse has its whole range, and the first movement shows.
TEST(the_mouse_keeps_its_range_joined_to_a_server_that_holds_the_turn) {
  sv::RulesRunner rules = sv::q2_runner(sv::make_q2_server({}));
  rules.console("deathmatch 1");
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = pad_map();
  std::string error;
  CHECK_MSG(rules.start(map, error), error);
  gn::LinkConditions link;
  CHECK(gn::conditions_preset("lan", link));
  gn::SimNetwork net = gn::make_sim_network(7, link);
  gn::Transport st, t;
  cn::Q2NetServer server;
  gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortQ2));
  CHECK_MSG(cn::q2_net_start(server, rules, st, {}, error), error);
  gn::open_sim_transport(t, net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  int64_t now = 0;
  std::vector<std::string> said;
  cl::ControlSettings feel;
  feel.m_pitch = 0.022f;
  feel.sensitivity = 1;
  const auto steps = [&](int n, double dy) {
    for (int i = 0; i < n; i++) {
      ge::input::InputState in;
      in.mouse.dy = dy;
      cn::remote_hands(remote, {}, in, feel, 0.013);
      now += 13000;
      gn::sim_advance(net, now);
      cn::remote_step(remote, 0.0131, said);
      cn::q2_net_frame(server, now);
    }
  };
  steps(150, 0);
  CHECK(cn::q2_remote(remote).end->stage == cn::ClientStage::active);
  sv::Q2Server& q2 = *sv::q2_of(rules);
  const float& seen = remote.demo.state.angles.x;
  for (const double way : {1.0, -1.0}) {
    steps(100, way * 80 / 0.022 / 100);
    CHECK_MSG(std::fabs(seen - 80 * way) < 1, std::to_string(seen));
    steps(20, 0);  // all of it sent
    const int16_t exit[3] = {0, 16384, 0};
    sv::turn_player(q2.players[0], exit);
    steps(20, 0);
    CHECK_MSG(std::fabs(from_to(0, seen)) < 1, "came out at pitch " + std::to_string(seen));
    for (const double side : {1.0, -1.0}) {  // as far as it goes, then the first count back
      steps(100, side * 3 / 0.022);
      CHECK_MSG(std::fabs(from_to(89 * side, seen)) < 0.1, "reached " + std::to_string(seen));
      steps(2, -side / 0.022);
      CHECK_MSG(std::fabs(from_to(87 * side, seen)) < 0.1, "came back to " + std::to_string(seen));
    }
    steps(1, -from_to(0, seen) / 0.022);
    steps(10, 0);
    CHECK_MSG(std::fabs(from_to(q2.players[0].view_angles.x, seen)) < 0.1, "fires elsewhere");
  }
}
