// Tests: a spectator following the play (games/shooters_edge/games/q1/net/qw_follow.hpp) and the
// server's side of it (`ptrack`, games/q1/net/qw_signon.cpp and qw_frame.cpp), on the simulated
// network: two players play, the watcher tracks one, the server sends it his stats and keeps its
// camera on him by its teleports, and its recording plays back as his view (client/demos/demo.cpp's
// tracking spectator). A player's `ptrack` is ignored; a bad slot is refused in a player's words.
//
// ge:summary Tests: a watcher tracking a player: ptrack, his stats, tmove, his view on playback
// ge:keywords test follow ptrack tmove track spectator watcher playback ride-tracked
// ge:skill net shooter testing
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/games/q1/net/qw_client.hpp"
#include "shooters_edge/games/q1/net/qw_follow.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/net/qw_watcher.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"

namespace cn = shooters_edge::net;
namespace cl = shooters_edge::client;
namespace gn = ge::net;
namespace sv = shooters_edge::server;

namespace {

// Held on the heap: a whole server is too big for Windows' main-thread stack.
struct Rig {
  ge::quakec::Progs progs;
  std::unique_ptr<sv::QcServer> qc;
  sv::RulesRunner rules;
  gn::SimNetwork net;
  gn::Transport st, at, bt, wt;
  cn::QwServer server;
  cn::QwClientEnd a, b;
  cn::QwWatcher watcher;
  int64_t now = 0;

  bool start(std::string& error) {
    if (!sv::build_test_mod(progs, error)) return false;
    sv::QcServerOptions so;
    so.loop.max_edicts = 1024;
    qc = sv::make_qc_server(progs, so, error);
    if (!qc) return false;
    sv::MapSpec map;
    map.name = "arena";
    map.models = sv::arena_models();
    map.entities = sv::kArenaEntities;
    if (!sv::load_map(*qc, map, error)) return false;
    gn::LinkConditions lan;
    gn::conditions_preset("lan", lan);
    net = gn::make_sim_network(1, lan);
    const gn::Address server_at = gn::sim_address(0, cn::kPortServer);
    gn::open_sim_transport(st, net, server_at);
    gn::open_sim_transport(at, net, gn::sim_address(1, cn::kPortClient));
    gn::open_sim_transport(bt, net, gn::sim_address(2, cn::kPortClient));
    gn::open_sim_transport(wt, net, gn::sim_address(3, cn::kPortClient));
    rules = sv::qc_runner_over(*qc);
    if (!cn::qw_start(server, rules, st, cn::ServerConfig{}, error)) return false;
    cn::ClientConfig ac;
    ac.name = "runner";
    ac.qport = 4242;
    ac.seed = 3;
    cn::client_start(a, at, server_at, ac, 0);
    cn::ClientConfig bc;
    bc.name = "circler";
    bc.qport = 4243;
    bc.seed = 9;
    cn::client_start(b, bt, server_at, bc, 0);
    cn::ClientConfig wc;
    wc.name = "watcher";
    wc.qport = 4343;
    wc.seed = 4;
    cn::watcher_start(watcher, wt, server_at, wc, {}, 0);
    return true;
  }
  void tick() {
    now += 13000;
    gn::sim_advance(net, now);
    cn::qw_frame(server, now);
    cn::client_tick(a, now);
    cn::client_tick(b, now);
    cn::watcher_tick(watcher, now);
  }
  const cn::QwClientEnd& player(int slot) const { return a.playernum == slot ? a : b; }
};

float apart(ge::shooter::Vec3f p, ge::shooter::Vec3f q) {
  return std::fabs(p.x - q.x) + std::fabs(p.y - q.y) + std::fabs(p.z - q.z);
}

bool has_print(const cn::QwClientEnd& c, const std::string& text) {
  for (const std::string& p : c.prints)
    if (p.find(text) != std::string::npos) return true;
  return false;
}

}  // namespace

TEST(the_watcher_tracks_a_player_and_its_recording_plays_as_his_view) {
  auto owned = std::make_unique<Rig>();
  Rig& r = *owned;
  std::string error;
  CHECK_MSG(r.start(error), error);
  int tracked_ticks = 0, near_ticks = 0, stats_same = 0, server_same = 0;
  for (int i = 0; i < 900; i++) {
    r.tick();
    const int slot = r.watcher.camera.slot;
    if (slot < 0 || r.watcher.client.playernum < 0) continue;
    tracked_ticks++;
    // The server tracks the same player for the watcher (a switch's `ptrack` a moment behind).
    if (r.server.clients[r.watcher.client.playernum].track == slot) server_same++;
    // The watcher stands where he stands (its teleports), give or take a tick or two of travel.
    const auto me = r.server.game->sv.edicts[static_cast<size_t>(r.watcher.client.playernum) + 1];
    const auto him = r.server.game->sv.edicts[static_cast<size_t>(slot) + 1];
    if (apart(me.origin, him.origin) < 64) near_ticks++;
    // His stats are the watcher's: the server sends them to it as to him.
    const cn::QwClientEnd& p = r.player(slot);
    if (r.watcher.client.stats[2] == p.stats[2] && r.watcher.client.stats[0] == p.stats[0])
      stats_same++;
  }
  CHECK(r.watcher.camera.slot == r.a.playernum || r.watcher.camera.slot == r.b.playernum);
  CHECK_MSG(tracked_ticks > 700, std::to_string(tracked_ticks));
  CHECK_MSG(server_same > tracked_ticks * 9 / 10, std::to_string(server_same));
  CHECK_MSG(near_ticks > tracked_ticks * 9 / 10, std::to_string(near_ticks));
  CHECK_MSG(stats_same > tracked_ticks * 9 / 10, std::to_string(stats_same));

  // Played back, the recording rides the tracked player: his slot is the view's, the eye his.
  cn::watcher_stop(r.watcher);
  cl::Demo d;
  CHECK_MSG(cl::open_demo(r.watcher.recording.bytes, d, error), error);
  int frames = 0, ridden = 0;
  cl::DemoRead got = cl::DemoRead::frame;
  while ((got = cl::next_frame(d, error)) == cl::DemoRead::frame) {
    frames++;
    if (d.state.player == r.a.playernum || d.state.player == r.b.playernum) ridden++;
  }
  CHECK_MSG(got == cl::DemoRead::end, error);
  CHECK_MSG(ridden > frames * 3 / 4, std::to_string(ridden) + " of " + std::to_string(frames));
  // The server told everyone's ping, the watcher's own too: a scoreboard shows a spectator's.
  for (const int slot : {r.a.playernum, r.b.playernum, r.watcher.client.playernum}) {
    const int ping = d.state.ping[static_cast<size_t>(slot)];
    CHECK_MSG(ping > 0 && ping < 200, std::to_string(slot) + ": " + std::to_string(ping));
  }
  CHECK(d.state.spectator[static_cast<size_t>(r.watcher.client.playernum)]);
}

// A player still coming in is named before he is in the game: the server refuses to track him, and
// once he stands in sight his records come all the same, so only being told again helps.
TEST(a_player_followed_while_he_comes_in_is_tracked_once_he_is_here) {
  auto owned = std::make_unique<Rig>();
  Rig& r = *owned;
  std::string error;
  CHECK_MSG(r.start(error), error);
  const auto step = [&](bool player) {
    r.now += 13000;
    gn::sim_advance(r.net, r.now);
    cn::qw_frame(r.server, r.now);
    if (player) cn::client_tick(r.a, r.now);
    cn::watcher_tick(r.watcher, r.now);
  };
  const auto spawned = [&] {
    return r.a.playernum >= 0 && r.server.clients[r.a.playernum].state == cn::ConnState::spawned;
  };
  // He has his seat and waits on the way in: the watcher's camera goes to him by his name.
  int i = 0;
  for (; i < 900 && r.watcher.camera.slot < 0; i++) step(r.a.playernum < 0);
  CHECK(r.watcher.camera.slot >= 0);
  CHECK_MSG(!spawned(), "he was in the game before the camera went to him");
  for (int k = 0; k < 30; k++) step(false);
  for (i = 0; i < 900 && !spawned(); i++) step(true);
  CHECK(spawned());
  for (int k = 0; k < 40; k++) step(true);
  CHECK(r.server.clients[r.watcher.client.playernum].track == r.a.playernum);
}

TEST(ptrack_is_a_spectators_and_a_bad_slot_is_refused) {
  auto owned = std::make_unique<Rig>();
  Rig& r = *owned;
  std::string error;
  r.watcher.follow = false;  // the commands by hand
  CHECK_MSG(r.start(error), error);
  for (int i = 0; i < 300; i++) r.tick();
  const int w = r.watcher.client.playernum;
  CHECK(w >= 0 && r.a.playernum >= 0);
  cn::client_command(r.a, "ptrack " + std::to_string(r.b.playernum));  // a player: ignored
  cn::client_command(r.watcher.client, "ptrack " + std::to_string(r.a.playernum));
  for (int i = 0; i < 20; i++) r.tick();
  CHECK(r.server.clients[r.a.playernum].track == -1);
  CHECK(r.server.clients[w].track == r.a.playernum);
  cn::client_command(r.watcher.client, "ptrack 31");  // nobody there
  for (int i = 0; i < 20; i++) r.tick();
  CHECK(r.server.clients[w].track == -1);
  CHECK(has_print(r.watcher.client, "Invalid client to track"));
  cn::client_command(r.watcher.client, "ptrack " + std::to_string(w));  // itself: a spectator
  cn::client_command(r.watcher.client, "ptrack " + std::to_string(r.b.playernum));
  for (int i = 0; i < 20; i++) r.tick();
  CHECK(r.server.clients[w].track == r.b.playernum);
  cn::client_command(r.watcher.client, "ptrack");  // bare: stops
  for (int i = 0; i < 20; i++) r.tick();
  CHECK(r.server.clients[w].track == -1);
}

// A window's spectator by hand: attack follows the player after the last one, jump the next (move
// down held: the one before), attack again flies free; nobody to follow is said.
TEST(a_spectator_follows_by_hand_with_attack_and_jump) {
  auto c = std::make_unique<cn::QwClientEnd>();
  c->stage = cn::ClientStage::active;
  c->playernum = 0;  // the spectator himself, never followed
  cn::QwHandFollow h;
  ge::shooter::Vec3f view{0, 90, 0};
  const auto press = [&](uint8_t buttons, int16_t up = 0) {
    ge::shooter::MoveCmd cmd;
    cmd.buttons = buttons, cmd.up = up, cmd.angles = view;
    const bool on = cn::follow_by_hand(h, *c, cmd, view);
    ge::shooter::MoveCmd none;
    none.angles = view;
    cn::follow_by_hand(h, *c, none, view);  // let go
    return on;
  };
  CHECK(!press(ge::shooter::kButtonAttack));  // nobody in the game
  CHECK(h.said.size() == 1 && h.said[0] == "No target found ...\n");
  c->userinfos[0] = "\\name\\watcher\\*spectator\\1";
  c->userinfos[2] = "\\name\\runner";
  c->userinfos[5] = "\\name\\circler";
  c->userinfos[7] = "\\name\\other\\*spectator\\1";
  c->player_seen[2] = true;
  c->players[2].has_command = true;
  c->players[2].command.angles = {10, 45, 0};
  c->players[2].origin = {100, 200, 24};
  CHECK(press(ge::shooter::kButtonAttack));
  CHECK(h.camera.slot == 2 && h.camera.told == 2);
  CHECK(view.x == 10 && view.y == 45);  // his view
  CHECK(c->tmove && c->tmove_to.x == 100);
  CHECK(press(ge::shooter::kButtonJump) && h.camera.slot == 5);
  CHECK(press(ge::shooter::kButtonJump) && h.camera.slot == 2);        // wraps, spectators passed
  CHECK(press(ge::shooter::kButtonJump, -200) && h.camera.slot == 5);  // move down: back
  CHECK(!press(ge::shooter::kButtonAttack) && h.camera.slot == -1 && h.camera.told == -1);
  CHECK(h.said.size() == 1);
  CHECK(press(ge::shooter::kButtonAttack) && h.camera.slot == 2);  // after the last one, 5
  c->userinfos[2].clear();                                         // he leaves: the next one
  ge::shooter::MoveCmd idle;
  CHECK(cn::follow_by_hand(h, *c, idle, view) && h.camera.slot == 5);
}

// cam_hightrack while spectating a server, as in a demo and on TV: the top fragger is followed and
// the server told; the spectator's own pick (attack) turns it off.
TEST(cam_hightrack_follows_the_top_fragger_while_spectating_and_a_pick_drops_it) {
  auto c = std::make_unique<cn::QwClientEnd>();
  c->stage = cn::ClientStage::active;
  c->playernum = 0;
  c->userinfos[0] = "\\name\\watcher\\*spectator\\1";
  c->userinfos[2] = "\\name\\runner";
  c->userinfos[5] = "\\name\\leader";
  c->frags[2] = 3;
  c->frags[5] = 9;
  cn::QwHandFollow h;
  h.high = true;
  ge::shooter::Vec3f view{};
  ge::shooter::MoveCmd idle;
  cn::follow_by_hand(h, *c, idle, view);
  CHECK(h.camera.slot == 5 && h.camera.told == 5);
  ge::shooter::MoveCmd pick;
  pick.buttons = ge::shooter::kButtonAttack;
  cn::follow_by_hand(h, *c, pick, view);
  CHECK(!h.high && h.high_dropped);
}

// A window that has just joined follows by itself; a press or a move of its own before that leaves
// the camera free. While the player's records stay away the server is told again once a second, and
// nothing is seen through his eyes.
TEST(a_window_just_joined_follows_by_itself_and_tells_the_server_until_his_records_come) {
  const auto joined = [] {
    auto c = std::make_unique<cn::QwClientEnd>();
    c->stage = cn::ClientStage::active;
    c->playernum = 0;
    c->now = 5;
    c->userinfos[0] = "\\name\\watcher\\*spectator\\1";
    return c;
  };
  ge::shooter::Vec3f view{};
  const ge::shooter::MoveCmd idle;
  {
    auto c = joined();
    cn::QwHandFollow h;
    h.first = true;
    ge::shooter::MoveCmd cmd = idle;
    CHECK(!cn::follow_by_hand(h, *c, cmd, view) && h.said.empty());  // nobody yet, nothing said
    c->userinfos[3] = "\\name\\runner";
    CHECK(cn::follow_by_hand(h, *c, cmd = idle, view) && h.camera.slot == 3);
    CHECK(!cn::follow_seen(h.camera, *c));  // no record of him yet
    const double told = h.camera.told_at;
    c->now += 0.5;
    cn::follow_by_hand(h, *c, cmd = idle, view);
    CHECK(h.camera.told_at == told);
    c->now += 0.6;
    cn::follow_by_hand(h, *c, cmd = idle, view);
    CHECK(h.camera.told_at == c->now);  // told again
    c->player_seen[3] = true;
    c->player_at[3] = c->now;
    CHECK(cn::follow_seen(h.camera, *c));
    c->now += cn::kFollowLostS + 0.1;
    CHECK(!cn::follow_seen(h.camera, *c));  // lost again
  }
  {
    auto c = joined();
    c->userinfos[3] = "\\name\\runner";
    cn::QwHandFollow h;
    h.first = true;
    ge::shooter::MoveCmd walk;
    walk.forward = 400;
    CHECK(!cn::follow_by_hand(h, *c, walk, view) && h.camera.slot == -1);
    ge::shooter::MoveCmd cmd;
    CHECK(!cn::follow_by_hand(h, *c, cmd, view) && h.camera.slot == -1);  // and stays free
  }
}

// Records at 77 a second drawn at 240 frames a second: the eye moves every frame by about the
// same, turns the short way round, and takes a teleport at once.
TEST(the_followed_eye_moves_evenly_between_records_and_snaps_on_a_teleport) {
  cn::FollowEye e;
  const ge::shooter::Vec3f speed{320, 0, 0};
  const double frame = 1.0 / 240;
  float least = 1e9f, most = 0;
  ge::shooter::Vec3f at{};
  for (int i = 0; i < 480; i++) {
    at.x = 320.0f * static_cast<float>(std::floor(i * frame * 77) / 77);  // as the records come
    const float before = e.at.x;
    cn::follow_eye(e, 2, at, speed, {0, 0, 0}, frame);
    if (i < 240) continue;
    least = std::min(least, e.at.x - before);
    most = std::max(most, e.at.x - before);
    CHECK(std::fabs(e.at.x - at.x) < 6);
  }
  CHECK_MSG(least > 0.9f && most < 1.8f, std::to_string(least) + " to " + std::to_string(most));
  e.angles = {0, 179, 0};
  cn::follow_eye(e, 2, at, speed, {0, -179, 0}, frame);
  CHECK_MSG(e.angles.y > 179 && e.angles.y < 181, std::to_string(e.angles.y));
  cn::follow_eye(e, 2, {at.x, 500, 0}, speed, {0, 90, 0}, frame);
  CHECK(e.at.y == 500 && e.angles.y == 90);
}
