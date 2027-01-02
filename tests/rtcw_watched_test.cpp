// The controls of the player watched, Wolfenstein's side (games/rtcw/client/rtcw_watched.hpp): a
// command of his becomes the keys he pressed, a match's server tells one who follows him what he
// did and nobody else, and those commands carry his body where the server had it.
//
// ge:summary Tests of Wolfenstein's watched player: commands to keys, and told by a match's server
// ge:keywords rtcw watched-row own-keys sprint lean watch_commands follow spectator test
// ge:skill input shooter net
#include <cmath>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "shooters_edge/client/demos/watched_moments.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_watched.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_remote.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
namespace gi = ge::input;
namespace gn = ge::net;
namespace gr = ge::replay;
namespace sv = shooters_edge::server;

namespace {

const cl::WatchedRow& row() { return cl::kRtcwWatchedRow; }

constexpr uint16_t kPort = 27960;

// A command with the named buttons down, asking for `weapon`.
gr::PlayerCommand pressed(std::initializer_list<std::string_view> buttons, int weapon) {
  const gr::CommandLayout layout = row().layout();
  gr::PlayerCommand c;
  c.msec = 16;
  c.select = weapon;
  for (const std::string_view name : buttons) {
    bool known = false;
    for (size_t bit = 0; bit < 32; bit++) {
      gr::PlayerCommand one;
      one.buttons = 1u << bit;
      if (!cl::watched_button(one, layout, name)) continue;
      c.buttons |= one.buttons;
      known = true;
    }
    CHECK_MSG(known, std::string(name));
  }
  return c;
}

// A floor with a player's start and a watcher's place.
br::BrushWorld yard() {
  br::BrushWorld world;
  world.models.resize(1);
  const float lo[3] = {-1024, -1024, -16}, hi[3] = {1024, 1024, 0};
  world.models[0].push_back(br::box_brush(lo, hi));
  world.entities.push_back({{{"classname", "info_player_intermission"}, {"origin", "-256 0 128"}}});
  world.entities.push_back({{{"classname", "team_CTF_redplayer"}, {"origin", "-128 0 24"}}});
  return world;
}

// A match with a soldier in it and one who watches him.
struct Match {
  cl::LoadedMap level;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<cn::RtcwMpServe> serve = std::make_unique<cn::RtcwMpServe>();
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport port, sockets[2];
  std::unique_ptr<cn::Remote> soldier = std::make_unique<cn::Remote>();
  std::unique_ptr<cn::Remote> watcher = std::make_unique<cn::Remote>();
  cl::WatchedMoments moments;
  std::vector<gi::Watched> seen;
  int64_t now_us = 0;

  bool open(bool tells) {
    const gn::Address at = gn::sim_address(0, kPort);
    std::vector<uint8_t> bytes;
    std::string why;
    br::Map& map = level.bsp.map;
    CHECK_MSG(br::write_brush_world(yard(), &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
    tracer = std::make_unique<br::BrushTracer>(map);
    gn::open_sim_transport(port, net, at);
    cn::RtcwServeConfig c;
    c.host.server.max_clients = 4;
    c.host.protocol = "classic";
    c.rules.game_type = gc::kRtcwGameObjective;
    CHECK_MSG(cn::rtcw_serve_open(*serve, port, c, why), why);
    serve->tell_watched = tells;
    CHECK_MSG(cn::rtcw_serve_level(*serve, "yard", map.entity_text, sv::rtcw_brush_collide(*tracer),
                                   &map),
              serve->fault);
    uint32_t n = 0;
    for (cn::Remote* const r : {soldier.get(), watcher.get()}) {
      gn::open_sim_transport(sockets[n], net, gn::sim_address(n + 1, kPort));
      r->game = [] { return cn::net_module("rtcw"); };
      cn::JoinConfig cfg;
      cfg.name = n == 0 ? "Blazko" : "Eve";
      cfg.spectator = n == 1;
      cn::remote_start(*r, sockets[n++], at, cfg);
      CHECK(r->active);
    }
    return soldier->active && watcher->active;
  }
  void run(double seconds) {
    constexpr int64_t kFrameUs = 10'000;
    std::vector<std::string> said;
    for (const int64_t until = now_us + int64_t(seconds * 1e6); now_us < until;) {
      now_us += kFrameUs;
      gn::sim_advance(net, now_us);
      serve->serve_frame(now_us);
      for (cn::Remote* const r : {soldier.get(), watcher.get()}) {
        const cn::RemoteStep step = cn::remote_step(*r, double(kFrameUs) * 1e-6, said);
        if (step == cn::RemoteStep::new_level)
          cn::net_module("rtcw")->remote_world(*r, &level.bsp.map);
        r->demo.state.started.clear();
      }
      moments.source("server", &row(), &level);
      moments.frame(watcher->demo, watcher->demo.state.time);
      for (gi::Watched& w : moments.take()) seen.push_back(std::move(w));
    }
  }
};

// The soldier joins the Axis and runs about while the other watches him.
void watch_him(Match& m) {
  const cn::NetModule& net = *cn::net_module("rtcw");
  m.run(3);
  net.remote_command(*m.soldier, "team r 0 3 0 0");
  m.run(1.5);
  CHECK(m.serve->rules.seats[0].team == sv::kRtcwTeamAxis);
  net.remote_command(*m.watcher, "follow 0");
  m.run(1);
  m.seen.clear();
  m.soldier->hands.forward = 320;
  m.run(1);
  m.soldier->hands.side = 320;
  m.soldier->hands.buttons = 2;
  m.run(1);
  m.soldier->hands.forward = m.soldier->hands.side = 0;
  m.soldier->hands.buttons = 0;
  m.run(0.5);
}

}  // namespace

TEST(wolfensteins_commands_become_the_keys_a_player_presses) {
  int chosen = -1;
  const gr::CommandLayout layout = row().layout();
  const auto keys = [&](std::initializer_list<std::string_view> buttons, int weapon) {
    return row().command(pressed(buttons, weapon), layout, chosen).also;
  };
  gr::PlayerCommand runs = pressed({"attack", "activate"}, 3);
  runs.move[0] = 127, runs.move[1] = -127, runs.move[2] = 127;
  const gi::WatchedCommand c = row().command(runs, layout, chosen);
  CHECK(c.forward == 1 && c.side == -1 && c.also.empty());
  CHECK(c.held == (gi::kWatchAttack | gi::kWatchUse | gi::kWatchJump));

  // One key of this game's own goes by itself: given again with each command he holds it in.
  CHECK(keys({"lean_left"}, 3) == "+leanleft" && keys({"lean_left"}, 3) == "+leanleft");
  CHECK(keys({}, 3).empty());
  CHECK(keys({}, 5) == "weapon 5" && keys({}, 5).empty());
  // Two together are pressed once and let go as he lets them go.
  const std::string both = keys({"sprint", "reload"}, 5);
  CHECK_MSG(both == "-kick; +sprint; +reload", both);
  CHECK(keys({"sprint", "reload"}, 5).empty());
  const std::string one = keys({"sprint"}, 5);
  CHECK_MSG(one == "-reload", one);
  const std::string none = keys({}, 3);
  CHECK_MSG(none == "weapon 3; -sprint", none);
}

TEST(wolfensteins_things_of_a_map_go_by_their_names) {
  CHECK(!row().item("weapon_mp40", 0).empty() && !row().item("item_health", 0).empty());
  CHECK(row().item("info_player_start", 0).empty());
}

TEST(a_matchs_watcher_is_told_what_the_soldier_he_follows_did) {
  auto m = std::make_unique<Match>();
  if (!m->open(true)) return;
  watch_him(*m);
  CHECK(m->soldier->demo.state.watched.count == 0);  // a player is told nothing
  size_t told = 0, ran = 0, jumped = 0;
  int lost = 0;
  for (const gi::Watched& w : m->seen) {
    CHECK(w.player == 0 && w.refused.empty());
    lost += w.lost;
    for (const gi::WatchedCommand& c : w.commands) {
      told++;
      ran += c.forward > 0 ? 1 : 0;
      jumped += (c.held & gi::kWatchJump) != 0 ? 1 : 0;
    }
  }
  CHECK_MSG(told > 150 && ran > 100 && jumped > 40, std::to_string(told) + " told, " +
                                                        std::to_string(ran) + " forward, " +
                                                        std::to_string(jumped) + " in the air");
  CHECK(lost == 0);

  // His commands, run from where he was seen at first, bring him where he was seen at last.
  const auto move = row().move(m->level, m->watcher->demo);
  CHECK(move != nullptr);
  if (move == nullptr || m->seen.size() < 2) return;
  const gi::Watched& first = m->seen.front();
  gi::FitBody body;
  body.place = first.place, body.on_ground = first.on_ground, body.own = first.own;
  for (size_t i = 1; i < m->seen.size(); i++)
    for (const gi::WatchedCommand& c : m->seen[i].commands) body = move->run(body, c);
  const gi::ControlsPlace& last = m->seen.back().place;
  const double off = std::hypot(body.place.at[0] - last.at[0], body.place.at[1] - last.at[1],
                                body.place.at[2] - last.at[2]);
  CHECK(std::hypot(last.at[0] - first.place.at[0], last.at[1] - first.place.at[1]) > 200);
  CHECK_MSG(off < 2, std::to_string(off) + " units off");
}

TEST(a_key_held_for_a_part_of_the_frame_moves_by_that_part) {
  auto m = std::make_unique<Match>();
  if (!m->open(true)) return;
  m->soldier->setting = [](const std::string& name) -> std::string {
    return name == "cl_sidespeed" || name == "cl_forwardspeed" ? "400"
           : name == "cl_movespeedkey"                         ? "2"
                                                               : "";
  };
  const cn::NetModule& net = *cn::net_module("rtcw");
  m->run(3);
  net.remote_command(*m->soldier, "team r 0 3 0 0");
  m->run(1.5);
  net.remote_command(*m->watcher, "follow 0");
  m->run(1);
  m->soldier->hands.forward = 800, m->soldier->hands.side = -200;  // whole, and a quarter of it
  m->run(0.3);
  m->seen.clear();
  m->run(0.3);
  size_t told = 0;
  for (const gi::Watched& w : m->seen)
    for (const gi::WatchedCommand& c : w.commands) {
      told++;
      CHECK(c.forward == 1);
      CHECK_MSG(std::fabs(c.side + 0.25) < 0.005, std::to_string(c.side));
    }
  CHECK(told > 10);
}

TEST(a_watched_match_is_hosted_again_as_it_was) {
  auto m = std::make_unique<Match>();
  if (!m->open(true)) return;
  watch_him(*m);
  const std::string host = row().rules(m->watcher->demo);
  CHECK_MSG(host.starts_with("g_gametype \"5\"") && host.ends_with("g_hostPlays \"0 0 3\""), host);
}

TEST(a_match_that_keeps_its_players_inputs_tells_nobody) {
  auto m = std::make_unique<Match>();
  if (!m->open(false)) return;
  watch_him(*m);
  CHECK(m->watcher->demo.state.watched.count == 0);
}
