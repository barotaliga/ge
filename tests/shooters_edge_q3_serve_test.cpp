// Quake III Arena served: the rules behind the server end, clients joining over the simulated
// network and playing a match on the scripted hall.
//
// ge:summary Tests Quake III Arena served: a match played by joined clients, restarts, sight
// ge:keywords q3 serve test match late-join leave restart sight areas visibility
// ge:skill net shooter
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "gen3/oob.hpp"
#include "net/address.hpp"
#include "net/sim_network.hpp"
#include "net/transport.hpp"
#include "shooters_edge/games/q3/net/q3_brush_collide.hpp"
#include "shooters_edge/games/q3/net/q3_serve.hpp"
#include "shooters_edge/games/q3/net/q3_serve_level.hpp"
#include "shooters_edge/games/q3/net/q3_serve_trial.hpp"
#include "shooters_edge/games/q3/net/q3_sight.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"

using namespace shooters_edge::net;

TEST(a_match_is_served_to_clients_of_both_kinds) {
  Q3ServeTrialOptions o;
  o.seconds = 12;
  o.restart_s = -1;
  o.leave_s = -1;
  const Q3ServeTrialReport r = run_q3_serve_trial(o);
  CHECK(r.ok);
  CHECK(r.faults == 0);
  CHECK(r.fault.empty());
  CHECK(r.clients.size() == 4);
  for (const Q3ServeTrialClient& c : r.clients) {
    CHECK(c.active);
    CHECK(c.snapshots > 100);
    CHECK(c.most_entities > 0);
    CHECK(c.texts_differ == 0);
  }
  CHECK(r.clients[0].carried);
  CHECK(!r.clients[1].carried);
  // Twenty frames a second of the rules, after the four that settle the level.
  CHECK(r.frames >= 4 + 12 * 20 - 1 && r.frames <= 4 + 12 * 20 + 1);
  CHECK(r.kills > 0);
}

TEST(a_late_client_joins_a_match_under_way) {
  Q3ServeTrialOptions o;
  o.seconds = 10;
  o.late_s = 5;
  o.restart_s = -1;
  o.leave_s = -1;
  const Q3ServeTrialReport r = run_q3_serve_trial(o);
  CHECK(r.ok && r.faults == 0);
  CHECK(r.clients[3].active_s > 5);
  CHECK(r.clients[3].active);
  CHECK(r.clients[3].texts_differ == 0);
}

TEST(a_client_that_leaves_is_gone_from_the_rules) {
  Q3ServeTrialOptions o;
  o.seconds = 10;
  o.leave_s = 5;
  o.restart_s = -1;
  const Q3ServeTrialReport r = run_q3_serve_trial(o);
  CHECK(r.ok && r.faults == 0);
  CHECK(r.clients[1].left);
  CHECK(r.clients[0].active && r.clients[2].active);
}

TEST(a_restart_keeps_everyone_in_and_tells_them_once) {
  Q3ServeTrialOptions o;
  o.seconds = 12;
  o.restart_s = 6;
  o.leave_s = -1;
  const Q3ServeTrialReport r = run_q3_serve_trial(o);
  CHECK(r.ok && r.faults == 0);
  CHECK(r.restarts == 1);
  for (const Q3ServeTrialClient& c : r.clients) {
    CHECK(c.active);
    CHECK(c.restarts_told == 1);
  }
}

TEST(a_match_holds_on_a_lossy_link_and_replays_to_the_bit) {
  Q3ServeTrialOptions o;
  o.preset = "wifi";
  o.seconds = 12;
  const Q3ServeTrialReport a = run_q3_serve_trial(o), b = run_q3_serve_trial(o);
  CHECK(a.ok && a.faults == 0);
  CHECK(a.digest == b.digest);
  o.seed = 2;
  CHECK(run_q3_serve_trial(o).digest != a.digest);
}

TEST(with_no_map_everything_is_seen_and_no_area_is_hidden) {
  Q3Sight sight;
  q3_sight_start(sight, nullptr);
  const Q3Eye eye = q3_sight_eye(sight, {0, 0, 0});
  const Q3Reach reach = q3_sight_reach(sight, {-1, -1, -1}, {1, 1, 1});
  CHECK(q3_sight_sees(sight, eye, reach));
  uint8_t mask[32];
  for (uint8_t& b : mask) b = 0xff;
  CHECK(q3_sight_show(sight, eye, mask) == 1);
  CHECK(mask[0] == 0);
}

namespace {

// The fixture halls as a version 46 map: a hall, a side room, a corridor and a vault, each a
// cluster, joined by doorways.
ge::bsp::Map halls() {
  ge::bsp::Map map;
  std::string error;
  std::vector<uint8_t> bytes;
  CHECK(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v46, &bytes, &error));
  CHECK(ge::bsp::read_bsp(bytes, &map, &error));
  return map;
}

const ge::shooter::Vec3f kInHall = {256, 192, 64}, kInSideRoom = {700, 256, 64},
                         kInVault = {544, 672, 64};

Q3Reach box_at(const Q3Sight& sight, ge::shooter::Vec3f p) {
  return q3_sight_reach(sight, {p.x - 16, p.y - 16, p.z - 24}, {p.x + 16, p.y + 16, p.z + 32});
}

}  // namespace

TEST(an_eye_sees_its_own_room_and_not_one_the_map_hides) {
  const ge::bsp::Map map = halls();
  Q3Sight sight;
  q3_sight_start(sight, &map);
  const Q3Eye hall = q3_sight_eye(sight, kInHall);
  CHECK(hall.cluster >= 0);
  CHECK(q3_sight_sees(sight, hall, box_at(sight, kInHall)));
  // Whatever the map's rows say of two rooms, the sight says the same.
  for (const ge::shooter::Vec3f other : {kInSideRoom, kInVault}) {
    const Q3Eye there = q3_sight_eye(sight, other);
    CHECK(there.cluster >= 0 && there.cluster != hall.cluster);
    CHECK(q3_sight_sees(sight, hall, box_at(sight, other)) ==
          ge::bsp::cluster_sees(map, hall.cluster, there.cluster));
  }
  // The side room and the vault have no line between them.
  const Q3Eye side = q3_sight_eye(sight, kInSideRoom);
  CHECK(!q3_sight_sees(sight, side, box_at(sight, kInVault)));
  // A box outside the map is nowhere.
  CHECK(!q3_sight_reach(sight, {9000, 9000, 9000}, {9010, 9010, 9010}).clusters);
}

TEST(a_shut_door_hides_the_area_behind_it_and_two_doors_count) {
  ge::bsp::Map map = halls();
  // Each cluster its own area: every doorway is then a door between two areas.
  for (ge::bsp::Leaf& leaf : map.leaves) leaf.area = leaf.cluster;
  Q3Sight sight;
  q3_sight_start(sight, &map);
  const Q3Eye hall = q3_sight_eye(sight, kInHall);
  const Q3Reach door = box_at(sight, {528, 192, 64});  // in the east doorway
  CHECK(hall.area >= 0);
  CHECK(door.area >= 0);
  // Shut: the hall sees its own area and nothing else, whatever the clusters' rows say.
  CHECK(q3_sight_sees(sight, hall, box_at(sight, kInHall)));
  CHECK(!q3_sight_joined(sight, hall.area, door.area) || hall.area == door.area);
  uint8_t mask[32];
  const auto hidden = [&](int32_t area) {
    for (uint8_t& b : mask) b = 0xff;
    q3_sight_show(sight, hall, mask);
    return ((mask[area >> 3] >> (area & 7)) & 1) != 0;
  };
  const int32_t behind = hall.area == door.area ? door.area2 : door.area;
  CHECK(behind >= 0 && behind != hall.area);
  CHECK(!hidden(hall.area));
  CHECK(hidden(behind));
  // Two doors open between the pair, then one shuts: still joined; the second shuts: apart.
  q3_sight_join(sight, hall.area, behind, true);
  q3_sight_join(sight, hall.area, behind, true);
  CHECK(!hidden(behind));
  q3_sight_join(sight, hall.area, behind, false);
  CHECK(q3_sight_joined(sight, hall.area, behind));
  q3_sight_join(sight, hall.area, behind, false);
  CHECK(!q3_sight_joined(sight, hall.area, behind));
  CHECK(hidden(behind));
  // A door shut more often than opened does not count below nothing.
  q3_sight_join(sight, hall.area, behind, false);
  q3_sight_join(sight, hall.area, behind, true);
  CHECK(q3_sight_joined(sight, hall.area, behind));
}

TEST(a_view_holds_what_the_flags_and_the_eye_allow_in_number_order) {
  namespace sv = shooters_edge::server;
  namespace gn = ge::net;
  std::string error;
  std::unique_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
  CHECK(hall != nullptr);
  // The rules play in their hall; what is seen is decided on the fixture halls' rooms, where
  // the entities below are put by hand.
  const ge::bsp::Map rooms = halls();
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport socket;
  gn::open_sim_transport(socket, net, gn::sim_address(0, 27960));
  auto serve = std::make_unique<Q3Serve>();
  Q3ServeConfig config;
  config.host.server.max_clients = 4;
  CHECK(q3_serve_open(*serve, socket, config, error));
  CHECK(q3_serve_level(*serve, "hall", sv::q3_scenario_entities(),
                       sv::q3_brush_collide(*hall->tracer), &rooms));
  sv::Q3Game& g = *serve->game;
  for (int n = 0; n < 2; n++) {
    g.user_info[n] = "\\name\\P" + std::to_string(n);
    CHECK(sv::q3_client_connect(g, n, true, false).empty());
    sv::q3_client_begin(g, n);
  }
  const auto put = [&](int number, ge::shooter::Vec3f p) {
    sv::Q3Ent& e = g.ents[number];
    e.r.linked = true;
    e.r.absmin = {p.x - 16, p.y - 16, p.z - 24};
    e.r.absmax = {p.x + 16, p.y + 16, p.z + 32};
    e.r.link_count++;
    g.level.entity_count = std::max(g.level.entity_count, number + 1);
  };
  const auto eye_at = [&](ge::shooter::Vec3f p) {
    g.clients[0].ps.origin[0] = p.x;
    g.clients[0].ps.origin[1] = p.y;
    g.clients[0].ps.origin[2] = p.z;
  };
  Q3View view;
  const auto has = [&](int number) {
    CHECK(q3_serve_view(*serve, 0, view));
    for (size_t i = 1; i < view.entities.size(); i++)
      CHECK(view.entities[i - 1].number < view.entities[i].number);
    for (const Q3EntityState& e : view.entities)
      if (e.number == number) return true;
    return false;
  };
  // Every entity of the level out of the way, so only the ones put here count.
  for (int n = 0; n < g.level.entity_count; n++) g.ents[n].r.sv_flags |= sv::kQ3SvNoClient;
  const int other = 1, thing = 900, window = 901;
  g.ents[other].r.sv_flags = 0;
  g.ents[0].r.sv_flags = 0;
  eye_at(kInSideRoom);
  put(0, kInSideRoom);

  // His own player is never sent; another in his room is; one the map hides is not.
  put(other, kInSideRoom);
  CHECK(has(other));
  CHECK(!has(0));
  put(other, kInVault);
  CHECK(!has(other));
  // A slot freed and used again counts its links from nothing: the next thing in it (one shot's
  // line after another's) is judged by where it is, not by where the last one was.
  g.ents[other].r.link_count = 0;
  put(other, kInSideRoom);
  CHECK(has(other));
  g.ents[other].r.link_count = 0;
  put(other, kInVault);
  CHECK(!has(other));
  // Flagged for everyone, it is sent from anywhere.
  g.ents[other].r.sv_flags = sv::kQ3SvBroadcast;
  CHECK(has(other));
  // For nobody; for one client alone; for all but one.
  put(other, kInSideRoom);
  g.ents[other].r.sv_flags = sv::kQ3SvNoClient;
  CHECK(!has(other));
  g.ents[other].r.sv_flags = sv::kQ3SvSingleClient;
  g.ents[other].r.single_client = 1;
  CHECK(!has(other));
  g.ents[other].r.single_client = 0;
  CHECK(has(other));
  g.ents[other].r.sv_flags = sv::kQ3SvNotSingleClient;
  CHECK(!has(other));
  g.ents[other].r.single_client = 1;
  CHECK(has(other));
  // For the clients whose bits are in the mask: client 0's bit is the lowest.
  g.ents[other].r.sv_flags = sv::kQ3SvClientMask;
  g.ents[other].r.single_client = 0b10;
  CHECK(!has(other));
  g.ents[other].r.single_client = 0b11;
  CHECK(has(other));

  // A portal's surface in his room shows what its far point sees.
  g.ents[other].r.sv_flags = 0;
  put(thing, kInVault);
  g.ents[thing].r.sv_flags = 0;
  CHECK(!has(thing));
  put(window, kInSideRoom);
  sv::Q3Ent& w = g.ents[window];
  w.r.sv_flags = sv::kQ3SvPortal;
  w.s.origin[0] = kInSideRoom.x, w.s.origin[1] = kInSideRoom.y, w.s.origin[2] = kInSideRoom.z;
  w.s.origin2[0] = kInVault.x, w.s.origin2[1] = kInVault.y, w.s.origin2[2] = kInVault.z;
  CHECK(has(thing));
  CHECK(view.eyes == 2);
  CHECK(has(window) && has(other));
  // With a range, only from within it.
  w.s.generic1 = 64;
  eye_at({kInSideRoom.x + 100, kInSideRoom.y, kInSideRoom.z});
  CHECK(!has(thing));
  CHECK(view.eyes == 1);
  w.s.generic1 = 400;
  CHECK(has(thing));
}

TEST(a_real_clocks_uneven_passes_lose_no_time_and_no_snapshot) {
  namespace sv = shooters_edge::server;
  namespace gn = ge::net;
  std::string error;
  std::unique_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
  CHECK(hall != nullptr);
  gn::SimNetwork net = gn::make_sim_network(1, {});
  const gn::Address at = gn::sim_address(0, 27960);
  gn::Transport socket, mine;
  gn::open_sim_transport(socket, net, at);
  gn::open_sim_transport(mine, net, gn::sim_address(1, 27960));
  auto serve = std::make_unique<Q3Serve>();
  Q3ServeConfig config;
  config.host.server.max_clients = 2;
  CHECK(q3_serve_open(*serve, socket, config, error));
  CHECK(q3_serve_level(*serve, "hall", sv::q3_scenario_entities(),
                       sv::q3_brush_collide(*hall->tracer), &hall->map));
  const int32_t started = serve->time;
  auto join = std::make_unique<Q3Join>();
  Q3ClientConfig cc;
  cc.info = "\\name\\Uneven\\rate\\25000\\snaps\\20";
  q3_join_start(*join, mine, cc, at, false, 7, 0);
  // Passes of 1.3 and 1.9 ms, as a loop that sleeps a millisecond makes them: every frame of
  // the rules lands a little off its time.
  int64_t now_us = 0, active_us = -1;
  uint64_t at_active = 0;
  int32_t next_move = 0, snapshot_ms = 0;
  for (int pass = 0; now_us < 6'000'000; pass++) {
    now_us += pass % 2 ? 1300 : 1900;
    const int32_t now = int32_t(now_us / 1000);
    gn::sim_advance(net, now_us);
    q3_serve_frame(*serve, now_us);
    q3_join_frame(*join, now_us);
    for (const Q3ClientEvent& e : join->end.events)
      if (e.kind == Q3ClientEvent::Kind::snapshot) snapshot_ms = now;
    join->end.events.clear();
    if (join->end.stage >= Q3ClientStage::primed && now >= next_move) {
      next_move = now + 10;
      q3_client_move(join->end, q3_scripted_move(join->end, 0, now, snapshot_ms, true), now);
    }
    q3_join_flush(*join, now_us);
    if (active_us < 0 && join->end.stage == Q3ClientStage::active) {
      active_us = now_us;
      at_active = join->end.snapshots;
    }
  }
  // Six seconds of clock are six seconds of level, to within a frame.
  CHECK(serve->time - started >= 5950 && serve->time - started <= 6000);
  // A snapshot with every frame of the rules once in the game: none put off a frame.
  CHECK(active_us >= 0);
  const int64_t frames_in = (6'000'000 - active_us) / 50'000;
  const int64_t got = int64_t(join->end.snapshots - at_active);
  CHECK(got >= frames_in - 2 && got <= frames_in + 1);
  // His ping is the time to the first packet that names a snapshot (his moves are 10 ms
  // apart), not to the last one before the next snapshot, a frame later.
  CHECK(serve->game->clients[0].ps.ping < 35);
}

// A restart asked by name waits five seconds with the count told on the warm-up's clock, or the
// seconds named; none, or a server that opens its matches with a warm-up, restarts at once.
// A player flagged against the server info is told none of its changes; the others are.
TEST(a_player_flagged_against_the_server_info_is_not_told_its_changes) {
  Q3ServerEnd end;
  end.slots.resize(3);
  end.slots[0].state = end.slots[1].state = Q3SlotState::primed;
  q3_server_set_string(end, kQ3CsServerInfo, "\\sv_hostname\\Arena", 0b01);
  CHECK(end.slots[0].command_sequence == 0);
  CHECK(end.slots[1].command_sequence == 1);
  CHECK(end.slots[2].command_sequence == 0);                           // not in the game
  CHECK(end.game.strings[kQ3CsServerInfo] == "\\sv_hostname\\Arena");  // kept for game states
}

TEST(a_restart_asked_by_name_counts_down_first) {
  namespace sv = shooters_edge::server;
  namespace gn = ge::net;
  std::string error;
  std::unique_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
  CHECK(hall != nullptr);
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport socket;
  gn::open_sim_transport(socket, net, gn::sim_address(0, 27960));
  auto serve = std::make_unique<Q3Serve>();
  Q3ServeConfig config;
  CHECK(q3_serve_open(*serve, socket, config, error));
  CHECK(q3_serve_level(*serve, "hall", sv::q3_scenario_entities(),
                       sv::q3_brush_collide(*hall->tracer), &hall->map));
  int64_t now_us = 0;
  const auto run = [&](int ms) {
    for (const int64_t until = now_us + int64_t(ms) * 1000; now_us < until;) {
      now_us += 10'000;
      gn::sim_advance(net, now_us);
      q3_serve_frame(*serve, now_us);
    }
  };
  run(500);
  const std::string& count = serve->game->config[sv::kQ3CsWarmup];
  CHECK(serve->restarts == 0 && count.empty());
  q3_serve_console(*serve, "map_restart");
  CHECK(serve->restarts == 0 && serve->restart_at == serve->time + 5000);
  CHECK(count == std::to_string(serve->restart_at));
  q3_serve_console(*serve, "map_restart 1");  // one waits already
  run(4800);
  CHECK(serve->restarts == 0);
  run(400);
  CHECK(serve->restarts == 1 && serve->restart_at == 0 && count.empty());
  q3_serve_console(*serve, "map_restart 2");
  run(1900);
  CHECK(serve->restarts == 1);
  run(300);
  CHECK(serve->restarts == 2);
  q3_serve_console(*serve, "map_restart 0");
  CHECK(serve->restarts == 3);
  serve->game->set.do_warmup = true;
  q3_serve_console(*serve, "map_restart");
  CHECK(serve->restarts == 4 && serve->restart_at == 0);
}

TEST(a_level_is_read_out_of_a_map_file_and_another_games_is_refused) {
  namespace br = ge::bsp;
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v46, &bytes, &error));
  Q3ServeLevel level;
  CHECK(q3_serve_read_level(bytes, "halls", level, error));
  CHECK(level.name == "halls");
  CHECK(level.tracer != nullptr && level.tracer->rules() == br::TraceRules::q3);
  CHECK(!level.map.entity_text.empty());
  // The collision answers through the game's seam: a point in the hall is free, and so
  // is a step across it.
  CHECK(level.collide.contents(level.collide.ctx, kInHall, 0, {}, {}) == 0);
  CHECK(level.collide
            .sweep(level.collide.ctx, kInHall, {kInHall.x - 64, kInHall.y, kInHall.z}, {}, {}, 0,
                   {}, {}, -1)
            .fraction == 1);

  std::vector<uint8_t> other;
  CHECK(br::write_bsp(br::sample_fixture(), br::Family::v38, &other, &error));
  Q3ServeLevel refused;
  error.clear();
  CHECK(!q3_serve_read_level(other, "halls", refused, error));
  CHECK(error.find("not a Quake III Arena map") != std::string::npos);
  const uint8_t junk[16] = {1, 2, 3};
  CHECK(!q3_serve_read_level(junk, "junk", refused, error));
}

// Return to Castle Wolfenstein's maps are of the same family: refused like any other game's, and
// with classic remix on played in these rules' words, its script heard.
TEST(a_return_to_castle_wolfenstein_map_is_played_only_with_the_remix) {
  namespace br = ge::bsp;
  br::BrushWorld w;
  w.models.resize(3);
  const float lo[3] = {-512, -512, -16}, hi[3] = {512, 512, 0};
  const float gate_lo[3] = {64, 0, 0}, gate_hi[3] = {128, 64, 96};
  w.models[0].push_back(br::box_brush(lo, hi, 1, "textures/hall/floor"));
  for (size_t m = 1; m < 3; m++)
    w.models[m].push_back(br::box_brush(gate_lo, gate_hi, 1, "textures/hall/floor"));
  const auto put = [&](std::vector<std::pair<std::string, std::string>> pairs) {
    br::Entity e;
    e.pairs = std::move(pairs);
    w.entities.push_back(std::move(e));
  };
  put({{"classname", "team_CTF_redspawn"}, {"origin", "0 0 24"}});
  put({{"classname", "weapon_mp40"}, {"origin", "200 200 15"}});
  put({{"classname", "func_door"}, {"model", "*1"}, {"angle", "90"}});
  put({{"classname", "func_static"}, {"model", "*2"}, {"scriptname", "wreck"}});
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error, br::Family::v46), error);
  bytes[4] = 47;  // the version, after the four letters
  Q3ServeLevel level;
  CHECK(!q3_serve_read_level(bytes, "yard", level, error));
  CHECK(error.find("not a Quake III Arena map") != std::string::npos);
  CHECK_MSG(q3_serve_read_level(bytes, "yard", level, error, true, "wreck { spawn { remove } }"),
            error);
  const std::string& text = level.map.entity_text;
  CHECK(level.remixed && text.find("info_player_deathmatch") != std::string::npos);
  CHECK(text.find("func_door") != std::string::npos);
  CHECK(text.find("func_static") == std::string::npos);
  CHECK(text.find("weapon_mp40") == std::string::npos && text.find("weapon_") != std::string::npos);
}

// The server info carries the match's phase as `status`, in the words every game's server says it
// (Standby, Countdown, In progress, End), told again as it moves: a client records the match on
// its own from it (client/demos/match_auto.hpp), and a stock client passes a key it does not know.
TEST(the_server_info_says_the_match_s_phase_as_it_moves) {
  namespace sv = shooters_edge::server;
  namespace gn = ge::net;
  std::string error;
  std::unique_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
  CHECK(hall != nullptr);
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport socket;
  gn::open_sim_transport(socket, net, gn::sim_address(0, 27960));
  auto serve = std::make_unique<Q3Serve>();
  Q3ServeConfig config;
  config.host.server.max_clients = 2;
  config.rules.do_warmup = true;
  CHECK(q3_serve_open(*serve, socket, config, error));
  CHECK(q3_serve_level(*serve, "hall", sv::q3_scenario_entities(),
                       sv::q3_brush_collide(*hall->tracer), &hall->map));
  const auto status = [&serve] {
    return ge::gen3::packet_info_value(serve->host.end.game.strings[kQ3CsServerInfo], "status");
  };
  int64_t now_us = 0;
  const auto run = [&](int frames) {
    for (int i = 0; i < frames; i++) q3_serve_frame(*serve, now_us += 50'000);
  };
  run(4);
  CHECK_MSG(status() == "Standby", status());  // the warm-up waits for players
  serve->game->level.warmup_time = 0;          // the rules start the match
  run(2);
  CHECK_MSG(status() == "In progress", status());
  CHECK(q3_serve_phase(*serve) == ge::server::LobbyPhase::match);
}

// sv_ruleset: whoever comes in keeps to the ruleset, a watcher too (they may take a side without
// connecting again); one already in is not asked again at the next map; the server info names it.
TEST(a_competition_server_refuses_whoever_keeps_another_ruleset) {
  namespace sv = shooters_edge::server;
  std::string error;
  std::unique_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
  CHECK(hall != nullptr);
  ge::net::SimNetwork net = ge::net::make_sim_network(1, {});
  ge::net::Transport socket;
  ge::net::open_sim_transport(socket, net, ge::net::sim_address(0, 27960));
  auto serve = std::make_unique<Q3Serve>();
  Q3ServeConfig config;
  config.ruleset = "competition";
  CHECK(q3_serve_open(*serve, socket, config, error));
  CHECK(q3_serve_level(*serve, "hall", sv::q3_scenario_entities(),
                       sv::q3_brush_collide(*hall->tracer), &hall->map));
  CHECK(serve->rules_connect(0, "\\name\\a", true)
            .starts_with("This server requires the competition ruleset."));
  CHECK(!serve->rules_connect(0, "\\name\\a\\team\\spectator", true).empty());
  CHECK(serve->rules_connect(0, "\\name\\a\\rsn\\competition", true).empty());
  CHECK(serve->rules_connect(0, "\\name\\a", false).empty());
  CHECK(ge::gen3::packet_info_value(serve->host.end.game.strings[kQ3CsServerInfo], "ruleset") ==
        "competition");
}

// The menu's pause: a window on this machine that says its menu is up stands the match while it
// is the only person in, as a game of one's own does; a second person in runs it again, and the
// one who asked leaving or shutting the menu lets it go.
TEST(a_window_here_stands_the_match_under_its_menu_only_while_alone) {
  namespace sv = shooters_edge::server;
  namespace gn = ge::net;
  std::string error;
  std::unique_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
  CHECK(hall != nullptr);
  gn::Transport socket, mine, theirs;
  CHECK_MSG(gn::open_udp_transport(socket, gn::ipv4(127, 0, 0, 1, 0), &error), error);
  CHECK_MSG(gn::open_udp_transport(mine, gn::ipv4(127, 0, 0, 1, 0), &error), error);
  CHECK_MSG(gn::open_udp_transport(theirs, gn::ipv4(127, 0, 0, 1, 0), &error), error);
  const gn::Address at = socket.local;
  auto serve = std::make_unique<Q3Serve>();
  Q3ServeConfig config;
  config.host.server.max_clients = 4;
  CHECK(q3_serve_open(*serve, socket, config, error));
  CHECK(q3_serve_level(*serve, "hall", sv::q3_scenario_entities(),
                       sv::q3_brush_collide(*hall->tracer), &hall->map));
  struct Player {
    std::unique_ptr<Q3Join> join = std::make_unique<Q3Join>();
    int32_t next_move = 0, snapshot_ms = 0;
    bool moving = true;
  };
  Player me, other;
  Q3ClientConfig cc;
  cc.info = "\\name\\Alone\\rate\\25000\\snaps\\20";
  q3_join_start(*me.join, mine, cc, at, false, 7, 0);
  int64_t now_us = 0;
  std::vector<Player*> in = {&me};
  const auto run = [&](double seconds) {
    const int64_t until = now_us + int64_t(seconds * 1e6);
    while (now_us < until) {
      now_us += 1000;
      const int32_t now = int32_t(now_us / 1000);
      for (Player* p : in) q3_join_frame(*p->join, now_us);
      q3_serve_frame(*serve, now_us);
      for (Player* p : in) {
        Q3ClientEnd& end = p->join->end;
        for (const Q3ClientEvent& e : end.events)
          if (e.kind == Q3ClientEvent::Kind::snapshot) p->snapshot_ms = now;
        end.events.clear();
        if (p->moving && end.stage >= Q3ClientStage::primed && now >= p->next_move) {
          p->next_move = now + 10;
          q3_client_move(end, q3_scripted_move(end, 0, now, p->snapshot_ms, true), now);
        } else if (!p->moving) {
          q3_client_idle(end, now);  // the window under its menu: no new move
        }
        q3_join_flush(*p->join, now_us);
      }
    }
  };
  run(3);
  CHECK(me.join->end.stage == Q3ClientStage::active);
  CHECK(!serve->paused);
  // The menu goes up: the window sends no move, and the match stands with its clock held.
  q3_client_command(me.join->end, "menupause 1");
  me.moving = false;
  run(0.5);
  CHECK(serve->paused);
  const int32_t still = serve->time;
  const uint64_t snapshots = me.join->end.snapshots;
  run(2);
  CHECK(serve->time == still);
  CHECK(me.join->end.snapshots == snapshots);  // nothing sent while it stands
  // A second person comes in: the match runs for them, the menu still up.
  cc.info = "\\name\\Late\\rate\\25000\\snaps\\20";
  cc.qport = uint16_t(cc.qport + 1);  // another program on the same machine
  q3_join_start(*other.join, theirs, cc, at, false, 8, now_us);
  in.push_back(&other);
  run(3);
  CHECK(other.join->end.stage == Q3ClientStage::active);
  CHECK(!serve->paused);
  CHECK(serve->time > still + 1000);
  // They leave: alone again, it stands again.
  q3_client_disconnect(other.join->end, int32_t(now_us / 1000));
  q3_join_flush(*other.join, now_us);
  in.pop_back();
  run(1);
  CHECK(serve->paused);
  // The menu shut: the match runs on.
  q3_client_command(me.join->end, "menupause 0");
  me.moving = true;
  run(1);
  CHECK(!serve->paused);
  CHECK(serve->held_by == -1);
  const int32_t running = serve->time;
  run(1);
  CHECK(serve->time > running + 900);
}

TEST(team_arenas_clients_read_the_persistent_power_third_and_the_rest_one_slot_on) {
  namespace sv = shooters_edge::server;
  namespace gn = ge::net;
  namespace gc = ge::classic;
  std::string error;
  std::unique_ptr<sv::Q3ScenarioHall> hall = sv::q3_scenario_hall(&error);
  CHECK(hall != nullptr);
  if (hall == nullptr) return;
  const ge::bsp::Map rooms = halls();
  gn::SimNetwork net = gn::make_sim_network(1, {});
  gn::Transport socket;
  gn::open_sim_transport(socket, net, gn::sim_address(0, 27960));
  auto serve = std::make_unique<Q3Serve>();
  Q3ServeConfig config;
  config.host.server.max_clients = 2;
  CHECK(q3_serve_open(*serve, socket, config, error));
  CHECK(q3_serve_level(*serve, "hall", sv::q3_scenario_entities(),
                       sv::q3_brush_collide(*hall->tracer), &rooms));
  sv::Q3Game& g = *serve->game;
  g.user_info[0] = "\\name\\P0";
  CHECK(sv::q3_client_connect(g, 0, true, false).empty());
  sv::q3_client_begin(g, 0);
  int32_t* stats = g.clients[0].ps.stats;
  for (int32_t k = 0; k <= gc::kQ3StatPersistent; k++) stats[k] = 100 + k;
  Q3View view;
  CHECK(q3_serve_view(*serve, 0, view));  // the base game's order as the rules keep it
  for (int32_t k = 0; k <= gc::kQ3StatPersistent; k++) CHECK(view.player.stats[k] == 100 + k);
  g.set.team_arena = true;
  CHECK(q3_serve_view(*serve, 0, view));
  CHECK(view.player.stats[0] == 100 + gc::kQ3StatHealth);
  CHECK(view.player.stats[1] == 100 + gc::kQ3StatHoldable);
  CHECK(view.player.stats[2] == 100 + gc::kQ3StatPersistent);
  CHECK(view.player.stats[3] == 100 + gc::kQ3StatWeapons);
  CHECK(view.player.stats[7] == 100 + gc::kQ3StatMaxHealth);
  CHECK(stats[gc::kQ3StatWeapons] == 100 + gc::kQ3StatWeapons);  // the rules' own stay as they were
}
