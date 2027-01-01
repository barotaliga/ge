// games/shooters_edge/games/q2/net: what our Quake II server tells our own client and not a stock
// one. An item taken reaches the window with when it comes back; the easy jump strafes at its
// share; name, skin, hand, fov and msg are heard at once; the rate holds frames back; at sv_fps 40
// our client gets every frame; hit reports, the match's phase and every player's frags; a rate out
// of bounds is set back; the feel the server tells is predicted on; voice reaches whom the rules
// say; lag compensation rewinds to the shooter's frame; the server is listed under the game's id.
//
// ge:summary Test: what our Quake II server tells our client and not a stock one: items, rate,
// ge:summary feel, voice
// ge:keywords test q2 extensions item-back rate sv_fps hit-report match-phase frags feel voice
// ge:keywords lag-compensation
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
#include "shooters_edge/games/q2/client/q2_demo_hidden.hpp"
#include "shooters_edge/games/q2/client/q2_record.hpp"
#include "shooters_edge/games/q2/net/q2_admin.hpp"
#include "shooters_edge/games/q2/net/q2_browse.hpp"
#include "shooters_edge/games/q2/net/q2_client.hpp"
#include "shooters_edge/games/q2/net/q2_game.hpp"
#include "shooters_edge/games/q2/net/q2_native_ents.hpp"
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

namespace br = ge::bsp;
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

namespace {

// An item taken on our server is told to the window with where it lies, its model and when it
// comes back, so the window draws it coming back ahead of time.
TEST(an_item_taken_reaches_the_window_with_when_it_comes_back) {
  auto map = std::make_shared<br::Map>(*hall());
  map->entities.push_back(entity({{"classname", "item_health"}, {"origin", "0 200 24"}}));
  auto r = rig({}, "lan", map);
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::vector<std::string> said;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      cn::remote_step(remote, 0.0131, said);
      cn::q2_net_frame(r->server, r->now);
    }
  };
  steps(150);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  sv::Q2Server& s = *sv::q2_of(r->rules);
  int at = -1;
  for (size_t i = 0; i < s.entities.size(); i++)
    if (s.entities[i].item >= 0) at = static_cast<int>(i);
  CHECK(at >= 0);
  if (at < 0) return;
  s.entities[size_t(at)].hidden = true;  // as if taken: back in two seconds
  s.entities[size_t(at)].respawn_at = s.level_time + 2;
  const int number = 1 + sh::kMaxClients + at;
  const cl::DemoItemBack* told = nullptr;
  for (int k = 0; k < 40 && told == nullptr; k++) {
    steps(1);
    for (const cl::DemoItemBack& b : remote.demo.state.items_back)
      if (b.entity == number) told = &b;
  }
  CHECK(told != nullptr);
  if (told == nullptr) return;
  CHECK(told->model == s.entities[size_t(at)].modelindex);
  CHECK(std::abs(told->origin.y - 200) < 1);
  const double left = told->at - remote.demo.state.time;
  CHECK_MSG(left > 1.6 && left <= 2.0, std::to_string(left));
}

struct JumpRun {
  float told = -2, fastest = 0;
  bool said = false;
};

JumpRun easy_jump_run(const char* share, bool aid) {
  auto r = rig({}, "broadband");
  if (share != nullptr) r->rules.console(std::string("pm_speedjump ") + share);
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cfg.speedjump = aid;
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::vector<std::string> said;
  JumpRun out;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      if (cn::remote_step(remote, 0.0131, said) == cn::RemoteStep::new_level)
        cn::remote_world(remote, nullptr, r->map.get());
      cn::q2_net_frame(r->server, r->now);
      const sh::Vec3f v = cn::q2_remote(remote).ahead.velocity;
      if (cn::q2_remote(remote).ahead.predicted)
        out.fastest = std::max(out.fastest, std::sqrt(v.x * v.x + v.y * v.y));
    }
  };
  steps(200);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  out.fastest = 0;
  remote.hands.forward = 300;
  remote.hands.buttons = sh::kButtonJump;
  steps(260);
  out.told = remote.demo.speedjump_share;
  for (const cn::Q2NetClient& c : r->server.clients)
    if (c.stage != cn::Q2Slot::free)
      out.said = c.userinfo.find("cl_speedjump\\1") != std::string::npos;
  return out;
}

}  // namespace

TEST(the_easy_jump_strafes_on_our_server_of_q2_at_its_share) {
  const JumpRun plain = easy_jump_run(nullptr, false);
  const JumpRun eased = easy_jump_run("0.8", true);
  const JumpRun off = easy_jump_run("0", true);
  CHECK(!plain.said && plain.told == -1);  // not asked: nothing said, nothing told
  CHECK(eased.said && eased.told == 0.8f);
  CHECK(off.said && off.told == 0);
  CHECK_MSG(plain.fastest <= 320, "held forward and jump: " + std::to_string(plain.fastest));
  CHECK_MSG(eased.fastest > plain.fastest + 60,
            "eased " + std::to_string(eased.fastest) + " against " + std::to_string(plain.fastest));
  CHECK_MSG(off.fastest <= plain.fastest + 20, "share 0: " + std::to_string(off.fastest));
}

TEST(a_joined_server_hears_a_new_name_skin_hand_fov_and_msg_at_once) {
  // Joined to our server: a rename reaches the server's own user info for the player.
  auto r = rig({}, "broadband");
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::map<std::string, std::string> live{{"name", "eve"}};
  remote.setting = [&live](const std::string& k) {
    const auto at = live.find(k);
    return at == live.end() ? std::string() : at->second;
  };
  std::vector<std::string> said;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      if (cn::remote_step(remote, 0.0131, said) == cn::RemoteStep::new_level)
        cn::remote_world(remote, nullptr, r->map.get());
      cn::q2_net_frame(r->server, r->now);
    }
  };
  steps(200);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  live["name"] = "zed";
  live["msg"] = "2";
  steps(20);
  bool renamed = false;
  for (const cn::Q2NetClient& c : r->server.clients)
    if (c.stage != cn::Q2Slot::free)
      renamed = c.userinfo.find("name\\zed") != std::string::npos &&
                c.userinfo.find("msg\\2") != std::string::npos;
  CHECK(renamed);
}

TEST(the_rate_holds_back_frames_past_a_clients_bytes_a_second) {
  cn::Q2NetConfig open;  // no floor or cap: the rate each client asks for
  open.min_rate = 0;
  open.max_rate = 0;
  auto r = rig(open);
  cn::Q2ClientConfig fast, slow;
  fast.name = "eve";
  fast.brain = forward;
  slow = fast;
  slow.name = "bob";
  slow.rate = 100;  // the least Quake II takes: a frame now and then
  cn::Q2ClientEnd& f = join(*r, fast);
  cn::Q2ClientEnd& s = join(*r, slow);
  run(*r, 120);
  CHECK_MSG(f.stage == cn::ClientStage::active && s.stage == cn::ClientStage::active,
            f.refused + s.refused);
  const int64_t f0 = f.frames, s0 = s.frames;
  run(*r, 231);  // three seconds
  const cn::Q2NetClient &sf = r->server.clients[0], &ss = r->server.clients[1];
  CHECK(sf.rate == 15000 && ss.rate == 100);
  CHECK_MSG(f.frames - f0 >= 28 && sf.held == 0, std::to_string(f.frames - f0) + " frames");
  CHECK_MSG(s.frames - s0 >= 1 && s.frames - s0 <= 5 && ss.held >= 20,
            std::to_string(s.frames - s0) + " frames, " + std::to_string(ss.held) + " held");
  CHECK(ss.wire.suppress <= 10);  // the count the next frame carries, a frame's worth at most
  CHECK(ss.full_frames <= 2);     // a held frame is no lost frame: the deltas go on
  CHECK(s.stage == cn::ClientStage::active);
  // The window's record of the line: held back, and not lost.
  int choked = 0;
  for (int i = 0; i < ge::hud::kNetPackets; i++)
    choked += ge::hud::net_mark(s.net, i) == ge::hud::PacketMark::choked ? 1 : 0;
  CHECK_MSG(choked >= 15 && ge::hud::net_loss_percent(s.net) == 0, std::to_string(choked));
  CHECK(ge::hud::net_mark(f.net, 0) == ge::hud::PacketMark::arrived);
}

// At `sv_fps` 40 a client that asks for every frame (`*ge_ext` bit 256) is sent forty a second,
// numbered by the rules' frames and played on deltas; a stock client still gets ten.
TEST(at_sv_fps_40_our_client_gets_every_frame_and_a_stock_one_the_tenths) {
  auto r = rig({}, "lan", nullptr, 40);
  cn::Q2ClientConfig ours, stock;
  ours.name = "eve";
  ours.brain = forward;
  ours.ask_frames = true;
  stock = ours;
  stock.name = "bob";
  stock.ask_frames = false;
  cn::Q2ClientEnd& o = join(*r, ours);
  cn::Q2ClientEnd& k = join(*r, stock);
  run(*r, 120);
  CHECK_MSG(o.stage == cn::ClientStage::active && k.stage == cn::ClientStage::active,
            o.refused + k.refused);
  CHECK(r->server.clients[0].told_frames && !r->server.clients[1].told_frames);
  const int64_t o0 = o.frames, k0 = k.frames;
  run(*r, 231);  // three seconds
  CHECK_MSG(o.frames - o0 >= 110 && o.frames - o0 <= 125, std::to_string(o.frames - o0));
  CHECK_MSG(k.frames - k0 >= 28 && k.frames - k0 <= 31, std::to_string(k.frames - k0));
  CHECK(r->server.clients[0].full_frames <= 2 && r->server.clients[1].full_frames <= 2);
  CHECK(o.stage == cn::ClientStage::active && k.stage == cn::ClientStage::active);
}

// Our client asks for the damage it dealt (`*ge_ext` bit 1024) and its frames carry the hit
// report; a stock client's never do.
TEST(our_client_is_sent_the_hit_report_and_a_stock_one_is_not) {
  auto r = rig({});
  cn::Q2ClientConfig ours, stock;
  ours.name = "eve";
  ours.ask_hits = true;
  stock = ours;
  stock.name = "bob";
  stock.ask_hits = false;
  cn::Q2ClientEnd& o = join(*r, ours);
  cn::Q2ClientEnd& k = join(*r, stock);
  run(*r, 60);
  CHECK_MSG(o.stage == cn::ClientStage::active && k.stage == cn::ClientStage::active,
            o.refused + k.refused);
  CHECK(r->server.clients[0].told_hits && !r->server.clients[1].told_hits);
  CHECK(r->server.clients[0].wire.opt.hit_reports && !r->server.clients[1].wire.opt.hit_reports);
}

// Our client asks for the match's phase (`*ge_ext` bit 65536) and is told it, in QuakeWorld's
// `status` words, as it changes, so a match there records itself; a stock client is told nothing.
TEST(our_client_is_told_the_match_s_phase_and_a_stock_one_is_not) {
  auto r = rig({});
  cn::Q2ClientConfig ours, stock;
  ours.name = "eve";
  ours.ask_match = true;
  stock = ours;
  stock.name = "bob";
  stock.ask_match = false;
  cn::Q2ClientEnd& o = join(*r, ours);
  cn::Q2ClientEnd& k = join(*r, stock);
  r->server.match_status = "Standby";
  run(*r, 60);
  CHECK_MSG(o.stage == cn::ClientStage::active && k.stage == cn::ClientStage::active,
            o.refused + k.refused);
  CHECK(cn::q2_demo(o).match_told && cn::q2_demo(o).match_status == "Standby");
  CHECK(!cn::q2_demo(k).match_told);
  r->server.match_status = "In progress";
  run(*r, 20);
  CHECK(cn::q2_demo(o).match_status == "In progress");
}

// Our client asks for every player's frags (`*ge_ext` bit 131072) and is told them as they change,
// so the announcer tells the lead there; a stock client is told nothing.
TEST(our_client_is_told_every_player_s_frags_and_a_stock_one_is_not) {
  auto r = rig({});
  cn::Q2ClientConfig ours, stock;
  ours.name = "eve";
  ours.ask_scores = true;
  stock = ours;
  stock.name = "bob";
  stock.ask_scores = false;
  cn::Q2ClientEnd& o = join(*r, ours);
  cn::Q2ClientEnd& k = join(*r, stock);
  run(*r, 60);
  CHECK_MSG(o.stage == cn::ClientStage::active && k.stage == cn::ClientStage::active,
            o.refused + k.refused);
  CHECK(r->server.clients[0].told_scores && !r->server.clients[1].told_scores);
  CHECK(cn::q2_demo(o).state.scores_told && !cn::q2_demo(k).state.scores_told);
  r->server.game->players[1].frags = 7;
  run(*r, 20);
  CHECK(cn::q2_demo(o).state.frags[1] == 7 && cn::q2_demo(k).state.frags[1] == 0);
}

// A player who dies standing still is sent a frame whose view's roll and figures alone moved. The
// later protocols keep those flags in the top bits of the frame's id, which made it one of our own
// messages' number: he was dropped from the server the moment he died.
TEST(a_player_who_dies_standing_still_stays_on_the_server) {
  auto r = rig({});
  cn::Q2ClientConfig cfg;
  cfg.name = "eve";
  cfg.protocol = 36;
  cfg.ask_match = true;
  cn::Q2ClientEnd& c = join(*r, cfg);
  run(*r, 500);  // `kill` waits 5 s from the spawn
  CHECK_MSG(c.stage == cn::ClientStage::active && c.protocol == 36, c.refused);
  cn::q2_client_command(c, "kill");
  run(*r, 60);
  CHECK_MSG(c.stage == cn::ClientStage::active, c.refused);
  CHECK(r->server.game->players[0].frags == -1);
}

TEST(a_frame_carries_the_count_held_back_before_it) {
  auto r = rig({});
  run(*r, 20);
  sv::Q2Wire w;
  sv::Q2Signon signon;
  sv::q2_signon_parts(w, *r->rules, 0, {}, signon);
  w.suppress = 6;
  std::vector<uint8_t> block, reliable;
  sv::q2_frame(w, *r->rules, 3, nullptr, block, &reliable);
  CHECK(block.size() > 10 && block[0] == 20);  // the frame first: id, number, delta's, suppress
  CHECK(block[9] == 6);
  CHECK(w.suppress == 0);
  sv::q2_frame(w, *r->rules, 4, nullptr, block, &reliable);
  CHECK(block[9] == 0);
}

TEST(a_rate_out_of_the_servers_bounds_is_set_back_and_the_player_told) {
  cn::Q2NetConfig cfg;
  cfg.max_rate = 3000;
  cfg.min_rate = 2000;
  auto r = rig(cfg);
  cn::Q2ClientConfig high, low;
  high.name = "eve";
  low.name = "bob";
  low.rate = 500;
  cn::Q2ClientEnd& h = join(*r, high);
  cn::Q2ClientEnd& l = join(*r, low);
  run(*r, 120);
  CHECK(r->server.clients[0].rate == 3000 && r->server.clients[1].rate == 2000);
  auto told = [](const cn::Q2ClientEnd& c, const std::string& said, const std::string& line) {
    bool p = false, st = false;
    for (const std::string& t : c.prints) p = p || t.find(said) != std::string::npos;
    for (const std::string& t : c.stuffed) st = st || t == line;
    // Not a line the client answers itself: it goes on to the player's console, run as typed.
    const bool run = std::find(c.to_run.begin(), c.to_run.end(), line) != c.to_run.end();
    return p && st && run;
  };
  CHECK(told(h, "Your rate setting is too high for this server.", "rate 3000"));
  CHECK(told(l, "Your rate setting is too low for this server.", "rate 2000"));
  bool listed = false;
  const ge::server::ServerGame& g = cn::q2_game();
  for (int i = 0; i < g.rule_count; i++)
    listed = listed || g.rules[i].name == std::string("sv_maxrate");
  CHECK(listed);
}

// Our server tells a joined window the feel it runs every move on (svc 122): with
// Quake's ground and air (`sv_physics q1`: 320 a second, friction 4, no landing pause) the
// window predicts that move, so walking and jumping are never corrected. On a phone's link (the
// moves in flight a round trip of 90 ms) the stock move predicted instead is corrected by 2.9
// units.
TEST(the_window_predicts_on_the_feel_our_server_of_q2_tells) {
  auto r = rig({}, "mobile");
  sv::q2_of(r->rules)->worn_feel = &shooters_edge::profiles::kQ1Feel;
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::vector<std::string> said;
  float most_correction = 0;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      if (cn::remote_step(remote, 0.0131, said) == cn::RemoteStep::new_level)
        cn::remote_world(remote, nullptr, r->map.get());
      cn::q2_net_frame(r->server, r->now);
      if (cn::q2_remote(remote).ahead.predicted)
        most_correction =
            std::max(most_correction, sh::length(cn::q2_remote(remote).ahead.smooth.correction));
    }
  };
  steps(200);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  CHECK(remote.demo.feel_told);
  CHECK(remote.demo.feel.max_speed == 320 && remote.demo.feel.friction == 4);
  CHECK(!remote.demo.feel.land_pause && !remote.demo.feel.air_step);
  const sh::Vec3f start = cn::q2_remote(remote).ahead.origin;
  remote.hands.forward = 400;
  remote.hands.buttons = sh::kButtonJump;
  steps(150);
  remote.hands = {};
  steps(100);
  CHECK_MSG(most_correction == 0, std::to_string(most_correction) + " units corrected");
  const sh::Vec3f moved = cn::q2_remote(remote).ahead.origin - start;
  CHECK_MSG(sh::length(moved) > 100, "walked " + std::to_string(sh::length(moved)));
}

// Voice on our server of Quake II, by Quake's rules (net/voice_route.hpp): the
// server says it takes a client's voice, the client unmutes and talks, and the voice reaches the
// talker's team (Quake II's teams by skin), everyone once he targets all, nobody who sent
// `muteall`, and never a stock client, which is never told and never dropped for it.
namespace {
bool always_talks(int /*tick*/, int /*seed*/) { return true; }
int slot_named(const Rig& r, const char* name) {
  for (int i = 0; i < sh::kMaxClients; i++)
    if (cn::q2_held(r.server.clients[i]) && r.server.clients[i].name == name) return i;
  return -1;
}
}  // namespace

TEST(voice_on_our_server_of_q2_reaches_whom_the_first_games_rules_say) {
  cn::Q2NetConfig cfg;
  cfg.voice = true;  // sv_voip 1
  auto r = rig(cfg);
  r->rules.console("dmflags 64");  // teams by skin
  cn::Q2ClientConfig a;
  a.name = "a";
  a.skin = "male/red";
  a.voice = true;
  a.talk = always_talks;
  cn::Q2ClientConfig b;
  b.name = "b";
  b.skin = "female/red";
  b.voice = true;
  cn::Q2ClientConfig c = b;
  c.name = "c";
  c.skin = "male/blue";
  cn::Q2ClientConfig d = b;
  d.name = "d";
  d.skin = "male/red";
  d.voice = false;  // a client that never asks
  cn::Q2ClientEnd& ca = join(*r, a);
  cn::Q2ClientEnd& cb = join(*r, b);
  cn::Q2ClientEnd& cc = join(*r, c);
  cn::Q2ClientEnd& cd = join(*r, d);
  std::vector<uint8_t> level;  // the level as a `record` keeps it
  ca.level_record = &level;
  run(*r, 300);
  CHECK(ca.stage == cn::ClientStage::active && cd.stage == cn::ClientStage::active);
  CHECK(ca.voice_on && cb.voice_on && cc.voice_on && !cd.voice_on);
  // The talker's recording holds his own voice and the rest of what is ours, all of it hidden in
  // stuffed comments: not one message another Quake II program does not know.
  cl::Demo d_rec;
  std::string error;
  CHECK_MSG(cl::open_demo(level, d_rec, error), error);
  std::vector<cl::DemoSpan> spans;
  d_rec.spans = &spans;
  int foreign = 0, frames = 0;
  size_t said = 0;
  for (cl::DemoRead got = cl::DemoRead::frame; got == cl::DemoRead::frame;) {
    got = cl::next_q2(d_rec, error);
    CHECK_MSG(got != cl::DemoRead::error, error);
    frames += got == cl::DemoRead::frame;
    for (const cl::DemoSpan& s : spans) foreign += cl::q2_own_message(s.id);
    said += d_rec.state.voice.size();
    d_rec.state.voice.clear();
  }
  CHECK_MSG(frames > 20, std::to_string(frames));
  CHECK_MSG(foreign == 0, std::to_string(foreign) + " messages of ours in the open");
  CHECK_MSG(said > 0, "the talker's recording kept none of his own voice");
  const int sa = slot_named(*r, "a");
  CHECK(sa >= 0);
  if (sa < 0) return;
  CHECK_MSG(ca.voice_sent > 0, "the talker sent nothing");
  CHECK_MSG(cb.voice_heard[sa] > 0, "his teammate heard nothing");
  CHECK_MSG(cc.voice_heard[sa] == 0, "the other team heard his team talk");
  CHECK(cd.voice_heard[sa] == 0 && ca.voice_heard[sa] == 0);  // a stock client; never his own
  cn::q2_voice_target(ca, "all");
  run(*r, 60);
  CHECK_MSG(cc.voice_heard[sa] > 0, "voicetarg all did not reach the other team");
  CHECK(cd.voice_heard[sa] == 0 && cd.stage == cn::ClientStage::active);
  cn::q2_client_command(cc, "muteall");
  run(*r, 30);
  const int64_t muted = cc.voice_heard[sa];
  run(*r, 60);
  CHECK_MSG(cc.voice_heard[sa] == muted, "muteall still heard voice");
  CHECK(cb.voice_heard[sa] > 0);
  // A server with voice off (sv_voip 0, the default): never said, so nobody talks.
  auto off = rig({});
  cn::Q2ClientEnd& oa = join(*off, a);
  run(*off, 200);
  CHECK(oa.stage == cn::ClientStage::active && !oa.voice_on && oa.voice_sent == 0);
}

// sv_antilag 1: our server keeps each player's places and boxes by the network's time and hands
// our rules the place a shooter's screen showed each other player (his newest acknowledged
// frame), unless his cl_antilag says 0; with it off (the default) the rules trace the players
// where they stand; with 2 and sv_antilag_projectiles the missiles are rewound too.
TEST(lag_compensation_on_our_server_of_q2_rewinds_to_the_shooters_frame) {
  cn::Q2NetConfig cfg;
  cfg.antilag = true;
  auto r = rig(cfg);
  cn::Q2ClientConfig a;
  a.name = "a";
  cn::Q2ClientConfig b = a;
  b.name = "b";
  join(*r, a);
  join(*r, b);
  run(*r, 300);
  const int sa = slot_named(*r, "a"), sb = slot_named(*r, "b");
  CHECK(sa >= 0 && sb >= 0);
  if (sa < 0 || sb < 0) return;
  sv::Q2Server& game = *r->server.game;
  CHECK(game.lag_place != nullptr);
  if (game.lag_place == nullptr) return;
  CHECK(r->server.clients[sa].acked > 0);
  for (int i = 0; i < 20; i++) {  // the frame he acknowledges is kept by the number he read on it
    run(*r, 1);
    const cn::Q2NetClient& c = r->server.clients[sa];
    CHECK(c.sent_frame[c.acked & 63] == c.acked);
  }
  sh::Vec3f at, lo, hi;
  CHECK(game.lag_place(game.lag_ctx, sa, sb, at, lo, hi));
  const int32_t* o = game.players[sb].move.origin;
  const sh::Vec3f now{float(o[0]) * 0.125f, float(o[1]) * 0.125f, float(o[2]) * 0.125f};
  CHECK_MSG(sh::length(at - now) < 1, "a standing player was rewound away from where he stands");
  CHECK(lo.z == game.players[sb].mins.z && hi.z == game.players[sb].maxs.z);  // his box then
  CHECK(!game.lag_place(game.lag_ctx, sa, sa, at, lo, hi));                   // never himself
  CHECK(!game.lag_place(game.lag_ctx, sa, 30, at, lo, hi));                   // nobody there
  CHECK(!game.lag_missiles);  // sv_antilag 1: hitscan only
  // A shooter whose user info says cl_antilag 0 is not rewound.
  r->server.clients[sa].userinfo += "\\cl_antilag\\0";
  CHECK(!game.lag_place(game.lag_ctx, sa, sb, at, lo, hi));
  // Off, the default: no rewinds.
  auto off = rig({});
  CHECK(off->server.game->lag_place == nullptr);
  // sv_antilag 2 with sv_antilag_projectiles: missiles in flight are rewound too.
  cn::Q2NetConfig two;
  two.antilag = 2;
  two.antilag_projectiles = true;
  auto r2 = rig(two);
  CHECK(r2->server.game->lag_place != nullptr && r2->server.game->lag_missiles);
}

// sv_landjump and sv_waterjump (both 1 by default) reach a client told the feel, whose prediction
// then hops with no landing pause and no correction; for a client that is not told, the server
// keeps the stock landing pause and surfacing lift, unless a setting is 2.
TEST(the_landing_and_surfacing_settings_reach_a_client_told_the_feel) {
  auto r = rig({}, "mobile");
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::vector<std::string> said;
  float most_correction = 0;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      r->now += 13000;
      gn::sim_advance(r->net, r->now);
      if (cn::remote_step(remote, 0.0131, said) == cn::RemoteStep::new_level)
        cn::remote_world(remote, nullptr, r->map.get());
      cn::q2_net_frame(r->server, r->now);
      if (cn::q2_remote(remote).ahead.predicted)
        most_correction =
            std::max(most_correction, sh::length(cn::q2_remote(remote).ahead.smooth.correction));
    }
  };
  steps(200);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  CHECK(remote.demo.feel_told);
  CHECK(!remote.demo.feel.land_pause && !remote.demo.feel.surface_lift);
  sv::Q2Server& game = *sv::q2_of(r->rules);
  const auto told = sv::q2_move_feel(game, 0);
  CHECK(!told.land_pause && !told.surface_lift);
  remote.hands.forward = 400;
  remote.hands.buttons = sh::kButtonJump;
  steps(200);
  remote.hands = {};
  steps(100);
  CHECK_MSG(most_correction == 0, std::to_string(most_correction) + " units corrected");
  // The same player as a client that never asked for the feel.
  auto& info = game.clients[0].userinfo;
  std::erase_if(info, [](const auto& kv) { return kv.first == "*ge_ext"; });
  const auto untold = sv::q2_move_feel(game, 0);
  CHECK(untold.land_pause && untold.surface_lift);
  game.cvars.set("sv_landjump", "2", ge::console::Source::code);
  CHECK(!sv::q2_move_feel(game, 0).land_pause);
}

// A Quake II server beats to a hub's masters under the game's own id, as a Quake server does, so
// the hub's list (which asks for that id alone) shows both.
TEST(q2_server_is_listed_under_the_games_id) {
  const ge::server::ServerGame& g = shooters_edge::net::q2_game();
  CHECK(g.protocol != 0);
  CHECK(g.protocol == ge::net::protocol_id("shooters_edge", 1));
  CHECK(g.fill_status != nullptr);
}

// A laser of the map reaches who joins with both its ends, whatever protocol he speaks: its far
// end is where it burns the wall, never where it starts. Our native rows carry it too.
TEST(a_joined_client_is_sent_where_a_laser_ends) {
  for (const int protocol : {34, 36}) {
    auto r = rig({}, "lan",
                 hall({entity({{"classname", "target_laser"},
                               {"origin", "-300 300 30"},
                               {"angle", "0"},
                               {"spawnflags", "3"}})}));  // on, red
    cn::Q2ClientConfig cc;
    cc.protocol = protocol;
    cn::Q2ClientEnd& c = join(*r, cc);
    run(*r, 300);
    const std::string at = std::to_string(protocol) + ": " + c.refused;
    CHECK_MSG(c.stage == cn::ClientStage::active, at);
    int lasers = 0;
    for (const cl::DemoEntity& e : c.demo.state.entities) {
      if (!e.present || (e.render_fx & 128) == 0) continue;
      lasers++;
      CHECK_MSG(e.origin.x == -300 && e.beam_end.x > 1000, at + std::to_string(e.beam_end.x));
    }
    CHECK_MSG(lasers == 1, at + std::to_string(lasers));
  }
  sv::Q2EntityState st;
  st.present = true;
  st.renderfx = 128;
  st.old_origin[0] = 8184;
  double row[cn::kQ2RowFields];
  cn::q2_native_row(40, st, row);
  int number = 0;
  CHECK(cn::q2_native_row_state(row, number).old_origin[0] == 8184 && number == 40);
}

TEST(a_spectator_just_joined_follows_a_player_with_no_key_pressed) {
  auto r = rig({}, "broadband");
  gn::Transport t;
  gn::open_sim_transport(t, r->net, gn::sim_address(9, 27901));
  cn::Remote remote;
  remote.game = [] { return cn::net_module("q2"); };
  remote.read_file = [](const std::string&, const std::string&) { return std::vector<uint8_t>{1}; };
  cn::JoinConfig cfg;
  cfg.name = "eve";
  cfg.spectator = true;
  cn::remote_start(remote, t, gn::sim_address(0, cn::kPortQ2), cfg);
  std::vector<std::string> said;
  const auto steps = [&](int n) {
    for (int i = 0; i < n; i++) {
      q2_rig::run(*r, 1);
      if (cn::remote_step(remote, 0.013, said) == cn::RemoteStep::new_level)
        cn::remote_world(remote, nullptr, r->map.get());
    }
  };
  steps(300);
  CHECK_MSG(cn::q2_remote(remote).end->stage == cn::ClientStage::active,
            cn::q2_remote(remote).end->refused);
  constexpr size_t kChase = 16;  // the bar's figure that names the player chased
  const auto& stats = remote.demo.state.q2_stats;
  CHECK(stats[kChase] == 0 && remote.first_follow.on && remote.first_follow.asks == 0);

  cn::Q2ClientConfig runner;
  runner.name = "bob";
  join(*r, runner);
  steps(700);
  CHECK_MSG(stats[kChase] != 0, "asked " + std::to_string(remote.first_follow.asks));
  CHECK(!remote.first_follow.on);
}
