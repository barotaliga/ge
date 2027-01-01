// Tests: the window joined to a server, while it plays. Missiles are drawn between the last two
// frames; a mod's named effects reach the game's own client by name; an item taken comes with when
// it comes back; voice is heard and the microphone heard while held; the move rate and
// cl_physfps, cl_c2spps; version; rcon goes to rcon_address while not joined; showpackets,
// showdrop and cl_solid_players; a player holding backward out of a teleporter goes straight back
// in and telefrags whoever followed him; leaving ends the recording with its line.
//
// ge:summary Tests: the remote client in play: missiles, named effects, items, voice, rates, rcon
// ge:keywords test remote-client missiles named-effect item-back voice voip cl_physfps cl_c2spps
// ge:keywords rcon showpackets teleporter hold-back telefrag
// ge:skill net shooter testing

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "net/conditions.hpp"
#include "net/sim_network.hpp"
#include "quakec/file.hpp"
#include "shooter/server.hpp"
#include "shooters_edge/client/demos/match_auto.hpp"
#include "shooters_edge/client/hud/scores.hpp"
#include "shooters_edge/games/q1/net/q1_join.hpp"
#include "shooters_edge/games/q1/net/qw_mapsum.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"
#include "shooters_edge/games/q1/server/mod_match.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/games/q1/server/test_mod.hpp"
#include "shooters_edge/games/q2/net/q2_remote.hpp"
#include "shooters_edge/net/remote.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/messages.hpp"
#include "shooters_edge/server/rules_world.hpp"
#include "temp_dir.hpp"

namespace {

namespace cn = shooters_edge::net;

namespace gn = ge::net;

namespace sv = shooters_edge::server;

namespace sh = ge::shooter;

bool talk(int, int) { return true; }

// The test arena served on a LAN of the simulated network, and one remote client on it.
struct Rig {
  ge::quakec::Progs progs;
  std::unique_ptr<sv::QcServer> qc;
  sv::RulesRunner rules;  // over `qc`
  gn::SimNetwork net;
  gn::Transport st, ct, bt;
  cn::QwClientEnd other;  // a scripted player beside the window (`with_other`)
  bool with_other = false;
  bool voice = false;  // the server relays voice to everyone; the window and the other ask for it
  std::string rcon;    // the server's rcon_password ("": none)
  // Each config made as the test asks, before the server starts and the window joins.
  std::function<void(cn::ServerConfig&)> serve;
  std::function<void(cn::ClientConfig&)> join_with;
  std::function<void(sv::MapSpec&)> map_with;  // the level changed before it loads
  cn::QwServer server;
  cn::Remote remote;
  std::vector<std::string> said;
  int64_t now = 0;

  bool ours = false;         // the server plays our own rules, not the test mod
  double latency_ms = 0.25;  // one way, each direction
  bool start() {
    std::string error;
    if (!(ours ? sv::baseline_mod(progs, error) : sv::build_test_mod(progs, error))) return false;
    sv::QcServerOptions so;
    so.loop.max_edicts = 1024;
    qc = sv::make_qc_server(progs, so, error);
    if (!qc) return false;
    sv::MapSpec map;
    map.name = "arena";
    map.models = sv::arena_models();
    map.entities = sv::kArenaEntities;
    if (map_with) map_with(map);
    if (!sv::load_map(*qc, map, error)) return false;
    gn::LinkConditions lan;
    gn::conditions_preset("lan", lan);
    lan.latency_ms = latency_ms;
    lan.jitter_ms = 0;
    net = gn::make_sim_network(1, lan);
    gn::open_sim_transport(st, net, gn::sim_address(0, cn::kPortServer));
    gn::open_sim_transport(ct, net, gn::sim_address(1, cn::kPortClient));
    rules = sv::qc_runner_over(*qc);
    cn::ServerConfig sc;
    sc.voice = voice;
    sc.rcon_password = rcon;
    sc.voice_route = cn::VoiceRoute::all;
    if (serve) serve(sc);
    if (!cn::qw_start(server, rules, st, sc, error)) return false;
    cn::ClientConfig cc;
    cc.name = "window";
    cc.voice = voice;
    cc.live_mic = true;  // as the window joins: its microphone, while +voip is held
    if (join_with) join_with(cc);
    cn::remote_start(remote, ct, gn::sim_address(0, cn::kPortServer), cc);
    if (with_other) {
      gn::open_sim_transport(bt, net, gn::sim_address(2, cn::kPortClient));
      cn::ClientConfig oc;
      oc.name = "runner";
      oc.ask[cn::ExtFamily::ge] = 0;  // as a classic client: the game's own set unknown
      oc.voice = voice;
      oc.talk = talk;  // talks from his first tick when the server has voice
      cn::client_start(other, bt, gn::sim_address(0, cn::kPortServer), oc, 0);
    }
    return true;
  }
  // One server frame and one window frame of the same length; the last step's result.
  cn::RemoteStep frame() {
    now += cn::kTickUs;
    gn::sim_advance(net, now);
    cn::qw_frame(server, now);
    if (with_other) cn::client_tick(other, now);
    return cn::remote_step(remote, cn::kTickUs * 1e-6, said);
  }
  // Frames until the client plays and has drawn a level; false if it never does.
  bool join() {
    bool level = false;
    for (int f = 0; f < 800 && !(level && shooters_edge::net::q1_join(remote).end.stage ==
                                              cn::ClientStage::active);
         f++)
      if (frame() == cn::RemoteStep::new_level) level = true;
    return level && shooters_edge::net::q1_join(remote).end.stage == cn::ClientStage::active;
  }
};

}  // namespace

TEST(missiles_are_drawn_between_the_last_two_frames) {
  Rig rig;
  rig.with_other = true;
  rig.latency_ms = 5;
  CHECK(rig.start());
  CHECK(rig.join());
  for (int f = 0; f < 200; f++) rig.frame();
  // The window fires a missile now and then; the scripted player fires on its own.
  int lerped = 0, frames = 0;
  const int64_t window_us = 1000000 / 240;
  int64_t wall = rig.now;
  for (int i = 0; i < 4 * 240; i++) {
    rig.remote.hands.buttons = i % 120 < 4 ? sh::kButtonAttack : 0;
    wall += window_us;
    while (rig.now + cn::kTickUs <= wall) {
      rig.now += cn::kTickUs;
      gn::sim_advance(rig.net, rig.now);
      cn::qw_frame(rig.server, rig.now);
      cn::client_tick(rig.other, rig.now);
    }
    cn::remote_step(rig.remote, window_us * 1e-6, rig.said);
    frames++;
    if (rig.remote.lerped > 0) lerped++;
  }
  CHECK_MSG(lerped > 0, "no entity was drawn between frames in " + std::to_string(frames));
  rig.remote.lerp = false;
  for (int i = 0; i < 40; i++) rig.frame();
  CHECK(rig.remote.lerped == 0);
}

TEST(a_mods_named_effects_reach_the_game_s_own_client_by_name_and_no_classic_client) {
  Rig rig;
  rig.with_other = true;
  CHECK(rig.start());
  // The other player is a client that does not know the game's own set (a classic client's ask).
  CHECK(rig.join());
  for (int f = 0; f < 200 && rig.other.stage != cn::ClientStage::active; f++) rig.frame();
  const int me = shooters_edge::net::q1_join(rig.remote).end.playernum;
  CHECK(me >= 0 && rig.server.clients[me].ext.has(cn::ExtFamily::ge, cn::kGeNamedEffects));
  CHECK(
      shooters_edge::net::q1_join(rig.remote).end.ext.has(cn::ExtFamily::ge, cn::kGeNamedEffects));
  sv::NetEvent point;
  point.kind = sv::EventKind::point_effect;
  point.to = ~0u;
  point.origin = {64, 32, 40};
  point.values[0] = 1;
  point.values[3] = 4;
  point.text = "spark_fountain";
  sv::NetEvent trail = point;
  trail.kind = sv::EventKind::trail_effect;
  trail.values[0] = 128, trail.values[1] = 32, trail.values[2] = 48;
  trail.text = "spark_trail";
  const int64_t dropped = rig.server.counts.effects_dropped;
  rig.qc->out.events.push_back(point);
  rig.qc->out.events.push_back(trail);
  std::vector<shooters_edge::client::DemoEffect> seen;
  for (int f = 0; f < 20 && seen.size() < 2; f++) {
    rig.frame();
    for (const auto& e : rig.remote.demo.state.effects)
      if (!e.name.empty()) seen.push_back(e);
  }
  CHECK_MSG(seen.size() == 2, std::to_string(seen.size()) + " named effects read");
  if (seen.size() == 2) {
    CHECK(seen[0].kind == shooters_edge::client::DemoEffectKind::named &&
          seen[0].name == "spark_fountain" && seen[0].count == 4 && seen[0].way.x == 1.0f &&
          seen[0].at.y == 32.0f);
    CHECK(seen[1].kind == shooters_edge::client::DemoEffectKind::named_trail &&
          seen[1].name == "spark_trail" && seen[1].end.x == 128.0f && seen[1].end.z == 48.0f);
  }
  // The other client (a classic one's ask) was sent neither: both counted as dropped for it.
  CHECK_MSG(rig.server.counts.effects_dropped == dropped + 2,
            std::to_string(rig.server.counts.effects_dropped - dropped) + " dropped");
}

// An item taken (hidden by the program, its think set for its return) is told to the game's own
// client with where it lies, its model and when it comes back, so the window draws it coming back
// ahead of time; a classic client beside it is never sent the message and plays on.
TEST(an_item_taken_reaches_the_game_s_own_client_with_when_it_comes_back) {
  Rig rig;
  rig.with_other = true;
  CHECK(rig.start());
  CHECK(rig.join());
  for (int f = 0; f < 200 && rig.other.stage != cn::ClientStage::active; f++) rig.frame();
  CHECK(shooters_edge::net::q1_join(rig.remote).end.ext.has(cn::ExtFamily::ge, cn::kGeItemBack));
  sv::QcServer& q = *rig.qc;
  const auto& f = q.q.layout->f;
  // A thing of the player's model, hidden as a program hides an item it took.
  const int item = sh::spawn_edict(q.sv);
  CHECK(item > sh::kMaxClients);
  if (item <= sh::kMaxClients) return;
  const auto put = [&](int field, float v) {
    *ge::quakec::entity_field(q.q.vm, item, field) = std::bit_cast<uint32_t>(v);
  };
  const int me = shooters_edge::net::q1_join(rig.remote).end.playernum + 1;
  const int model =
      static_cast<int>(std::bit_cast<float>(*ge::quakec::entity_field(q.q.vm, me, f.modelindex)));
  CHECK(model > 0);
  put(f.modelindex, static_cast<float>(model));
  put(f.flags, 256);
  put(f.nextthink, static_cast<float>(q.sv.time) + 2.0f);
  *ge::quakec::entity_field(q.q.vm, item, f.model) = 0;    // its text emptied: hidden
  sh::Edict& ed = q.sv.edicts[static_cast<size_t>(item)];  // the loop's copy, as a frame keeps it
  ed.modelindex = model;
  ed.flags = 256;
  ed.nextthink = static_cast<float>(q.sv.time) + 2.0f;
  const shooters_edge::client::DemoItemBack* told = nullptr;
  for (int k = 0; k < 40 && told == nullptr; k++) {
    rig.frame();
    for (const auto& b : rig.remote.demo.state.items_back)
      if (b.entity == item) told = &b;
  }
  CHECK(told != nullptr);
  if (told != nullptr) {
    CHECK(told->model == model);
    const double left = told->at - rig.remote.demo.state.time;
    CHECK_MSG(left > 1.8 && left <= 2.0, std::to_string(left));
  }
  for (int k = 0; k < 20; k++) rig.frame();
  CHECK(rig.other.stage == cn::ClientStage::active);
}

TEST(the_window_hears_the_other_player_talk_and_its_microphone_is_heard_while_voip_is_held) {
  Rig rig;
  rig.with_other = true;
  rig.voice = true;
  ge::console::Console con;
  cn::add_remote_commands(con, rig.remote);
  CHECK(rig.start());
  CHECK(rig.join());
  for (int f = 0; f < 200 && rig.other.stage != cn::ClientStage::active; f++) rig.frame();
  const int me = shooters_edge::net::q1_join(rig.remote).end.playernum;
  const int other = rig.other.playernum;
  CHECK(me >= 0 && other >= 0 &&
        shooters_edge::net::q1_join(rig.remote).end.ext.has(cn::ExtFamily::x2, cn::kX2Voice));
  // A tone of a microphone, handed in every frame (13 ms of it); silent until +voip is held.
  std::vector<float> tone(static_cast<size_t>(48000 * cn::kTickUs / 1000000));
  for (size_t i = 0; i < tone.size(); i++)
    tone[i] = (i / 24) % 2 == 0 ? 0.25f : -0.25f;  // a 1 kHz square
  int64_t heard_other = 0, heard_self = 0;
  const auto run = [&](int frames) {
    for (int f = 0; f < frames; f++) {
      cn::remote_mic(rig.remote, tone);
      rig.frame();
      for (const auto& v : rig.remote.demo.state.voice)
        (v.sender == other ? heard_other : heard_self)++;
    }
  };
  run(80);
  CHECK_MSG(heard_other > 0, "the window heard no voice from the other player");
  CHECK_MSG(rig.other.voice_heard[me] == 0, "the window talked without +voip held");
  CHECK(!cn::remote_talking(rig.remote));
  con.execute("+voip");
  CHECK(cn::remote_talking(rig.remote));
  run(80);
  CHECK_MSG(rig.other.voice_heard[me] > 0, "the other player heard nothing of the window's mic");
  CHECK_MSG(heard_self == 0, std::to_string(heard_self) + " of the window's own voice played back");
  con.execute("-voip");
  const int64_t sent = shooters_edge::net::q1_join(rig.remote).end.voice_sent;
  run(20);
  CHECK(shooters_edge::net::q1_join(rig.remote).end.voice_sent == sent);
  rig.remote.voice_open = true;  // voice_mode 1 or 2: no key
  run(20);
  CHECK(shooters_edge::net::q1_join(rig.remote).end.voice_sent > sent);
  rig.remote.voice_to_all = true;
  CHECK(cn::remote_voice_route(rig.remote) == "all" && cn::remote_voice_route(rig.remote).empty());
}

TEST(the_move_rate_is_the_servers_lowered_by_cl_physfps) {
  auto c = std::make_unique<cn::QwClientEnd>();
  CHECK(cn::client_move_rate(*c) == 72);  // a server info naming no maxfps
  c->serverinfo = "\\maxfps\\77\\hostname\\x";
  CHECK(cn::client_move_rate(*c) == 77);
  c->cfg.physfps = 50;
  CHECK(cn::client_move_rate(*c) == 50);
  c->cfg.physfps = 120;  // never more than the server allows
  CHECK(cn::client_move_rate(*c) == 77);
  c->cfg.physfps = 4;  // never under 10
  CHECK(cn::client_move_rate(*c) == 10);
  c->cfg.spectator = true;  // watching: cl_physfps_spectator in its place
  c->cfg.physfps_spectator = 30;
  CHECK(cn::client_move_rate(*c) == 30);
  // At 77 a second the moves are 12 and 13 ms with the fraction carried: a second each 77.
  ge::shooter::CmdClock clock;
  clock.period = 1.0 / 77;
  int sum = 0, twelves = 0;
  for (int i = 0; i < 77; ++i) {
    const int ms = ge::shooter::next_msec(clock);
    sum += ms;
    twelves += ms == 12 ? 1 : 0;
  }
  CHECK_MSG(sum == 1000 && twelves == 1, std::to_string(sum) + " ms, " + std::to_string(twelves));
}

TEST(cl_physfps_sets_the_moves_sent_a_second_on_a_server_joined) {
  ge::console::Console con{false};
  cn::Remote r;
  cn::add_remote_commands(con, r);
  CHECK(con.cvars().find("cl_physfps")->layer == "classic");
  con.cvars().set("cl_physfps", "40", ge::console::Source::local);
  CHECK(r.physfps == 40);
  CHECK(con.cvars().find("cl_physfps_spectator")->value == "77");
}

TEST(version_prints_the_windows_own) {
  ge::console::Console con{false};
  cn::Remote r;
  cn::add_remote_commands(con, r);
  con.clear_output();
  con.execute("version");
  CHECK(!con.output().empty() &&
        con.output().back() == std::string("Version ") + cn::kProgramVersion);
}

TEST(cl_c2spps_holds_moves_back_to_its_packet_rate_never_one_with_an_impulse) {
  auto c = std::make_unique<cn::QwClientEnd>();
  CHECK(!cn::client_hold_move(*c, 1.0 / 72));  // 0: one packet a move
  c->cfg.c2spps = 24;
  int sent = 0, run = 0, longest = 0;
  for (int i = 0; i < 720; i++) {  // ten seconds of 72 moves a second
    const bool held = cn::client_hold_move(*c, 1.0 / 72);
    sent += held ? 0 : 1;
    run = held ? run + 1 : 0;
    longest = std::max(longest, run);
  }
  CHECK_MSG(sent >= 235 && sent <= 245, std::to_string(sent) + " packets in ten seconds");
  CHECK(longest == cn::kMostHeld);
  c->cfg.c2spps = 1000;  // more is 72: every move of 72 a second sent
  c->send_balance = 0;
  sent = 0;
  for (int i = 0; i < 72; i++) sent += cn::client_hold_move(*c, 1.0 / 72) ? 0 : 1;
  CHECK_MSG(sent >= 71, std::to_string(sent) + " of 72");
  // A weapon key in a move the packet would carry: never held back (three moves checked).
  c->cfg.c2spps = 10;
  c->send_balance = -0.1;
  c->held = 0;
  c->cmds[0].impulse = 7;
  CHECK(!cn::client_hold_move(*c, 1.0 / 72));
  c->cfg.c2s_impulse_backup = 2;  // only the new move and the one before checked
  CHECK(cn::client_hold_move(*c, 1.0 / 72));
}

TEST(a_window_at_cl_c2spps_sends_fewer_packets_and_the_server_still_runs_every_move) {
  Rig rig;
  CHECK(rig.start());
  CHECK(rig.join());
  ge::console::Console con{false};
  cn::add_remote_commands(con, rig.remote);
  con.cvars().set("cl_c2spps", "20", ge::console::Source::local);
  CHECK(rig.remote.c2spps == 20 && con.cvars().find("cl_c2spps")->layer == "classic");
  CHECK(con.cvars().find("cl_c2sImpulseBackup") == nullptr);  // fixed at three moves
  const shooters_edge::client::DemoState& ds = rig.remote.demo.state;
  rig.remote.view = {0, 0, 0};
  rig.frame();
  const sh::Vec3f from = ds.eye;
  const uint64_t packets = shooters_edge::net::q1_join(rig.remote).end.ch.sent;
  const int64_t held = shooters_edge::net::q1_join(rig.remote).end.moves_held;
  rig.remote.hands.forward = 400;
  for (int f = 0; f < 77; f++) rig.frame();
  rig.remote.hands.forward = 0;
  for (int f = 0; f < 20; f++) rig.frame();
  const uint64_t sent = shooters_edge::net::q1_join(rig.remote).end.ch.sent - packets;
  CHECK_MSG(sent < 60 && shooters_edge::net::q1_join(rig.remote).end.moves_held - held > 30,
            std::to_string(sent) + " packets for 98 moves");
  // The held moves rode in the next packets: the walk is as far as at a packet a move.
  const float dx = ds.eye.x - from.x;
  CHECK_MSG(dx > 100, "walked by " + std::to_string(dx));
}

TEST(rcon_goes_to_rcon_address_while_not_joined_and_its_answers_are_said) {
  Rig rig;
  rig.rcon = "pw";
  CHECK(rig.start());
  cn::remote_disconnect(rig.remote);  // not joined
  cn::Remote& r = rig.remote;
  std::string error;
  CHECK(!cn::remote_rcon(r, "", "rcon \"pw\" status", error));
  CHECK(error == "You must either be connected or set rcon_address to send rcon commands.");
  CHECK(!cn::remote_rcon(r, "sim:", "rcon \"pw\" status", error) && error == "Bad address: sim:");
  gn::open_sim_transport(rig.bt, rig.net, gn::sim_address(2, cn::kPortClient));
  r.away = std::make_unique<cn::RconAway>();
  r.away->link = &rig.bt;
  CHECK(cn::remote_rcon(r, "sim:0:27500", "rcon \"pw\" serverinfo", error));
  std::vector<std::string> lines;
  for (int f = 0; f < 40; f++) {
    rig.now += cn::kTickUs;
    gn::sim_advance(rig.net, rig.now);
    cn::qw_frame(rig.server, rig.now);
    cn::remote_rcon_step(r, static_cast<double>(rig.now) * 1e-6, lines);
  }
  CHECK_MSG(!lines.empty(), "no answer to rcon");
  std::string all;
  for (const std::string& l : lines) all += l + "\n";
  CHECK_MSG(all.find("Bad rcon_password") == std::string::npos, all);
  CHECK(r.away->until_s > 0);  // still listening
  cn::remote_rcon_step(r, static_cast<double>(rig.now) * 1e-6 + cn::kRconQuietS + 1, lines);
  CHECK(r.away->until_s < 0);  // quiet: closed
}

TEST(showpackets_showdrop_and_cl_solid_players_are_the_classic_layer_s) {
  ge::console::Console con{false};
  cn::Remote r;
  cn::add_remote_commands(con, r);
  con.cvars().set("showpackets", "3", ge::console::Source::local);
  con.cvars().set("showdrop", "1", ge::console::Source::local);
  CHECK(r.trace.packets == 3 && r.trace.drop);
  CHECK(con.cvars().find("showpackets")->layer == "classic");
  CHECK(con.cvars().find("rcon_address")->value.empty());
  con.cvars().set("cl_predict_solid", "0", ge::console::Source::local);
  CHECK(!r.solid_players);
  r.trace.print("a line");  // printed on the console
}

// Leaving the server joined (`disconnect`, or `reconnect` to watch it instead) ends the player's
// own recording with its line, never silently: `stop` after it would say there was none.
TEST(leaving_the_server_joined_ends_the_recording_with_its_line) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_remote_record_leave_test";
  ge::test::clear_dir(dir);
  for (const char* leave : {"disconnect", "reconnect"}) {
    Rig rig;
    CHECK(rig.start());
    ge::console::Console con{false};
    cn::Remote& r = rig.remote;
    cn::add_remote_commands(con, r);
    CHECK(rig.join());
    for (int f = 0; f < 30; f++) rig.frame();
    std::string error;
    const fs::path file = dir / (std::string(leave) + ".qwd");
    CHECK_MSG(cn::remote_record_open(r, file, error), error);
    for (int f = 0; f < 30; f++) rig.frame();
    con.run_now(leave);
    bool said = false;
    for (const std::string& line : con.output()) said = said || line.rfind("Recorded ", 0) == 0;
    CHECK_MSG(said, leave);
    CHECK(r.file.path.empty());
    CHECK(fs::file_size(file) > 1000);
    if (r.active) cn::remote_disconnect(r);
  }
  std::error_code ec;
  fs::remove_all(dir, ec);
}

// The arena's doorway a teleporter whose exit stands in front of it, facing away. Holding backward
// out of it is a trick players use: he goes straight back in, and whoever followed him through is
// standing on the exit when he comes out again. Our own rules must never hold him back.
TEST(holding_backward_out_of_a_teleporter_goes_back_in_and_telefrags_the_follower) {
  constexpr float kExit = 80;  // from where the mouth takes him to the exit
  Rig r;
  r.ours = true;
  r.with_other = true;
  r.latency_ms = 25;
  const std::vector<sh::BrushModel> models = sv::arena_models(true);
  ge::bsp::Map level;
  const float back = models[1].maxs.x + 16;  // where the mouth takes him, from the east
  r.map_with = [&](sv::MapSpec& map) {
    map.models = models;
    map.entities =
        "{\"classname\" \"worldspawn\"}{\"classname\" \"info_player_deathmatch\" "
        "\"origin\" \"-416 0 24\"}{\"classname\" \"info_player_deathmatch\" "
        "\"origin\" \"-416 200 24\"}{\"classname\" \"trigger_teleport\" \"model\" "
        "\"*1\" \"target\" \"far\"}{\"classname\" \"info_teleport_destination\" "
        "\"targetname\" \"far\" \"angle\" \"0\" \"origin\" \"" +
        std::to_string(static_cast<int>(back + kExit)) + " 0 0\"}";
    std::string why;
    ge::bsp::parse_entities(map.entities, &level.entities, &why);
    for (const sh::BrushModel& b : map.models) {
      ge::bsp::Model bm;
      for (int k = 0; k < 3; k++) {
        bm.mins[k] = b.mins[k];
        bm.maxs[k] = b.maxs[k];
      }
      level.models.push_back(bm);
    }
  };
  CHECK(r.start());
  CHECK(r.join());
  cn::remote_world(r.remote, &models);
  cn::remote_teleporters(r.remote, &level);
  auto& edicts = r.qc->sv.edicts;
  sh::Edict& me =
      edicts[static_cast<size_t>(shooters_edge::net::q1_join(r.remote).end.playernum) + 1];
  for (int f = 0; f < 200 && r.other.stage != cn::ClientStage::active; f++) r.frame();
  CHECK(r.other.stage == cn::ClientStage::active);
  if (r.other.stage != cn::ClientStage::active) return;
  sh::Edict& follower = edicts[static_cast<size_t>(r.other.playernum) + 1];
  r.remote.view = {0, 0, 0};
  for (int f = 0; f < 80; f++) {
    me.origin = {back + 100, 0, 25};
    me.velocity = {};
    r.frame();
  }
  r.remote.hands.forward = -400;
  // A teleport is seen as the server puts him on the exit: a jump away from the mouth.
  std::vector<int> through;
  float last = me.origin.x;
  for (int f = 0; f < 400 && through.size() < 2; f++) {
    // The follower comes through once he has left the exit.
    if (through.size() == 1 && me.origin.x < back + kExit - 40) {
      follower.origin = {back + kExit, 0, 25};
      follower.velocity = {};
      sh::link_edict(r.qc->sv, r.other.playernum + 1, false);
    }
    r.frame();
    if (me.origin.x > last + 32) through.push_back(f);
    last = me.origin.x;
  }
  CHECK_MSG(through.size() == 2, "through " + std::to_string(through.size()) + " times");
  if (through.size() < 2) return;
  const double again_s = (through[1] - through[0]) * 0.013;
  CHECK_MSG(again_s < 0.7, "back in after " + std::to_string(again_s) + " s");
  CHECK_MSG(follower.health <= 0, "the follower has " + std::to_string(follower.health));
  CHECK_MSG(me.health > 0, "he has " + std::to_string(me.health));
}

// Our own rules tell the player whose shot landed, and nobody else: the window counts a hit when it
// fires at the other player, none when it fires past him, and the other is told of none it dealt.
TEST(the_server_tells_the_shooter_his_shot_landed) {
  Rig r;
  r.ours = true;
  r.with_other = true;
  CHECK(r.start());
  CHECK(r.join());
  for (int f = 0; f < 200 && r.other.stage != cn::ClientStage::active; f++) r.frame();
  CHECK(r.other.stage == cn::ClientStage::active);
  if (r.other.stage != cn::ClientStage::active) return;
  const auto& q1 = shooters_edge::net::q1_join(r.remote);
  CHECK(q1.end.ext.has(cn::ExtFamily::ge, cn::kGeHitReports));
  CHECK(!r.server.clients[r.other.playernum].ext.has(cn::ExtFamily::ge, cn::kGeHitReports));
  const int me = q1.end.playernum + 1, him = r.other.playernum + 1;
  sv::QcServer& q = *r.qc;
  const int health = q.q.layout->f.health;
  // `aside`: how far he stands off the line the window fires along. The hits told in a second.
  const auto fire = [&](float aside) {
    r.remote.view = {0, 0, 0};
    r.remote.hands.buttons = sh::kButtonAttack;
    const int64_t before = r.remote.demo.state.hits;
    for (int f = 0; f < 80; f++) {
      for (const int e : {me, him}) {
        sh::Edict& ed = q.sv.edicts[static_cast<size_t>(e)];
        ed.origin = e == me ? sh::Vec3f{-416, 0, 25} : sh::Vec3f{-320, aside, 25};
        ed.velocity = {};
        *ge::quakec::entity_field(q.q.vm, e, health) = std::bit_cast<uint32_t>(100.0f);
        ed.health = 100;
        sh::link_edict(q.sv, e, false);
      }
      r.frame();
    }
    return r.remote.demo.state.hits - before;
  };
  fire(200);  // settled: nobody spawning, the shot of before gone
  CHECK_MSG(fire(200) == 0, "a hit told for a shot past him");
  const int64_t landed = fire(0);
  CHECK_MSG(landed >= 1 && landed <= 4, std::to_string(landed) + " hits told");
}

// A spectator who joins presses nothing: from the first join the picture is the player's own eyes,
// his place as drawn (never the spectator's body behind him) and his view, with no body of his in
// the way, and it moves every frame he does.
TEST(a_spectator_who_joins_sees_through_the_players_eyes) {
  Rig rig;
  rig.with_other = true;
  rig.latency_ms = 20;
  rig.join_with = [](cn::ClientConfig& cc) { cc.spectator = true; };
  CHECK(rig.start());
  CHECK(rig.join());
  const auto& s = rig.remote.demo.state;
  for (int f = 0; f < 200 && !s.following; f++) rig.frame();
  CHECK_MSG(s.following, "nobody was followed");
  const int him = rig.other.playernum;
  int through = 0, stood = 0, moving = 0;
  float worst = 0;
  sh::Vec3f last = s.eye;
  for (int f = 0; f < 600; f++) {
    rig.frame();
    if (!s.following || s.player != him) continue;
    through++;
    const sh::Vec3f& at = s.players[static_cast<size_t>(him)].origin;
    worst = std::max(worst, std::hypot(s.eye.x - at.x, s.eye.y - at.y));
    if (std::hypot(s.velocity.x, s.velocity.y) > 100) {
      moving++;
      if (std::hypot(s.eye.x - last.x, s.eye.y - last.y) < 0.05f) stood++;
    }
    last = s.eye;
  }
  CHECK_MSG(through > 590, "his eyes in " + std::to_string(through) + " of 600 frames");
  CHECK_MSG(worst < 0.01f, "the eye " + std::to_string(worst) + " units off him");
  CHECK_MSG(moving > 100 && stood * 20 < moving,
            "stood still in " + std::to_string(stood) + " of " + std::to_string(moving));
}
