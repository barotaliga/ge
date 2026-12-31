// The window's join to the campaign's server (games/rtcw/net/rtcw_remote.hpp) over a wire in
// memory: the level is told and drawn, the player walks ahead of the server's word without a miss,
// his weapon words choose what he holds, and he leaves. A match is joined the same way.
//
// ge:summary Tests of the window's join to Return to Castle Wolfenstein's campaign
// ge:keywords rtcw remote join run-ahead weapon-choice campaign test
// ge:skill net shooter
#include <algorithm>
#include <cmath>
#include <deque>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "net/transport.hpp"
#include "server/server.hpp"
#include "shooters_edge/classic/gen3_spellings.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_hands.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_dedicated.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_remote.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"
#include "shooters_edge/net/net_module.hpp"
#include "shooters_edge/net/remote.hpp"
#include "temp_dir.hpp"

namespace {

namespace br = ge::bsp;
namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace fs = std::filesystem;
namespace gc = ge::classic;
namespace gn = ge::net;
namespace gs = ge::server;
namespace sv = shooters_edge::server;

// One wide level with a wall across it, 300 units ahead of the player's spot.
br::BrushWorld yard() {
  br::BrushWorld world;
  world.models.resize(1);
  const float floor_lo[3] = {-1024, -1024, -16}, floor_hi[3] = {1024, 1024, 0};
  const float wall_lo[3] = {300, -1024, 0}, wall_hi[3] = {332, 1024, 256};
  world.models[0].push_back(br::box_brush(floor_lo, floor_hi));
  world.models[0].push_back(br::box_brush(wall_lo, wall_hi));
  world.entities.push_back({{{"classname", "info_player_start"}, {"origin", "0 0 24"}}});
  return world;
}

// One end of the wire: what was sent to it, and from whom the other end's datagrams come.
struct End {
  std::deque<std::vector<uint8_t>> mail;
  End* other = nullptr;
  gn::Address other_at;

  static bool send(void* ctx, const gn::Address& /*to*/, const uint8_t* data, size_t size) {
    static_cast<End*>(ctx)->other->mail.emplace_back(data, data + size);
    return true;
  }
  static int receive(void* ctx, uint8_t* buffer, size_t capacity, gn::Address& from) {
    End& end = *static_cast<End*>(ctx);
    if (end.mail.empty()) return -1;
    const std::vector<uint8_t> first = std::move(end.mail.front());
    end.mail.pop_front();
    from = end.other_at;
    const size_t n = std::min(capacity, first.size());
    std::copy_n(first.begin(), n, buffer);
    return int(n);
  }
};

struct Window {
  // Both on one machine: the campaign's server lets nobody else in.
  const gn::Address served_at = gn::loopback_v4(cn::kPortRtcw);
  End served{{}, &window, gn::loopback_v4(cn::kPortRtcw + 1)};
  End window{{}, &served, served_at};
  gn::Transport port, mine;
  gs::Server server;
  cn::Remote remote;
  br::Map level;
  std::vector<std::string> said;
  int levels = 0, frames = 0;
  std::string wear, moves_as, boxed_as;

  bool open(const fs::path& root) {
    std::vector<uint8_t> bytes;
    std::string why;
    CHECK_MSG(br::write_brush_world(yard(), &bytes, &why, br::Family::v46), why);
    fs::create_directories(root / "main" / "maps");
    std::ofstream(root / "main" / "maps" / "yard.bsp", std::ios::binary)
        .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    CHECK_MSG(br::read_bsp(bytes, &level, &why), why);

    CHECK(gn::open_pipe_transport(port, gn::DatagramPipe{End::send, End::receive, &served}));
    CHECK(gn::open_pipe_transport(mine, gn::DatagramPipe{End::send, End::receive, &window}));
    gs::ServerConfig c;
    c.root = root.string();
    c.map = "yard";
    c.maxclients = 1;
    c.rules["sv_protocol"] = "classic";
    if (!wear.empty()) c.rules["sv_wear"] = wear;
    if (!moves_as.empty()) c.rules["sv_physics"] = moves_as;
    if (!boxed_as.empty()) c.rules["sv_body"] = boxed_as;
    CHECK_MSG(gs::server_open(server, cn::rtcw_campaign_game(), c, &port, nullptr, why), why);
    if (server.state == nullptr) return false;
    remote.game = [] { return cn::net_module("rtcw"); };
    cn::JoinConfig cfg;
    cfg.name = "BJ";
    cn::remote_start(remote, mine, served_at, cfg);
    return true;
  }
  void run(double seconds) {
    const int64_t until = server.now_us + int64_t(seconds * 1e6);
    while (server.now_us < until) {
      const int64_t before = server.now_us;
      gs::server_frame(server);
      if (!remote.active) continue;
      const cn::RemoteStep step =
          cn::remote_step(remote, double(server.now_us - before) * 1e-6, said);
      if (step == cn::RemoteStep::new_level) {
        ++levels;
        cn::net_module("rtcw")->remote_world(remote, &level);
      }
      frames += step == cn::RemoteStep::frame ? 1 : 0;
      remote.demo.state.started.clear();
    }
  }
  const cl::RtcwDemoView* view() const { return cl::rtcw_demo_view(remote.demo.state); }
};

// A match's server beside the window.
struct Match {
  const gn::Address served_at = gn::loopback_v4(cn::kPortRtcw);
  End served{{}, &window, gn::loopback_v4(cn::kPortRtcw + 1)};
  End window{{}, &served, served_at};
  gn::Transport port, mine;
  bool watches = false;  // he joins to watch
  br::Map level;
  std::unique_ptr<br::BrushTracer> tracer;
  std::unique_ptr<cn::RtcwMpServe> serve = std::make_unique<cn::RtcwMpServe>();
  cn::Remote remote;
  std::vector<std::string> said;
  int64_t now_us = 0;

  bool open() {
    std::vector<uint8_t> bytes;
    std::string why;
    br::BrushWorld world = yard();
    world.entities.push_back(
        {{{"classname", "info_player_intermission"}, {"origin", "-256 0 128"}}});
    world.entities.push_back({{{"classname", "team_CTF_redplayer"}, {"origin", "-128 0 24"}}});
    world.entities.push_back({{{"classname", "weapon_magicammo"}, {"origin", "120 0 24"}}});
    // An objective's ground on his way, as solid in the map's file as the game's own are.
    const float ground_lo[3] = {60, -64, 0}, ground_hi[3] = {100, 64, 96};
    world.models.push_back({br::box_brush(ground_lo, ground_hi)});
    world.entities.push_back(
        {{{"classname", "trigger_objective_info"}, {"model", "*1"}, {"track", "the yard"}}});
    CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
    CHECK_MSG(br::read_bsp(bytes, &level, &why), why);
    tracer = std::make_unique<br::BrushTracer>(level);
    CHECK(gn::open_pipe_transport(port, gn::DatagramPipe{End::send, End::receive, &served}));
    cn::RtcwServeConfig c;
    c.host.server.max_clients = 4;
    c.host.protocol = "classic";
    c.rules.game_type = gc::kRtcwGameObjective;
    c.rules.wear = wear;
    c.rules.physics = moves_as;
    c.rules.body = boxed_as;
    CHECK_MSG(cn::rtcw_serve_open(*serve, port, c, why), why);
    CHECK_MSG(cn::rtcw_serve_level(*serve, "yard", level.entity_text,
                                   sv::rtcw_brush_collide(*tracer), &level),
              serve->fault);
    remote.game = [] { return cn::net_module("rtcw"); };
    return join();
  }
  bool join() {
    CHECK(gn::open_pipe_transport(mine, gn::DatagramPipe{End::send, End::receive, &window}));
    cn::JoinConfig cfg;
    cfg.name = "Blazko";
    cfg.spectator = watches;
    remote.setting = [](const std::string& name) -> std::string {
      return name == "handicap" ? "95" : name == "sex" ? "female" : "";
    };
    cn::remote_start(remote, mine, served_at, cfg);
    return remote.active;
  }
  void run(double seconds) {
    constexpr int64_t kFrameUs = 10'000;
    for (const int64_t until = now_us + int64_t(seconds * 1e6); now_us < until;) {
      now_us += kFrameUs;
      serve->serve_frame(now_us);
      const cn::RemoteStep step = cn::remote_step(remote, double(kFrameUs) * 1e-6, said);
      if (step == cn::RemoteStep::new_level) cn::net_module("rtcw")->remote_world(remote, &level);
      for (const cl::DemoSound& s : remote.demo.state.started) heard.emplace_back(s.name);
      remote.demo.state.started.clear();
      const auto& ahead = cn::rtcw_remote(remote).multi.ahead;
      if (!ahead.taken.empty() && serve->rules.items.taken == 0) ++taken_first;
    }
  }
  int64_t sounded(std::string_view part) const {
    return std::ranges::count_if(
        heard, [part](const std::string& s) { return s.find(part) != std::string::npos; });
  }
  std::vector<std::string> heard;
  std::string wear, moves_as, boxed_as;
  int taken_first = 0;  // frames in which a thing was his before the server gave it
};

}  // namespace

TEST(the_window_joins_the_campaign_and_walks_ahead_of_its_server) {
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_remote";
  ge::test::clear_dir(root);
  cl::rtcw_own_hands() = {};
  Window w;
  if (!w.open(root)) return;
  w.remote.view.y = 120;  // turned in the level before; this one says where he looks
  w.run(4);
  std::string all;
  for (const std::string& line : w.said) all += line + "\n";
  if (w.levels != 1) {
    double share = 0;
    all += cn::net_module("rtcw")->remote_foot(w.remote, share);
    const auto& q = cn::rtcw_remote(w.remote).single;
    if (q.join)
      all += " stage " + std::to_string(int(q.join->end.stage)) + " in " +
             std::to_string(q.join->end.messages_in);
  }
  CHECK_MSG(w.levels == 1, all);
  CHECK(w.remote.demo.state.map == "yard");
  CHECK(w.remote.view.y == 0);
  CHECK(w.view() != nullptr);
  if (w.view() == nullptr) return;
  CHECK(w.frames > 100);

  // The server's own player armed; he begins the level at rest and then runs at the wall.
  cn::RtcwSpServe& serve = cn::rtcw_campaign_serve(w.server.state);
  auto& me = serve.rules.game.clients[0];
  for (const int32_t weapon : {int32_t(gc::kRtcwWeaponLuger), int32_t(gc::kRtcwWeaponMp40)}) {
    me.weapons[weapon / 32] |= 1 << (weapon % 32);
    me.ammo_clip[weapon] = 8;
  }
  w.run(0.5);
  cl::rtcw_own_hands().words.push_back({"weaponbank", 3});
  w.run(1.5);
  CHECK(me.weapon == gc::kRtcwWeaponMp40);
  CHECK(w.view()->hud.chosen == gc::kRtcwWeaponMp40);

  const auto& q = cn::rtcw_remote(w.remote).single;
  w.remote.hands.forward = 320;
  w.run(0.6);
  CHECK(q.ahead.predicted);
  CHECK(q.ahead.replayed > 0);
  CHECK(q.ahead.answers > 5);
  CHECK_MSG(q.ahead.misses == 0, std::to_string(q.ahead.misses) + " misses, the worst by " +
                                     std::to_string(q.ahead.worst_miss));
  CHECK(me.origin[0] > 40);
  CHECK(w.remote.demo.state.eye.x >= me.origin[0] - 1);
  w.run(2);
  CHECK(std::fabs(me.origin[0] - 281) < 2);  // the wall, half a body before it
  CHECK_MSG(q.ahead.misses == 0, std::to_string(q.ahead.misses));

  // The binoculars are looked through by their own width; the mouse turns slower.
  w.remote.hands.forward = 0;
  cl::rtcw_own_hands().words.push_back({"weaponbank", 2});
  w.run(1);
  CHECK(me.weapon == gc::kRtcwWeaponLuger);
  cn::remote_disconnect(w.remote);
  w.run(0.5);
  CHECK(cn::rtcw_campaign_game().people(w.server.state) == 0);
  ge::test::clear_dir(root);
}

TEST(a_match_is_joined_and_walked_ahead_of_its_server) {
  cl::rtcw_own_hands() = {};
  Match w;
  if (!w.open()) return;
  w.run(3);
  std::string all;
  for (const std::string& l : w.said) all.append(l).append("\n");
  CHECK_MSG(w.remote.demo.state.map == "yard", all + w.serve->fault);
  const auto& q = cn::rtcw_remote(w.remote).multi;
  CHECK(cn::rtcw_remote(w.remote).release == gc::RtcwRelease::kMulti);
  CHECK(w.remote.demo.state.map == "yard");
  CHECK(q.ahead.rules.soldier_charge_ms == 20000);
  const auto& me = w.serve->rules.game.clients[0];
  CHECK(me.move_type == gc::kRtcwMoveSpectator);
  const auto* seen = cl::rtcw_demo_view(w.remote.demo.state);
  CHECK(seen != nullptr && !seen->watches);
  // The window's settings are told, and what no setting says stays as the game ships.
  const std::string& info = w.serve->rules.seats[0].info;
  CHECK_MSG(info.find("\\handicap\\95") != std::string::npos, info);
  CHECK_MSG(info.find("\\sex\\female") != std::string::npos, info);
  CHECK_MSG(info.find("\\snaps\\20") != std::string::npos, info);

  // The Axis's soldier with his machine pistol: the choice is what he comes into the match with.
  cn::net_module("rtcw")->remote_command(w.remote, "team r 0 3 0 0");
  w.run(1.5);
  CHECK(w.serve->rules.seats[0].team == sv::kRtcwTeamAxis);
  CHECK(me.weapon == gc::kRtcwMpWeaponMp40);
  CHECK(q.select.chosen == me.weapon);

  // His pistol by its key, and he runs at the wall with no miss.
  cl::rtcw_own_hands().words.push_back({"weaponbank", 2});
  w.run(1.5);
  CHECK(me.weapon == gc::kRtcwMpWeaponLuger);
  const int64_t misses = q.ahead.misses;
  const float from = me.origin[0];
  w.remote.hands.forward = 320;
  w.run(0.6);
  CHECK(q.ahead.predicted && q.ahead.replayed > 0);
  CHECK(me.origin[0] > from + 40);
  w.run(2.5);
  CHECK_MSG(q.ahead.misses == misses, std::to_string(q.ahead.misses - misses) +
                                          " misses, the worst by " +
                                          std::to_string(q.ahead.worst_miss));
  CHECK_MSG(std::fabs(me.origin[0] - 281) < 2, "he stands at x " + std::to_string(me.origin[0]));

  // The pack on his way was his before the server said so, and was heard once.
  std::string sounds;
  for (const std::string& h : w.heard) sounds.append(h).append(" ");
  CHECK(w.serve->rules.items.taken == 1);
  CHECK(w.taken_first > 0);
  CHECK_MSG(w.sounded("pkup") == 1, sounds);

  // His shots are heard as he makes them: as many as the server counts, each once.
  w.remote.hands.forward = 0;
  w.heard.clear();
  const int32_t before = me.ammo_clip[gc::kRtcwMpWeaponLuger];
  w.remote.hands.buttons = 1;
  w.run(0.9);
  w.remote.hands.buttons = 0;
  w.run(0.5);
  const int32_t shots = before - me.ammo_clip[gc::kRtcwMpWeaponLuger];
  CHECK(shots > 0);
  sounds.clear();
  for (const std::string& h : w.heard) sounds.append(h).append(" ");
  CHECK_MSG(w.sounded("luger") == shots, std::to_string(shots) + " shots: " + sounds);

  // The numbered buttons go with his moves: the balloon stands over him while the first is held.
  constexpr int32_t kBalloon = 0x1000;
  ge::console::Console console;
  gc::add_gen3_buttons(console);
  CHECK((me.entity_flags & kBalloon) == 0);
  console.execute("+button1\n");
  w.run(0.3);
  CHECK((me.entity_flags & kBalloon) != 0);
  console.execute("-button1\n");
  w.run(0.3);
  CHECK((me.entity_flags & kBalloon) == 0);
}

// Turned level by his server while he looks 80 down (or up), as a teleporter does, his mouse has
// its whole range at once: as far as the move lets a view go, and back again with the first count.
TEST(the_view_keeps_its_range_after_his_server_turned_it) {
  cl::rtcw_own_hands() = {};
  Match w;
  if (!w.open()) return;
  w.run(3);
  cn::net_module("rtcw")->remote_command(w.remote, "team r 0 3 0 0");
  w.run(1.5);
  auto& me = w.serve->rules.game.clients[0];
  CHECK(w.serve->rules.seats[0].team == sv::kRtcwTeamAxis);
  constexpr float kUp = 0.022F, kMost = 87.89F;
  cl::ControlSettings feel;
  feel.m_pitch = kUp;
  feel.sensitivity = 1;
  const float& seen = w.remote.demo.state.angles.x;
  const auto move = [&](int frames, float degrees) {
    for (int i = 0; i < frames; ++i) {
      ge::input::InputState in;
      in.mouse.dy = degrees / kUp;
      cn::remote_hands(w.remote, {}, in, feel, 0.01);
      w.run(0.01);
    }
  };
  const auto at = [&](float want, const char* when) {
    const float off = std::remainder(seen - want, 360.0F);
    CHECK_MSG(std::fabs(off) < 0.1F, std::string(when) + " at pitch " + std::to_string(seen));
  };
  for (const float way : {1.0F, -1.0F}) {
    move(1, -std::remainder(seen, 360.0F));
    move(100, way * 0.8F);
    at(80 * way, "looks down");
    move(20, 0);
    me.delta_angles[0] -= gc::rtcw_angle_to_short(me.view_angles[0]);
    move(30, 0);
    at(0, "turned level");
    for (const float side : {1.0F, -1.0F}) {
      move(100, side * 3);
      at(kMost * side, "as far as it goes");
      move(2, -side);
      at((kMost - 2) * side, "and back");
      move(20, 0);
      at(me.view_angles[0], "his shots go where he looks");
    }
  }
}

#if SE_BUILT_Q1
TEST(one_who_joins_to_watch_is_drawn_as_a_watcher) {
  CHECK(cn::net_module("rtcw")->asks.watchable({}));
  Match w;
  w.watches = true;
  if (!w.open()) return;
  w.run(3);
  CHECK(w.serve->rules.game.clients[0].move_type == gc::kRtcwMoveSpectator);
  const auto* seen = cl::rtcw_demo_view(w.remote.demo.state);
  CHECK(seen != nullptr && seen->watches);
}

TEST(a_joined_window_fires_the_weapons_its_server_wears) {
  cl::rtcw_own_hands() = {};
  Match w;
  w.wear = "q1";
  if (!w.open()) return;
  w.run(3);
  const auto& q = cn::rtcw_remote(w.remote).multi;
  CHECK(q.ahead.worn == gc::rtcw_worn("q1", gc::RtcwRelease::kMulti));
  cn::net_module("rtcw")->remote_command(w.remote, "team r 0 3 0 0");
  w.run(1.5);
  const auto& me = w.serve->rules.game.clients[0];
  CHECK(me.weapon == gc::kRtcwMpWeaponMp40);
  // The super shotgun: two rounds a shot, 0.7 s apart, each heard once as he fires it.
  const int32_t before = gc::rtcw_worn_rounds(me, me.weapon, gc::RtcwRelease::kMulti);
  w.heard.clear();
  w.remote.hands.buttons = 1;
  w.run(2);
  w.remote.hands.buttons = 0;
  w.run(0.5);
  const int32_t spent = before - gc::rtcw_worn_rounds(me, me.weapon, gc::RtcwRelease::kMulti);
  CHECK_MSG(spent == 6, std::to_string(spent) + " rounds");
  CHECK_MSG(w.sounded("mp40") == spent / 2, std::to_string(w.sounded("mp40")) + " heard");
}

TEST(a_campaign_tells_its_window_whose_weapons_are_worn) {
  cl::rtcw_own_hands() = {};
  const fs::path root = fs::temp_directory_path() / "ge_rtcw_remote_worn";
  Window w;
  w.wear = "q1";
  if (!w.open(root)) return;
  w.run(3);
  CHECK(cn::rtcw_remote(w.remote).single.ahead.worn ==
        gc::rtcw_worn("q1", gc::RtcwRelease::kSingle));
  CHECK(cn::rtcw_campaign_serve(w.server.state).rules.set.wear == "q1");
  cn::remote_disconnect(w.remote);
  w.run(0.5);
  ge::test::clear_dir(root);
}
#endif

// Runs, turns, hops and crouches in the yard: every key the older games' movement reads.
template <class W>
void hop_about(W& w) {
  for (int i = 0; i < 24; ++i) {
    w.remote.view.y = float(i) * 40;
    w.remote.hands.forward = i % 4 == 3 ? 0 : 320;
    w.remote.hands.side = i % 3 == 0 ? 0 : i % 3 == 1 ? 320 : -320;
    w.remote.hands.up = i % 6 == 5 ? -320 : i % 2 == 0 ? 320 : 0;
    w.run(0.21);
  }
  w.remote.hands = {};
}

TEST(a_window_walks_ahead_by_the_movement_its_match_lends) {
  for (const char* game : {"q1", "q2", "q3"}) {
    cl::rtcw_own_hands() = {};
    Match w;
    w.moves_as = w.boxed_as = game;
    if (!w.open()) return;
    w.run(3);
    cn::net_module("rtcw")->remote_command(w.remote, "team r 0 3 0 0");
    w.run(1.5);
    const auto& q = cn::rtcw_remote(w.remote).multi;
    const auto& me = w.serve->rules.game.clients[0];
    CHECK(q.ahead.physics == gc::rtcw_worn_move(game));
    CHECK(q.ahead.body == ge::shooter::body_boxes(game));
    CHECK(me.speed == gc::rtcw_worn_move(game)->speed);
    CHECK(me.maxs[2] == 32);
    const int64_t misses = q.ahead.misses, answers = q.ahead.answers;
    hop_about(w);
    CHECK(q.ahead.answers > answers + 50);
    CHECK_MSG(q.ahead.misses == misses,
              std::string(game) + ": " + std::to_string(q.ahead.misses - misses) +
                  " misses, the worst by " + std::to_string(q.ahead.worst_miss));
    // Another game's, and then the game's own, as he plays: the window follows both.
    for (const char* next : {"q2", ""}) {
      w.serve->rules.set.physics = next;
      w.run(0.5);
      CHECK(q.ahead.physics == gc::rtcw_worn_move(next));
      const int64_t since = q.ahead.misses;
      hop_about(w);
      CHECK_MSG(q.ahead.misses == since, std::string(game) + " then " + next + ": " +
                                             std::to_string(q.ahead.misses - since) + " misses");
    }
  }
}

TEST(a_window_walks_ahead_by_the_movement_its_campaign_lends) {
  for (const char* game : {"q1", "q2", "q3"}) {
    cl::rtcw_own_hands() = {};
    const fs::path root = fs::temp_directory_path() / "ge_rtcw_remote_moves";
    ge::test::clear_dir(root);
    Window w;
    w.moves_as = w.boxed_as = game;
    if (!w.open(root)) return;
    w.run(4);
    const auto& q = cn::rtcw_remote(w.remote).single;
    CHECK(q.ahead.physics == gc::rtcw_worn_move(game));
    CHECK(q.ahead.body == ge::shooter::body_boxes(game));
    const int64_t misses = q.ahead.misses, answers = q.ahead.answers;
    hop_about(w);
    CHECK(q.ahead.answers > answers + 50);
    CHECK_MSG(q.ahead.misses == misses,
              std::string(game) + ": " + std::to_string(q.ahead.misses - misses) +
                  " misses, the worst by " + std::to_string(q.ahead.worst_miss));
    cn::remote_disconnect(w.remote);
    w.run(0.5);
    ge::test::clear_dir(root);
  }
}
