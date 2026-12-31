// Return to Castle Wolfenstein served (games/rtcw/net/rtcw_serve.hpp,
// games/rtcw/server/rtcw_game_rules.hpp): a client of each release joins a server on a small hall,
// appears at the map's spot and walks until a crate (a brush model the level linked) stops it; the
// snapshots it is sent hold the server's player. In multiplayer it first watches from the
// intermission spot, then picks a side, a crate set on a path stands where the path takes it and
// shoves the player out of its way, and a seated character's command runs through the player move.
// A client that asks for the engine's native link is carried on it; a server set to the native
// protocol alone turns a plain one away.
//
// ge:summary Test: Return to Castle Wolfenstein served: a client joins, appears, walks into a
// ge:summary crate, picks a side in multiplayer
// ge:keywords test rtcw serve served-match rules spawn-spot brush-model team spectator walk
// ge:keywords native-link sv-protocol
// ge:skill net shooter testing
#include <algorithm>
#include <cmath>
#include <deque>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "bsp/trace.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "net/address.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move_scenarios.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/games/rtcw/net/rtcw_serve.hpp"

namespace {

namespace br = ge::bsp;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
namespace gn = ge::net;
namespace g3 = ge::gen3;
namespace sv = shooters_edge::server;

struct Mail {
  gn::Address from;
  std::vector<uint8_t> bytes;
};

// The datagrams between one server and one client, carried by hand.
struct Wire {
  gn::Address server_at = gn::loopback_v4(27960), client_at = gn::loopback_v4(27961);
  std::deque<Mail> to_server, to_client;
};

bool wire_send(void* ctx, const gn::Address& /*to*/, const uint8_t* data, size_t size) {
  auto& w = *static_cast<Wire*>(ctx);
  w.to_client.push_back({w.server_at, {data, data + size}});
  return true;
}

int wire_receive(void* ctx, uint8_t* buffer, size_t capacity, gn::Address& from) {
  auto& w = *static_cast<Wire*>(ctx);
  if (w.to_server.empty()) return -1;
  const Mail mail = std::move(w.to_server.front());
  w.to_server.pop_front();
  const size_t n = std::min(capacity, mail.bytes.size());
  std::copy_n(mail.bytes.begin(), n, buffer);
  from = mail.from;
  return int(n);
}

// A hall 1024 square with a floor at 0, a crate (brush model 1) 64 on a side at x 256, and a
// sliding door (brush model 2) at the far side, out of everyone's way.
br::Map hall_map() {
  br::BrushWorld world;
  world.models.resize(3);
  const float door_lo[3] = {-64, -420, 0}, door_hi[3] = {64, -412, 96};
  world.models[2].push_back(br::box_brush(door_lo, door_hi));
  const float floor_lo[3] = {-512, -512, -16}, floor_hi[3] = {512, 512, 0};
  world.models[0].push_back(br::box_brush(floor_lo, floor_hi));
  const float crate_lo[3] = {224, -32, 0}, crate_hi[3] = {288, 32, 64};
  world.models[1].push_back(br::box_brush(crate_lo, crate_hi));
  std::vector<uint8_t> bytes;
  std::string why;
  br::Map map;
  CHECK_MSG(br::write_brush_world(world, &bytes, &why, br::Family::v46), why);
  CHECK_MSG(br::read_bsp(bytes, &map, &why), why);
  return map;
}

constexpr const char* kEntities =
    "{\n\"classname\" \"worldspawn\"\n}\n"
    "{\n\"classname\" \"info_player_start\"\n\"origin\" \"0 0 24\"\n\"angle\" \"0\"\n}\n"
    "{\n\"classname\" \"info_player_intermission\"\n\"origin\" \"-256 0 128\"\n}\n"
    "{\n\"classname\" \"team_CTF_redplayer\"\n\"origin\" \"-128 0 "
    "24\"\n\"angle\" \"0\"\n}\n"
    "{\n\"classname\" \"func_static\"\n\"model\" \"*1\"\n}\n"
    "{\n\"classname\" \"func_door\"\n\"model\" \"*2\"\n\"angle\" \"0\"\n}\n";

template <gc::RtcwRelease kRelease>
struct Table {
  using End = cn::RtcwEndGame<kRelease>;
  br::Map map = hall_map();
  std::unique_ptr<br::BrushTracer> tracer = std::make_unique<br::BrushTracer>(map);
  Wire wire;
  gn::Transport socket;
  cn::RtcwServe<kRelease> serve;
  g3::ClientEnd<End> client;
  int64_t now_us = 1'000'000;
  int snapshots = 0;
  int8_t forward = 0;

  Table() {
    CHECK(gn::open_pipe_transport(socket, gn::DatagramPipe{wire_send, wire_receive, &wire}));
    cn::RtcwServeConfig config;
    config.host.server.max_clients = 8;
    config.rules.game_type =
        kRelease == gc::RtcwRelease::kSingle ? gc::kRtcwGameSingle : gc::kRtcwGameObjective;
    std::string error;
    CHECK_MSG(cn::rtcw_serve_open(serve, socket, config, error), error);
    CHECK_MSG(cn::rtcw_serve_level(serve, "hall", kEntities, sv::rtcw_brush_collide(*tracer), &map),
              serve.fault);
    g3::ClientConfig cc;
    cc.qport = 2001;
    cc.info = "\\name\\BJ\\rate\\25000\\snaps\\20";
    g3::client_start(client, cc, [this](const gn::Address&, std::span<const uint8_t> d) {
      wire.to_server.push_back({wire.client_at, {d.begin(), d.end()}});
    });
    g3::client_connect(client, wire.server_at, int32_t(now_us / 1000));
  }

  void run(int ms) {
    for (int t = 0; t < ms; t += 10) {
      now_us += 10'000;
      const int32_t now = int32_t(now_us / 1000);
      serve.serve_frame(now_us);
      while (!wire.to_client.empty()) {
        const Mail mail = std::move(wire.to_client.front());
        wire.to_client.pop_front();
        g3::client_receive(client, mail.from, mail.bytes, now);
        for (const g3::ClientEvent& e : client.events)
          snapshots += e.kind == g3::ClientEvent::Kind::snapshot ? 1 : 0;
        client.events.clear();
      }
      g3::client_frame(client, now);
      if (client.stage >= g3::ClientStage::primed) {
        gc::RtcwCommand move{};
        move.server_time = client.stream.newest.valid ? client.stream.newest.server_time : 0;
        move.forward_move = forward;
        g3::client_move(client, move, now);
      }
      client.events.clear();
    }
  }

  const gc::RtcwPlayerState& player() const { return serve.rules.game.clients[0]; }
};

template <gc::RtcwRelease kRelease>
void walks_into_the_crate(Table<kRelease>& t, float start_y) {
  t.forward = 127;
  t.run(3000);
  const gc::RtcwPlayerState& ps = t.player();
  CHECK(ps.move_type == gc::kRtcwMoveNormal);
  CHECK(ps.ground_entity == gc::kRtcwEntityWorld);
  CHECK(std::fabs(ps.origin[1] - start_y) < 1);
  // The crate's near face at 224, the body's half width 18 in front of it.
  CHECK_MSG(ps.origin[0] > 150 && ps.origin[0] <= 224 - gc::kRtcwBoxHalf + 0.5f,
            "the player stopped at x " + std::to_string(ps.origin[0]));
  // What the client was told is where the server holds the player.
  const gc::RtcwPlayerState& told = t.client.stream.newest.player;
  CHECK(std::fabs(told.origin[0] - ps.origin[0]) < 40);
  CHECK(t.snapshots > 40);
}

}  // namespace

TEST(a_campaign_player_appears_at_the_start_and_walks_into_a_crate) {
  Table<gc::RtcwRelease::kSingle> t;
  t.run(1500);
  CHECK(t.client.stage == g3::ClientStage::active);
  const gc::RtcwPlayerState& ps = t.player();
  CHECK(t.serve.rules.seats[0].state == sv::RtcwSeatState::kPlaying);
  CHECK(std::fabs(ps.origin[0]) < 1 && std::fabs(ps.origin[1]) < 1);
  // Nine above the spot, then down onto the floor (the capsule rests an eighth above it).
  CHECK_MSG(ps.origin[2] >= 24 && ps.origin[2] < 24.25f,
            "standing at z " + std::to_string(ps.origin[2]));
  // The crate was linked as a brush model.
  int crates = 0;
  for (const sv::RtcwEnt& e : t.serve.rules.game.ents) crates += e.r.linked && e.s.model == 1;
  CHECK(crates == 1);
  walks_into_the_crate(t, 0);
}

TEST(a_dead_players_level_goes_back_to_its_last_save_under_the_same_client) {
  Table<gc::RtcwRelease::kSingle> t;
  t.run(3000);
  sv::RtcwGameRules& r = t.serve.rules;
  CHECK(!t.serve.last_save.empty() && t.serve.saves.size() == 2);
  t.forward = 127;
  t.run(1500);
  t.forward = 0;
  const float far = t.player().origin[0];
  CHECK_MSG(far > 100, "walked to x " + std::to_string(far));
  sv::rtcw_harm(r, {.target = 0, .attacker = 0, .damage = 9000});
  CHECK(t.player().stats[gc::kRtcwStatHealth] <= 0);
  auto how = sv::RtcwLeaveNow::kNothing;
  for (int i = 0; i < 1000 && how == sv::RtcwLeaveNow::kNothing; ++i) {
    t.run(10);
    how = cn::rtcw_serve_passage(t.serve).how;
  }
  CHECK(how == sv::RtcwLeaveNow::kRestart);
  CHECK_MSG(t.serve.fault.empty(), t.serve.fault);
  CHECK(r.held && r.campaign.mission.attempts == 1);
  t.run(3000);
  CHECK(!r.held && t.client.stage == g3::ClientStage::active);
  CHECK(t.player().stats[gc::kRtcwStatHealth] > 0);
  CHECK_MSG(std::fabs(t.player().origin[0]) < 1,
            "back at x " + std::to_string(t.player().origin[0]));
  // Under way again: he walks, and the client is told where he is.
  t.forward = 127;
  t.run(1500);
  CHECK(t.player().origin[0] > 100);
  CHECK(std::fabs(t.client.stream.newest.player.origin[0] - t.player().origin[0]) < 40);
}

TEST(a_multiplayer_client_watches_until_it_picks_a_side) {
  Table<gc::RtcwRelease::kMulti> t;
  t.run(1500);
  CHECK(t.client.stage == g3::ClientStage::active);
  CHECK(t.player().move_type == gc::kRtcwMoveSpectator);
  CHECK(t.serve.rules.game.ents[0].s.type == gc::kRtcwTypeInvisible);
  g3::client_command(t.client, "team r 0 3 0 0");
  t.run(500);
  CHECK(t.serve.rules.seats[0].team == sv::kRtcwTeamAxis);
  CHECK(t.player().persistant[sv::kRtcwKeptTeam] == sv::kRtcwTeamAxis);
  CHECK(std::fabs(t.player().origin[0] + 128) < 1 && std::fabs(t.player().origin[1]) < 1);
  CHECK(t.serve.rules.game.ents[0].s.type == gc::kRtcwTypePlayer);
  walks_into_the_crate(t, 0);
}

TEST(a_crate_on_a_path_is_followed_and_the_player_walks_after_it) {
  Table<gc::RtcwRelease::kMulti> t;
  t.run(1500);
  g3::client_command(t.client, "team r 0 3 0 0");
  t.run(500);
  sv::RtcwEnt* crate = nullptr;
  for (sv::RtcwEnt& e : t.serve.rules.game.ents)
    if (e.r.linked && e.s.model == 1) crate = &e;
  CHECK(crate != nullptr);
  if (crate == nullptr) return;
  // Two hundred along x in a second, from now, then resting there.
  crate->s.pos.kind = gc::kRtcwTrLinearStop;
  crate->s.pos.time = t.serve.rules.game.level_time;
  crate->s.pos.duration = 1000;
  crate->s.pos.delta[0] = 200;
  t.run(1500);
  CHECK_MSG(std::fabs(crate->r.origin.x - 200) < 0.01f,
            "the crate stands at x " + std::to_string(crate->r.origin.x));
  t.forward = 127;
  t.run(3000);
  // The crate's near face now at 424.
  const float x = t.player().origin[0];
  CHECK_MSG(x > 300 && x <= 424 - gc::kRtcwBoxHalf + 0.5f,
            "the player stopped at x " + std::to_string(x));
}

TEST(a_seated_characters_command_runs_through_the_player_move) {
  Table<gc::RtcwRelease::kSingle> t;
  t.run(1500);
  // A character seated in slot 1 by hand, as the campaign's seat leaves one, facing +x.
  sv::RtcwGameRules& r = t.serve.rules;
  gc::RtcwPlayerState& ps = r.game.clients[1];
  ps = gc::rtcw_spawn_state({-200, 200, 40});
  ps.client = 1;
  ps.command_time = r.game.level_time;
  sv::RtcwEnt& e = r.game.ents[1];
  e.s.number = 1;
  e.s.type = gc::kRtcwTypePlayer;
  e.r.origin = {-200, 200, 40};
  e.r.mins = {-gc::kRtcwBoxHalf, -gc::kRtcwBoxHalf, -24};
  e.r.maxs = {gc::kRtcwBoxHalf, gc::kRtcwBoxHalf, 48};
  e.r.contents = gc::kRtcwBody;
  e.r.sv_flags = sv::kRtcwSvBot | sv::kRtcwSvCast;
  g3::space_link(r.space, e);
  // Its command each frame: straight ahead.
  for (int i = 0; i < 40; ++i) {
    r.game.level_time += 50;
    gc::RtcwCommand& cmd = r.campaign.cast_commands[1];
    cmd = gc::RtcwCommand{};
    cmd.server_time = r.game.level_time;
    cmd.forward_move = 127;
    r.campaign.cast_fresh[1] = true;
    sv::rtcw_rules_run_casts(r);
    CHECK(!r.campaign.cast_fresh[1]);
  }
  // Its steps are noises the others may hear; it makes none holding walk.
  CHECK(r.noises > 0);
  const int32_t noises = r.noises;
  for (int i = 0; i < 20; ++i) {
    r.game.level_time += 50;
    gc::RtcwCommand& cmd = r.campaign.cast_commands[1];
    cmd = gc::RtcwCommand{};
    cmd.server_time = r.game.level_time;
    cmd.forward_move = -127;
    cmd.buttons = gc::kRtcwButtonWalking;
    r.campaign.cast_fresh[1] = true;
    sv::rtcw_rules_run_casts(r);
  }
  CHECK(r.noises == noises);
  CHECK_MSG(ps.origin[0] > -100, "the character stands at x " + std::to_string(ps.origin[0]));
  CHECK(std::fabs(ps.origin[1] - 200) < 1);
  CHECK(ps.ground_entity == gc::kRtcwEntityWorld);
  // Its entity follows, linked where it stands, still one of the cast.
  CHECK(e.r.linked && std::fabs(e.r.origin.x - ps.origin[0]) < 0.01f);
  CHECK((e.r.sv_flags & sv::kRtcwSvCast) != 0);
  // Another of the cast seated in the slot: its move state starts afresh.
  CHECK(r.cast_owner[1] == -1);
  r.campaign.cast_in[1] = 3;
  r.game.level_time += 50;
  r.campaign.cast_commands[1] = gc::RtcwCommand{};
  r.campaign.cast_commands[1].server_time = r.game.level_time;
  r.campaign.cast_fresh[1] = true;
  sv::rtcw_rules_run_casts(r);
  CHECK(r.cast_owner[1] == 3);
  CHECK(r.cast_last[1].forward_move == 0);
  // A door the campaign leaves for the character to use after its move is used as it: it opens
  // (128 wide, 8 of lip left) and the frames carry it there.
  CHECK(r.door_parts.parts.size() == 1);
  const int32_t door = r.door_parts.parts[0].entity;
  r.campaign.uses.push_back({door, 1});
  r.game.level_time += 50;
  r.campaign.cast_commands[1].server_time = r.game.level_time;
  r.campaign.cast_fresh[1] = true;
  sv::rtcw_rules_run_casts(r);
  CHECK(r.campaign.uses.empty());
  CHECK(r.door_parts.opened == 1);
  r.campaign.cast_in[1] = -1;  // the hand-made cast is no campaign character's
  for (int i = 0; i < 60 && sv::rtcw_door_of(r.door_parts, door)->state != sv::RtcwDoorState::kOpen;
       ++i)
    t.run(100);
  CHECK(sv::rtcw_door_of(r.door_parts, door)->state == sv::RtcwDoorState::kOpen);
  CHECK(std::fabs(r.game.ents[size_t(door)].r.origin.x - 120) < 0.01f);
}

TEST(the_player_uses_the_door_ahead_and_only_within_reach) {
  Table<gc::RtcwRelease::kSingle> t;
  t.run(1500);
  sv::RtcwGameRules& r = t.serve.rules;
  int32_t door = -1;
  for (const sv::RtcwDoorPart& p : r.door_parts.parts) door = p.entity;
  CHECK(door >= 0);
  if (door < 0) return;
  gc::RtcwPlayerState& ps = r.game.clients[0];
  const auto press = [&](float y, uint8_t buttons, int8_t kick) {
    ps.origin[0] = 0, ps.origin[1] = y;
    for (const uint8_t held : {uint8_t(0), buttons}) {
      gc::RtcwCommand cmd;
      cmd.server_time = ps.command_time + 50;
      cmd.angles[1] = gc::rtcw_angle_to_short(-90) - ps.delta_angles[1];
      cmd.buttons = held;
      cmd.kick = held != 0 || buttons == 0 ? kick : int8_t(0);
      sv::rtcw_rules_move(r, 0, cmd);
    }
  };
  press(-280, gc::kRtcwButtonActivate, 0);  // 132 short of it
  CHECK(r.door_parts.opened == 0 && r.door_parts.refused == 0);
  // A foot does nothing to a sliding door, but the leg is out for a second.
  press(-360, 0, 1);
  CHECK(r.door_parts.opened == 0 && ps.persistant[sv::kRtcwKeptKick] == 2);
  sv::RtcwDoorPart& part = *sv::rtcw_door_of(r.door_parts, door);
  part.key = sv::kRtcwDoorKeyLocked;
  const int32_t before = r.noises;
  press(-360, gc::kRtcwButtonActivate | gc::kRtcwButtonWalking, 0);
  CHECK(r.door_parts.refused == 1 && r.noises == before);  // tried softly: no one hears
  press(-360, gc::kRtcwButtonActivate, 0);
  CHECK(r.door_parts.refused == 2 && r.noises == before + 1);
  part.key = sv::kRtcwDoorKeyNone;
  press(-360, gc::kRtcwButtonActivate, 0);
  CHECK(r.door_parts.opened == 1 && part.state == sv::RtcwDoorState::kOpening);
  t.run(1500);
  CHECK(ps.persistant[sv::kRtcwKeptKick] == 0);
}

TEST(a_crate_on_a_path_shoves_the_player_out_of_its_way) {
  Table<gc::RtcwRelease::kMulti> t;
  t.run(1500);
  g3::client_command(t.client, "team r 0 3 0 0");
  t.run(500);
  CHECK(std::fabs(t.player().origin[0] + 128) < 1);
  sv::RtcwEnt* crate = nullptr;
  for (sv::RtcwEnt& e : t.serve.rules.game.ents)
    if (e.r.linked && e.s.model == 1) crate = &e;
  CHECK(crate != nullptr);
  if (crate == nullptr) return;
  // Four hundred towards the player in two seconds: its far face ends at x -176.
  crate->s.pos.kind = gc::kRtcwTrLinearStop;
  crate->s.pos.time = t.serve.rules.game.level_time;
  crate->s.pos.duration = 2000;
  crate->s.pos.delta[0] = -200;
  t.run(2500);
  CHECK_MSG(std::fabs(crate->r.origin.x + 400) < 0.01f,
            "the crate stands at x " + std::to_string(crate->r.origin.x));
  const float x = t.player().origin[0];
  CHECK_MSG(x <= -176 - gc::kRtcwBoxHalf + 0.5f, "the player stands at x " + std::to_string(x));
  CHECK(std::fabs(t.player().origin[1]) < 1);
}

namespace {

// A multiplayer server on the hall over a simulated network, and one client joining it through
// the shared host's join, asking for the native link or not. Returns the client's last stage.
struct Linked {
  br::Map map = hall_map();
  std::unique_ptr<br::BrushTracer> tracer = std::make_unique<br::BrushTracer>(map);
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport socket, mine;
  std::unique_ptr<cn::RtcwMpServe> serve = std::make_unique<cn::RtcwMpServe>();
  std::unique_ptr<cn::Gen3Join<cn::RtcwMpEndGame>> join =
      std::make_unique<cn::Gen3Join<cn::RtcwMpEndGame>>();
  uint64_t snapshots = 0;

  Linked(const std::string& protocol, bool native) {
    const gn::Address at = gn::sim_address(0, 27960);
    gn::open_sim_transport(socket, net, at);
    gn::open_sim_transport(mine, net, gn::sim_address(1, 27960));
    cn::RtcwServeConfig config;
    config.host.server.max_clients = 4;
    config.host.protocol = protocol;
    config.rules.game_type = gc::kRtcwGameObjective;
    std::string error;
    CHECK_MSG(cn::rtcw_serve_open(*serve, socket, config, error), error);
    CHECK_MSG(
        cn::rtcw_serve_level(*serve, "hall", kEntities, sv::rtcw_brush_collide(*tracer), &map),
        serve->fault);
    g3::ClientConfig cc;
    cc.qport = 2002;
    cc.info = "\\name\\Blazko\\rate\\25000\\snaps\\20";
    cn::gen3_join_start(*join, mine, cc, at, native, 7, 0);
    for (int64_t now_us = 0; now_us < 3'000'000;) {
      now_us += 10'000;
      gn::sim_advance(net, now_us);
      serve->serve_frame(now_us);
      cn::gen3_join_frame(*join, now_us);
      for (const g3::ClientEvent& e : join->end.events)
        snapshots += e.kind == g3::ClientEvent::Kind::snapshot ? 1 : 0;
      join->end.events.clear();
      if (join->end.stage >= g3::ClientStage::primed) {
        gc::RtcwCommand move{};
        move.server_time = join->end.stream.newest.server_time;
        g3::client_move(join->end, move, int32_t(now_us / 1000));
      }
      cn::gen3_join_flush(*join, now_us);
    }
  }
};

}  // namespace

TEST(a_client_asking_for_the_native_link_is_carried_on_it) {
  Linked hybrid("", true);
  CHECK(hybrid.join->end.stage == g3::ClientStage::active);
  CHECK(hybrid.snapshots > 20);
  CHECK(cn::gen3_host_carried(hybrid.serve->host, 0));
  CHECK(hybrid.serve->host.offers >= 1);
  // A plain client still joins the same server on the classic wire.
  Linked plain("", false);
  CHECK(plain.join->end.stage == g3::ClientStage::active);
  CHECK(!cn::gen3_host_carried(plain.serve->host, 0));
  // A server on the native protocol alone turns the plain one away.
  Linked native_only("native", false);
  CHECK(native_only.join->end.stage != g3::ClientStage::active);
  CHECK(native_only.serve->host.refused_classic >= 1);
}
