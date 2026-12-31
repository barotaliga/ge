// Tests: the window on a changing server and through its node. A map change on the server joined
// starts the window's prediction over and drops the movers kept from the last world; team on a
// classic QuakeWorld server; on a server with sv_protocol hybrid the window joins through the node
// beside a classic player and reads entities and players off the snapshots; native rows carry a
// player's and an entity's state; a native-only server refuses a classic player; the stats words.
//
// ge:summary Tests: the remote client across map changes and through the server's node (native
// ge:summary rows)
// ge:keywords test remote-client map-change prediction movers team node hybrid native snapshot
// ge:keywords sv_protocol stats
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

  double latency_ms = 0.25;  // one way, each direction
  bool start() {
    std::string error;
    if (!sv::build_test_mod(progs, error)) return false;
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

bool said_has(const std::vector<std::string>& said, const std::string& what) {
  for (const std::string& s : said)
    if (s.find(what) != std::string::npos) return true;
  return false;
}

}  // namespace

// A level started again hands the window a new copy of the map: the movers the last prediction kept
// point into the copy let go, so none are kept over the change (the window read freed memory on
// its next prediction when a server restarted its map on `ready`).
TEST(a_new_world_drops_the_movers_kept_from_the_last_one) {
  Rig rig;
  CHECK(rig.start());
  CHECK(rig.join());
  auto old_world = std::make_unique<std::vector<sh::BrushModel>>(sv::arena_models(true));
  cn::remote_world(rig.remote, old_world.get());
  const sh::ClientModel door{&(*old_world)[1], {}, {}, 1e30f};
  rig.remote.movers_last = {door};
  rig.remote.movers_prev = {door};
  rig.remote.movers_last_level = rig.remote.movers_prev_level = rig.remote.levels;
  const std::vector<sh::BrushModel> new_world = sv::arena_models(true);
  cn::remote_world(rig.remote, &new_world);
  old_world.reset();
  CHECK(rig.remote.movers_last.empty());
  CHECK(rig.remote.movers_prev.empty());
  CHECK(rig.remote.movers_prev_level != rig.remote.levels);
  for (int f = 0; f < 77; f++) {  // a second's prediction on the new world reads only it
    rig.remote.hands.forward = 400;
    rig.frame();
  }
  CHECK(rig.remote.predicted);
}

// On a classic QuakeWorld server (no ge settings agreed) `team blue` is Quake's: the team in the
// player's user info, set by setinfo, so the server shows it to everyone; never a command it
// refuses.
TEST(team_on_a_classic_quakeworld_server_sets_the_user_info_team) {
  Rig rig;
  rig.join_with = [](cn::ClientConfig& cc) { cc.ask[cn::ExtFamily::ge] = 0; };
  CHECK(rig.start());
  CHECK(rig.join());
  CHECK(cn::remote_lobby(rig.remote, "team blue"));
  CHECK(shooters_edge::net::q1_join(rig.remote).end.cfg.team == "blue");
  for (int f = 0; f < 40; f++) rig.frame();
  const cn::QwClient* me = nullptr;
  for (const cn::QwClient& c : rig.server.clients)
    if (c.state == cn::ConnState::spawned) me = &c;
  CHECK(me != nullptr);
  if (me != nullptr)
    CHECK_MSG(ge::classic::protocol::info_get(me->userinfo, "team") == "blue", me->userinfo);
  CHECK(!said_has(rig.said, "Bad user command"));
}

// THE NATIVE LINK (M18x): on a server with sv_protocol hybrid the window joins through the server's
// node and a classic player beside it joins as before, both on the server's one port; the window's
// moves are predicted where the server puts it as on the classic road, and only its datagrams
// crossed the network sealed in the node's packets.
TEST(the_window_joins_through_the_node_beside_a_classic_player_on_one_port) {
  Rig rig;
  rig.latency_ms = 50;
  rig.with_other = true;
  rig.serve = [](cn::ServerConfig& sc) { sc.native = true; };
  rig.join_with = [](cn::ClientConfig& cc) { cc.native = true; };
  CHECK(rig.start());
  CHECK_MSG(rig.join(), "the window never played through the node");
  CHECK(shooters_edge::net::q1_join(rig.remote).end.tunnel != nullptr &&
        gn::tunnel_joined(*shooters_edge::net::q1_join(rig.remote).end.tunnel));
  CHECK(rig.server.tunnel != nullptr);
  CHECK(gn::tunnel_carried(*rig.server.tunnel, gn::sim_address(1, cn::kPortClient)));
  CHECK(!gn::tunnel_carried(*rig.server.tunnel, gn::sim_address(2, cn::kPortClient)));
  const std::vector<sh::BrushModel> models = sv::arena_models();
  cn::remote_world(rig.remote, &models);
  const int slot = shooters_edge::net::q1_join(rig.remote).end.playernum;
  std::vector<sh::Vec3f> predicted(1 << 16);
  std::vector<bool> kept(1 << 16, false);
  int compared = 0;
  float worst = 0;
  rig.remote.view = {0, 30, 0};
  for (int f = 0; f < 2 * 77; f++) {
    rig.remote.hands.forward = 400;
    rig.remote.hands.side = f % 77 < 30 ? 200 : 0;
    rig.frame();
    if (!rig.remote.predicted) continue;
    const cn::QwClientEnd& c = shooters_edge::net::q1_join(rig.remote).end;
    const uint32_t newest = c.ch.outgoing_sequence - 1;
    predicted[newest & 0xffff] = rig.remote.prediction;
    kept[newest & 0xffff] = true;
    const uint32_t acked = cn::moves_applied(c);  // the move the server stamped as applied
    if (kept[acked & 0xffff]) {
      worst = std::fmax(worst, sh::length(predicted[acked & 0xffff] - c.players[slot].origin));
      compared++;
    }
  }
  CHECK_MSG(compared > 60, "predictions compared through the node: " + std::to_string(compared));
  CHECK_MSG(worst < 1, "a prediction through the node missed by " + std::to_string(worst));
  CHECK_MSG(rig.other.stage == cn::ClientStage::active, "the classic player never played");
  const gn::TunnelStats& ts = rig.server.tunnel->stats;
  // The moves ride the node's inputs, so the window's classic datagrams go up only for what they
  // carry (reliable commands, the server's acks), at least 20 a second: two seconds' worth.
  CHECK_MSG(
      ts.carried_in > 30 && ts.carried_out > 100,
      "carried in " + std::to_string(ts.carried_in) + ", out " + std::to_string(ts.carried_out));
  CHECK(rig.server.clients[0].native_moves || rig.server.clients[1].native_moves);
  CHECK(ts.plain_in > 100);  // the classic player's
  CHECK(shooters_edge::net::q1_join(rig.remote).end.tunnel->stats.plain_out == 0);
}

// ENTITIES ON THE NODE'S SNAPSHOTS (M18x slice 3): the window through the node is sent no
// packet entities; the rockets it fires reach it on the node's snapshots, each row in its frame
// the server's own for that snapshot's tick, and its view draws them (the live recording gets the
// snapshot's entities as the packet's list), while the classic player beside it sees them in its
// packet entities.
TEST(the_window_through_the_node_reads_its_entities_off_the_snapshots) {
  Rig rig;
  rig.with_other = true;
  rig.serve = [](cn::ServerConfig& sc) { sc.native = true; };
  rig.join_with = [](cn::ClientConfig& cc) { cc.native = true; };
  CHECK(rig.start());
  CHECK_MSG(rig.join(), "the window never played through the node");
  const gn::Schema schema = cn::native_ents_schema();
  int seen = 0, other_seen = 0, drawn = 0, rows = 0, off = 0;
  for (int f = 0; f < 3 * 77; f++) {
    rig.remote.hands.buttons = f % 70 < 4 ? sh::kButtonAttack : 0;
    rig.frame();
    const cn::QwClientEnd& w = shooters_edge::net::q1_join(rig.remote).end;
    const cn::QwClientEnd& o = rig.other;
    if (o.valid_frame >= 0 && !o.ring[o.valid_frame & 63].ents.empty()) other_seen++;
    // What the window's view draws (it reads the live recording): the rockets there too.
    const auto& view = rig.remote.demo.state.entities;
    for (size_t n = sh::kMaxClients + 1; n < view.size(); n++)
      if (view[n].model != 0) {
        drawn++;
        break;
      }
    if (!w.native_ents.on || !w.native_ents.rep.has_snapshot) continue;
    const gn::ReplicateClient& rc = w.native_ents.rep;
    const gn::Snap& snap = rc.ring[rc.newest % rc.ring.size()];
    if (!snap.rows.empty()) seen++;
    for (const gn::Row& r : snap.rows) {
      double truth[gn::kMaxFields];
      if (!gn::replicate_rewind(rig.server.native_ents.rep, r.id, snap.tick * 256, truth)) continue;
      rows++;
      for (int k = 0; k < schema.fields; k++)
        if (gn::quantize(schema.spec[k], truth[k]) != r.q[k]) off++;
    }
  }
  const cn::QwClientEnd& w = shooters_edge::net::q1_join(rig.remote).end;
  CHECK(w.svc_counts[cn::svc::packetentities] == 0 &&
        w.svc_counts[cn::svc::deltapacketentities] == 0);
  CHECK_MSG(seen > 10, "frames with a rocket through the node: " + std::to_string(seen));
  CHECK_MSG(other_seen > 10, "frames with a rocket classically: " + std::to_string(other_seen));
  CHECK_MSG(drawn > 10,
            "frames whose view drew a rocket through the node: " + std::to_string(drawn));
  CHECK_MSG(rows > 10 && off == 0, std::to_string(off) + " of " + std::to_string(rows) +
                                       " rows' fields differ from the server's own");
  CHECK(w.valid_frame >= 0 && w.entities_last >= 0);
}

// Through the node the other players come on the snapshots too (qw_native_ents.hpp): the window is
// sent no playerinfo but its own, yet knows the player beside it where the server has him (on the
// eighth's grid), with his move and the time since it, and its view draws him from the recording.
TEST(the_window_through_the_node_reads_the_other_players_off_the_snapshots) {
  Rig rig;
  rig.with_other = true;
  rig.serve = [](cn::ServerConfig& sc) { sc.native = true; };
  rig.join_with = [](cn::ClientConfig& cc) { cc.native = true; };
  CHECK(rig.start());
  CHECK_MSG(rig.join(), "the window never played through the node");
  int known = 0, near = 0, drawn = 0;
  for (int f = 0; f < 3 * 77; f++) {
    rig.frame();
    const cn::QwClientEnd& w = shooters_edge::net::q1_join(rig.remote).end;
    const int other = rig.other.playernum;
    if (other < 0 || !w.player_seen[other]) continue;
    known++;
    const sh::Vec3f at = rig.server.game->sv.edicts[static_cast<size_t>(other) + 1].origin;
    if (sh::length(w.players[other].origin - at) < 40) near++;  // within a frame's run
    const auto& view = rig.remote.demo.state.players;
    if (static_cast<size_t>(other) < view.size() && view[static_cast<size_t>(other)].model != 0)
      drawn++;
  }
  const cn::QwClientEnd& w = shooters_edge::net::q1_join(rig.remote).end;
  const int other = rig.other.playernum;
  CHECK_MSG(known > 100, "frames knowing the other player: " + std::to_string(known));
  CHECK_MSG(near * 10 >= known * 9, std::to_string(near) + " of " + std::to_string(known) +
                                        " frames had him near where the server has him");
  CHECK_MSG(drawn > 100, "frames whose view drew him: " + std::to_string(drawn));
  CHECK(other >= 0 && w.players[other].has_command && w.players[other].has_msec);
  // Only his own came classically: one a frame, about the frames read.
  CHECK_MSG(w.svc_counts[cn::svc::playerinfo] <= w.full_frames + w.delta_frames + 2,
            std::to_string(w.svc_counts[cn::svc::playerinfo]) + " playerinfo for " +
                std::to_string(w.full_frames + w.delta_frames) + " frames");
}

// A player's row carries what a playerinfo tells another player, on its grid.
TEST(a_native_row_carries_a_players_state) {
  cn::PlayerState p;
  p.slot = 5;
  p.origin = {-1200.125f, 300.5f, 24};
  p.velocity = {-320, 280, -500};
  p.frame = 12;
  p.modelindex = 0;
  p.skin = 1;
  p.effects = 8;
  p.msec = 13;
  p.command.msec = 13;
  p.command.angles = {350, 90, 0};
  p.command.forward = -400;
  p.command.side = 350;
  p.command.up = 0;
  p.dead = true;
  p.onground = true;
  p.solid = false;
  p.pm = cn::PmType::fly;
  p.alpha = 128;
  p.scale = 60;
  double row[cn::kNativeRowFields];
  cn::native_player_row(p, row);
  const gn::Schema schema = cn::native_ents_schema();
  for (int f = 0; f < schema.fields; f++)
    row[f] = gn::dequantize(schema.spec[f], gn::quantize(schema.spec[f], row[f]));
  CHECK(cn::native_row_is_player(row));
  const cn::PlayerState b = cn::native_row_player(row);
  CHECK(b.slot == 5 && b.frame == 12 && b.modelindex == 0 && b.skin == 1 && b.effects == 8);
  CHECK(sh::length(b.origin - p.origin) < 0.11f && sh::length(b.velocity - p.velocity) < 0.01f);
  CHECK(b.has_msec && b.msec == 13 && b.has_command && b.command.msec == 13);
  CHECK(b.command.forward == -400 && b.command.side == 350 && b.command.up == 0);
  CHECK(std::fabs(b.command.angles.x - 350) < 0.01f && std::fabs(b.command.angles.y - 90) < 0.01f);
  CHECK(b.dead && !b.gib && b.onground && !b.solid && b.pm == cn::PmType::fly);
  CHECK(b.alpha == 128 && b.scale == 60);
  cn::EntityState st;
  st.number = 40;
  cn::native_row(st, row);
  CHECK(!cn::native_row_is_player(row));
}

// A row carries every value of an entity's classic state, on its grid.
TEST(a_native_row_carries_an_entitys_whole_state) {
  cn::EntityState st;
  st.number = 700;
  st.modelindex = 300;
  st.frame = 17;
  st.colormap = 3;
  st.skin = 2;
  st.effects = 0x1234;
  st.alpha = 128;
  st.scale = 40;
  st.colormod[0] = 10, st.colormod[1] = 200, st.colormod[2] = 255;
  st.origin = {-3000.5f, 1234.0625f, 9000.25f};
  st.angles = {10, 270, 359};
  double row[cn::kNativeRowFields];
  cn::native_row(st, row);
  const gn::Schema schema = cn::native_ents_schema();
  for (int f = 0; f < schema.fields; f++)
    row[f] = gn::dequantize(schema.spec[f], gn::quantize(schema.spec[f], row[f]));
  const cn::EntityState back = cn::native_row_state(row);
  CHECK(back.number == 700 && back.modelindex == 300 && back.frame == 17 && back.colormap == 3);
  CHECK(back.skin == 2 && back.effects == 0x1234 && back.alpha == 128 && back.scale == 40);
  CHECK(back.colormod[0] == 10 && back.colormod[1] == 200 && back.colormod[2] == 255);
  CHECK(sh::length(back.origin - st.origin) < 0.11f);  // the eighth's half, on two axes
  CHECK(std::fabs(back.angles.y - 270) < 0.01f && std::fabs(back.angles.z - 359) < 0.01f);
}

// sv_protocol native: the window joins through the node and a classic player is refused, told in
// a game's words that the server takes only Shooter's Edge on its own protocol.
TEST(a_native_only_server_takes_the_window_and_refuses_a_classic_player) {
  Rig rig;
  rig.with_other = true;
  rig.serve = [](cn::ServerConfig& sc) {
    sc.native = true;
    sc.native_only = true;
  };
  rig.join_with = [](cn::ClientConfig& cc) { cc.native = true; };
  CHECK(rig.start());
  CHECK_MSG(rig.join(), "the window never played through the node");
  CHECK(shooters_edge::net::q1_join(rig.remote).end.tunnel != nullptr &&
        gn::tunnel_joined(*shooters_edge::net::q1_join(rig.remote).end.tunnel));
  for (int f = 0; f < 77 && rig.other.stage != cn::ClientStage::dropped; f++) rig.frame();
  CHECK_MSG(
      rig.other.stage == cn::ClientStage::dropped,
      std::string("the classic player was not refused: ") + cn::client_stage_name(rig.other.stage));
  CHECK_MSG(rig.other.refused.find("Shooter's Edge") != std::string::npos, rig.other.refused);
}

// A window that asks for the node on a server without it joins the classic way, at once.
TEST(the_window_joins_classically_where_the_server_offers_no_node) {
  Rig rig;
  rig.join_with = [](cn::ClientConfig& cc) { cc.native = true; };
  CHECK(rig.start());
  CHECK(rig.join());
  CHECK(shooters_edge::net::q1_join(rig.remote).end.tunnel == nullptr);
}

// Typed plainly in the window, the stats words go to our own QuakeWorld server (it agreed the ge
// set's settings bit), and stay with the window on another server, as any unknown word does.
TEST(the_stats_words_go_to_our_own_server_alone) {
  cn::Remote r;
  r.active = true;
  r.joined = &shooters_edge::net::q1_net_module;  // a QuakeWorld server joined
  CHECK(!cn::remote_rules_word(r, "stats"));
  shooters_edge::net::q1_join(r).end.ext[cn::ExtFamily::ge] |= cn::kGeSettings;
  CHECK(cn::remote_rules_word(r, "stats"));
  CHECK(cn::remote_rules_word(r, "teamstats"));
  CHECK(cn::remote_rules_word(r, "laststats"));
  CHECK(!cn::remote_rules_word(r, "bogusword"));
}
