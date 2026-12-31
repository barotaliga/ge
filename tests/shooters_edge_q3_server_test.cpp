// Quake III Arena's rules as a runner (games/q3/server/q3_server.hpp), on the recorded matches'
// hall: a map without brushes is refused; a map starts settled and seats whoever waited; the
// level's clock runs a rules frame every 50 ms of the host's; commands walk a player and an old
// packet is not run twice; a turned view is told and taken; a kill scores and the dead comes back;
// what is said is a print for everyone; a vote's restart and kick reach the host; settings are the
// console's; and the same calls play the same match.
//
// ge:summary Test: Quake III Arena's rules as a runner: start, seats, clock, commands, events
// ge:keywords test q3 q3-server q3-runner rules-runner level-clock move-command view-turn
// ge:keywords pending-map vote kick print-event world-rows deterministic
// ge:skill shooter classic testing
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "check.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

sv::MapSpec hall_spec() {
  static const std::shared_ptr<sv::Q3ScenarioHall> hall = [] {
    std::string error;
    std::shared_ptr<sv::Q3ScenarioHall> made = sv::q3_scenario_hall(&error);
    CHECK_MSG(made != nullptr, error);
    return made;
  }();
  sv::MapSpec spec;
  spec.name = "hall";
  spec.entities = std::string(sv::q3_scenario_entities());
  spec.brushes = std::shared_ptr<const ge::bsp::Map>(hall, &hall->map);
  return spec;
}

sv::RulesRunner made(bool take_view = false, uint32_t seed = 7) {
  sv::Q3ServerOptions opt;
  opt.seed = seed;
  opt.clients_take_view = take_view;
  return sv::q3_runner(sv::make_q3_server(opt));
}

sv::RulesRunner started(bool take_view = false, uint32_t seed = 7) {
  sv::RulesRunner r = made(take_view, seed);
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  return r;
}

// What each seat holds; `run` sends it for `frames` host frames (13 ms each).
struct Hands {
  sh::MoveCmd held[sh::kMaxClients] = {};
  bool sends[sh::kMaxClients] = {};
  uint32_t sequence = 0;
};

void run(const sv::RulesRunner& r, Hands& hands, int frames) {
  for (int f = 0; f < frames; ++f) {
    std::vector<sh::Packet> packets;
    ++hands.sequence;
    for (int slot = 0; slot < sh::kMaxClients; ++slot) {
      if (!hands.sends[slot]) continue;
      sh::Packet p;
      p.client = slot;
      p.sequence = hands.sequence;
      hands.held[slot].msec = 13;
      for (sh::MoveCmd& c : p.cmds) c = hands.held[slot];
      packets.push_back(p);
    }
    r.frame(packets.data(), static_cast<int>(packets.size()));
  }
}

float yaw_of(const sv::RulesRunner& r, int slot) {
  return sv::q3_of(r)->game.clients[slot].ps.view_angles[1];
}

// The difference of two angles in degrees, within half a turn.
float apart(float a, float b) {
  float d = std::fmod(a - b, 360.0f);
  if (d > 180) d -= 360;
  if (d < -180) d += 360;
  return std::fabs(d);
}

bool told(const sv::RulesRunner& r, sv::EventKind kind, std::string_view part) {
  for (const sv::NetEvent& ev : r->out.events)
    if (ev.kind == kind && ev.text.find(part) != std::string::npos) return true;
  return false;
}

// The view from `from`'s eye to `to`'s middle, as a command names it.
sh::Vec3f aim(const sv::RulesRunner& r, int from, int to) {
  const sh::RulesWorld& w = r->world;
  sh::Vec3f eye = w.entities[static_cast<size_t>(from) + 1].origin;
  eye.z += w.clients[from].numbers.view_z;
  const sh::Vec3f d = w.entities[static_cast<size_t>(to) + 1].origin - eye;
  const float flat = std::sqrt(d.x * d.x + d.y * d.y);
  const float degrees = 180.0f / 3.14159265f;
  return {-std::atan2(d.z, flat) * degrees, std::atan2(d.y, d.x) * degrees, 0};
}

}  // namespace

TEST(a_map_without_brushes_is_refused_with_what_to_pass) {
  sv::RulesRunner r = made();
  sv::MapSpec bare;
  bare.name = "bare";
  std::string error;
  CHECK(!r.start(bare, error));
  CHECK(error.find("MapSpec::brushes") != std::string::npos);
  CHECK(sv::q3_of(r) != nullptr);
}

TEST(a_map_starts_settled_and_seats_whoever_waited) {
  sv::RulesRunner r = made();
  r.connect(0, "one", false, false);  // before any map: let in when it starts
  CHECK(sv::q3_of(r)->game.clients[0].pers.connected == sv::Q3Connected::no);
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  const sv::Q3Server& s = *sv::q3_of(r);
  CHECK(s.time_ms == 300);  // three frames of 100 ms before anyone is let in
  CHECK(s.game.clients[0].pers.connected == sv::Q3Connected::yes);
  const sh::RulesWorld& w = r->world;
  CHECK(w.map_name == "hall");
  CHECK(w.clients[0].active && w.clients[0].name == "one");
  CHECK(w.clients[0].numbers.health == 125);
  CHECK(w.entities[1].modelindex == s.player_model);
  CHECK(told(r, sv::EventKind::print, "entered the game"));
  // The lists: the inline models by their numbers, then what lies in the map.
  CHECK(w.models.size() > 2 && w.models[1] == "*1");
  int items = 0;
  for (int32_t n = sh::kMaxClients + 1; n < w.entity_count; ++n) {
    const sh::WorldEntity& e = w.entities[static_cast<size_t>(n)];
    if (e.free || !e.turns || e.modelindex == 0) continue;
    ++items;
    CHECK(w.models[static_cast<size_t>(e.modelindex)].ends_with(".md3"));
  }
  CHECK(items > 10);
  // Someone who comes later is let in at once.
  r.connect(1, "two", false, false);
  CHECK(s.game.clients[1].pers.connected == sv::Q3Connected::yes);
  CHECK(r->world.clients[1].active && r->world.clients[1].userid != w.clients[0].userid);
  r.drop(1);
  CHECK(s.game.clients[1].pers.connected == sv::Q3Connected::no);
  CHECK(!r->world.clients[1].active);
}

TEST(the_levels_clock_runs_a_rules_frame_every_fifty_ms_of_the_hosts) {
  sv::RulesRunner r = started();
  Hands hands;
  run(r, hands, 100);  // 1300 ms of the host's
  const sv::Q3Server& s = *sv::q3_of(r);
  CHECK(s.time_ms == 300 + 1300);
  CHECK(s.game.level.time == s.time_ms);
  CHECK(std::fabs(r->world.time - 1.6) < 1e-9);
  // sv_fps is the console's; a paused level stands still.
  CHECK(r.console("sv_fps 40"));
  run(r, hands, 10);  // 130 ms: five frames of 25 ms
  CHECK(s.time_ms == 1600 + 125);
  CHECK(r.pause(0, true));
  run(r, hands, 50);
  CHECK(s.time_ms == 1725 && r->world.paused);
  CHECK(r.pause(0, false));
}

TEST(commands_walk_a_player_and_an_old_packet_is_not_run_again) {
  sv::RulesRunner r = started();
  r.connect(0, "one", false, false);
  const sh::Vec3f from = r->world.entities[1].origin;
  Hands hands;
  hands.sends[0] = true;
  hands.held[0].forward = 400;
  run(r, hands, 40);  // half a second at 320 units a second, less the run-up
  const sh::Vec3f to = r->world.entities[1].origin;
  const float walked = std::hypot(to.x - from.x, to.y - from.y);
  CHECK(walked > 100 && walked < 170);
  CHECK(r.calls->last_sequence(r.rules, 0) == 40);
  // His own clock moved by his commands' lengths.
  const sv::Q3Server& s = *sv::q3_of(r);
  CHECK(s.hands[0].command_time == 300 + 40 * 13);
  sh::Packet stale;
  stale.client = 0;
  stale.sequence = 12;
  r.frame(&stale, 1);
  CHECK(s.hands[0].command_time == 300 + 40 * 13);
  CHECK(r.calls->last_sequence(r.rules, 0) == 40);
}

TEST(a_view_the_rules_turn_is_added_to_a_commands_own_until_a_client_takes_it) {
  // The game's own model: the spawn's turn stays added to whatever the commands name.
  {
    sv::RulesRunner r = started(false);
    r.connect(0, "one", false, false);
    CHECK(!r->turns[0].on);
    const float spawn = yaw_of(r, 0);
    Hands hands;
    hands.sends[0] = true;
    hands.held[0].angles.y = 30;
    run(r, hands, 8);
    CHECK(apart(yaw_of(r, 0), spawn + 30) < 0.1f);
  }
  // A client that takes the server's view: the turn is told, and once a command comes back
  // looking that way the commands' views are the views he gets.
  sv::RulesRunner r = started(true);
  r.connect(0, "one", false, false);
  CHECK(r->turns[0].on && !r->turns[0].teleport);
  const float spawn = r->turns[0].angles.y;
  CHECK(apart(yaw_of(r, 0), spawn) < 0.1f);
  r->turns[0].on = false;
  Hands hands;
  hands.sends[0] = true;
  hands.held[0].angles.y = spawn + 30;  // not taken yet: still added to the turn
  run(r, hands, 8);
  CHECK(apart(yaw_of(r, 0), spawn + spawn + 30) < 0.1f);
  hands.held[0].angles.y = spawn;
  run(r, hands, 8);
  CHECK(apart(yaw_of(r, 0), spawn) < 0.1f);
  hands.held[0].angles.y = spawn + 30;
  hands.held[0].angles.x = 10;
  run(r, hands, 8);
  CHECK(apart(yaw_of(r, 0), spawn + 30) < 0.1f);
  CHECK(apart(sv::q3_of(r)->game.clients[0].ps.view_angles[0], 10) < 0.1f);
  CHECK(!r->turns[0].on);
}

TEST(a_kill_scores_and_the_dead_comes_back_by_pressing) {
  sv::RulesRunner r = started(true);
  r.connect(0, "one", false, false);
  r.connect(1, "two", false, false);
  Hands hands;
  hands.sends[0] = hands.sends[1] = true;
  hands.held[0].angles = r->turns[0].angles;
  hands.held[1].angles = r->turns[1].angles;
  run(r, hands, 8);  // each takes his spawn's view
  const sh::RulesWorld& w = r->world;
  int frames = 0;
  while (w.clients[1].numbers.health > 0 && frames < 1500) {
    hands.held[0].angles = aim(r, 0, 1);
    hands.held[0].buttons = sh::kButtonAttack;
    run(r, hands, 1);
    ++frames;
  }
  CHECK_MSG(w.clients[1].numbers.health <= 0,
            "the machinegun did not kill in 1500 frames; health " +
                std::to_string(w.clients[1].numbers.health));
  CHECK(w.clients[0].numbers.frags == 1);
  CHECK(w.entities[2].carried_model == 0);  // the dead carry nothing
  // He comes back by pressing, turned to his new spot: a respawn's turn, not a teleporter's.
  hands.held[0].buttons = 0;
  r->turns[1].on = false;
  run(r, hands, 140);  // the dead lie 1.7 s before a press counts
  hands.held[1].buttons = sh::kButtonAttack;
  run(r, hands, 8);
  CHECK(w.clients[1].numbers.health == 125);
  CHECK(r->turns[1].on && !r->turns[1].teleport);
  CHECK(w.entities[2].carried_model != 0);
}

TEST(what_is_said_is_a_print_for_everyone_and_kept_as_sent) {
  sv::RulesRunner r = started();
  r.connect(0, "one", false, false);
  r.connect(1, "two", false, false);
  r->out.events.clear();
  sv::q3_of(r)->sent.clear();
  CHECK(r.client_command(0, "say hello there") == sv::CommandResult::mod);
  CHECK(told(r, sv::EventKind::print, "hello there"));
  uint32_t heard = 0;  // the rules tell each listener by himself
  bool as_sent = false;
  for (const sv::NetEvent& ev : r->out.events)
    if (ev.level == 3 && ev.text.find("hello there") != std::string::npos) heard |= ev.to;
  for (const sv::Q3ClientText& text : sv::q3_of(r)->sent)
    as_sent = as_sent || text.text.starts_with("chat ");
  CHECK((heard & 3u) == 3u);
  CHECK(as_sent);
  CHECK(r.client_command(5, "say nobody") == sv::CommandResult::bad);  // an empty seat
}

TEST(a_votes_restart_and_kick_reach_the_host) {
  sv::RulesRunner r = started();
  r.connect(0, "one", false, false);
  r.connect(1, "two", false, false);
  Hands hands;
  hands.sends[0] = hands.sends[1] = true;
  run(r, hands, 8);
  r.client_command(0, "callvote clientkick 1");
  r.client_command(1, "vote yes");
  run(r, hands, 400);  // a passed vote is carried out three seconds on
  CHECK(r->clients[1].drop);
  CHECK(r->pending_map.empty());
  r.drop(1);
  run(r, hands, 300);  // a new vote is refused for a while after the last
  r.client_command(0, "callvote map_restart");
  run(r, hands, 400);
  // A vote's line names its value, an empty one here: no seconds to wait.
  CHECK(r->pending_map == "hall");
  CHECK(r->pending_change == sv::MapChange::restart);
  // The host starts the map again: the same seats, a new match.
  const int32_t before = sv::q3_of(r)->time_ms;
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  const sv::Q3Server& s = *sv::q3_of(r);
  CHECK(r->pending_map.empty());
  CHECK(s.time_ms == before + 300);
  CHECK(s.game.clients[0].pers.connected == sv::Q3Connected::yes);
  CHECK(r->world.clients[0].numbers.health == 125);
}

TEST(the_consoles_settings_are_the_rules_and_its_map_lines_the_hosts) {
  sv::RulesRunner r = made();
  sv::Q3Server& s = *sv::q3_of(r);
  CHECK(r.console("fraglimit 5"));
  CHECK(s.game.set.frag_limit == 5);
  CHECK(r.console("set g_gametype 3"));  // from the next map on
  CHECK(s.game.set.game_type == 0);
  CHECK(r.console("map q3dm6"));
  CHECK(r->pending_map == "q3dm6" && r->pending_change == sv::MapChange::new_game);
  // A config's own rotation: each map's line is kept in a setting the config made and names the
  // next one's for the match's end.
  CHECK(r.console("set d1 \"map q3dm1 ; set nextmap vstr d2\""));
  CHECK(r.console("set d2 \"map q3dm2 ; set nextmap vstr d1\""));
  CHECK(r.console("vstr d1"));
  CHECK(r->pending_map == "q3dm1" && r->pending_change == sv::MapChange::new_game);
  CHECK(s.game.set.next_map == "vstr d2");
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(s.game.set.game_type == 3);
  CHECK(r.console("fraglimit"));
  CHECK(!r->console.empty() && r->console.back().find("\"5\"") != std::string::npos);
  CHECK(!r.console("no_such_word 1"));
  CHECK(r->cvars.clashes().empty());  // every name bound once, to one meaning
}

// A map started with devmap plays with the cheats on, one started with map with them off; the
// window's own line before a map does the same; and a vote kicks a player by name.
TEST(devmap_turns_the_cheats_on_and_a_vote_kicks_by_name) {
  sv::RulesRunner r = started();
  const sv::Q3Server& s = *sv::q3_of(r);
  r.connect(0, "one", false, false);
  r.connect(1, "Two", false, false);
  Hands hands;
  hands.sends[0] = hands.sends[1] = true;
  run(r, hands, 8);
  CHECK(!s.game.set.cheats);
  CHECK(r.console("devmap hall"));
  CHECK(r->pending_map == "hall" && !s.game.set.cheats);  // from the map's start
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(s.game.set.cheats);
  run(r, hands, 8);
  const size_t before = r->console.size();
  r.client_command(0, "god");
  bool refused = false;
  for (const sv::Q3ClientText& t : s.sent)
    refused |= t.text.find("Cheats are not") != std::string::npos;
  CHECK(!refused && r->console.size() == before);
  CHECK(r.console("map hall"));
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(!s.game.set.cheats);
  CHECK(r.console("sv_cheats 1"));  // as the window asks it of its own server
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(s.game.set.cheats);
  run(r, hands, 8);
  r.client_command(0, "callvote kick two");
  r.client_command(1, "vote yes");
  run(r, hands, 400);
  CHECK(r->clients[1].drop && !r->clients[0].drop);
  CHECK(r.console("kick nobody"));
  CHECK(r->console.back() == "No player here is named nobody.");
}

// The settings a config names by the game's words: an item class kept out of the maps, a game
// type out of range put back, the most players of a match, the blood by its other name.
TEST(a_configs_own_names_reach_the_rules) {
  sv::RulesRunner r = made();
  sv::Q3Server& s = *sv::q3_of(r);
  const auto items_of = [&](std::string_view cls) {
    int n = 0;
    for (const sv::Q3Ent& e : s.game.ents) n += e.in_use && e.item != 0 && e.class_name == cls;
    return n;
  };
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  const int rockets = items_of("weapon_rocketlauncher");
  CHECK(rockets > 0);
  CHECK(r.console("set disable_weapon_rocketlauncher 1"));
  CHECK(r.console("set g_gametype 9"));
  CHECK(r.console("g_maxgameclients 2"));
  CHECK(r.console("com_blood 0"));
  CHECK(r.console("g_smoothclients 0"));
  CHECK(r.console("g_synchronousclients 1"));
  CHECK(!s.game.set.blood && !s.game.set.smooth_clients && s.game.set.synchronous_clients);
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(items_of("weapon_rocketlauncher") == 0);
  CHECK(s.game.set.game_type == 0 && s.game.set.max_game_clients == 2);
  bool said = false, cleared = false;
  for (const std::string& line : r->console) {
    said |= line == "g_gametype 9 is out of range, defaulting to 0";
    cleared |= line == "Gametype changed, clearing session data.";
  }
  CHECK(said && !cleared);
  CHECK(r.console("set disable_weapon_rocketlauncher 0"));
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(items_of("weapon_rocketlauncher") == rockets);
}

// What the rules print for a server to read: the lines a map starts and ends with, and the three
// looks a host turns on (each move's meetings, each hit, the entity table once).
TEST(the_rules_print_what_a_server_looks_at) {
  sv::RulesRunner r = made();
  sv::Q3Server& s = *sv::q3_of(r);
  const auto has = [&](std::string_view want, size_t from = 0) {
    for (size_t i = from; i < r->console.size(); ++i)
      if (r->console[i].find(want) != std::string::npos) return true;
    return false;
  };
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(has("------- Game Initialization -------") && has("gamename: baseq3"));
  CHECK(has("gamedate: ShootersEdge"));
  CHECK(has(" items registered") && has("Not logging to disk."));
  r.console("gamedate 1999");  // only the program sets it
  CHECK(s.game.set.game_date.starts_with("ShootersEdge"));
  CHECK(r.console("g_debugmove 1"));
  CHECK(r.console("g_debugdamage 1"));
  r.connect(0, "one", false, false);
  Hands hands;
  hands.sends[0] = true;
  run(r, hands, 40);
  CHECK(s.game.level.moves > 0);
  CHECK(has(":Land"));  // the spawn drops the body onto the floor
  sv::q3_damage(s.game, s.game.ents[0], {.damage = 30, .means = 0});
  run(r, hands, 1);  // the frame's lines reach the console
  CHECK(has("client:0 health:"));
  CHECK(has(" damage:30 armor:0"));
  const size_t before = r->console.size();
  CHECK(r.console("g_listentity 1"));
  run(r, hands, 2);
  CHECK(has("   0: player", before) && has("   1: ", before));
  CHECK(!s.game.set.list_entities && s.cvars.find("g_listentity")->value == "0");
  const size_t listed = r->console.size();
  run(r, hands, 2);
  CHECK(!has("   0: player", listed));  // once
  CHECK(r.console("entitylist"));
  CHECK(has(": general bodyque", listed));  // the kind in words
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(has("==== ShutdownGame ====", listed));
}

// A restart typed with no seconds counts five down on the warm-up's clock before the host is
// asked; a second one meanwhile is dropped.
TEST(a_typed_restart_counts_down_before_the_host_is_asked) {
  sv::RulesRunner r = started();
  r.connect(0, "one", false, false);
  Hands hands;
  hands.sends[0] = true;
  run(r, hands, 8);
  const sv::Q3Server& s = *sv::q3_of(r);
  CHECK(r.console("map_restart"));
  CHECK(r->pending_map.empty() && s.restart_at == s.time_ms + 5000);
  CHECK(s.game.config[sv::kQ3CsWarmup] == std::to_string(s.restart_at));
  CHECK(r.console("map_restart 1"));
  run(r, hands, 370);  // 4.8 s
  CHECK(r->pending_map.empty());
  run(r, hands, 30);
  CHECK(r->pending_map == "hall" && r->pending_change == sv::MapChange::restart);
  CHECK(s.restart_at == 0);
}

#if SE_BUILT_Q2  // Quake II's physics
// Classic remix's `sv_physics` (M65k): the players' bodies take another game's numbers, running
// speed and collision set, and the map is traced by the rules that go with that set, as a map
// starts or in the middle of one; the empty name gives the game's own back.
TEST(sv_physics_gives_the_bodies_another_games_physics) {
  sv::RulesRunner r = started();
  sv::Q3Server& s = *sv::q3_of(r);
  CHECK(s.game.set.collision == nullptr && s.game.set.worn_speed == 0);
  CHECK(s.tracer->rules() == sh::q3_collision().trace_rules);
  CHECK(r.console("set sv_physics q2"));
  std::string error;
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(s.game.set.collision == &sh::q2_collision() && s.game.set.worn_speed == 300);
  CHECK(s.game.set.feel.friction == 6 && s.game.set.feel.air_accelerate == 1);
  CHECK(s.tracer->rules() == sh::q2_collision().trace_rules);
  // A player runs at the worn speed: 300 a second where the game's own is 320.
  r.connect(0, "one", false, false);
  Hands hands;
  hands.sends[0] = true;
  hands.held[0].forward = 400;
  run(r, hands, 60);
  const gc::Q3PlayerState& ps = s.game.clients[0].ps;
  CHECK(ps.speed == 300);
  const float pace = std::hypot(ps.velocity[0], ps.velocity[1]);
  CHECK_MSG(pace > 295 && pace < 301, std::to_string(pace));
  // During the map: the next frame's moves go by it, on the same map and in the same place.
  const float at = ps.origin[0];
  CHECK(r.console("set sv_physics q1"));
  run(r, hands, 1);
  CHECK(std::abs(s.game.clients[0].ps.origin[0] - at) < 20);
  CHECK(s.tracer->rules() == sh::q1_collision().trace_rules);
  CHECK(s.game.set.collision == &sh::q1_collision() && s.game.set.worn_speed == 320);
  CHECK(s.game.set.feel.friction == 4 && s.game.set.feel.air_wish_cap == 30);
  CHECK(r.console("set sv_physics \"\""));
  CHECK_MSG(r.start(hall_spec(), error), error);
  CHECK(s.game.set.collision == nullptr && s.game.set.worn_speed == 0);
  CHECK(s.game.set.feel == gc::Q3Feel{});
  CHECK(s.tracer->rules() == sh::q3_collision().trace_rules);
}
#endif

TEST(the_same_calls_play_the_same_match) {
  sv::RulesRunner a = started(true, 11), b = started(true, 11);
  for (const sv::RulesRunner* r : {&a, &b}) {
    r->connect(0, "one", false, false);
    r->connect(1, "two", false, false);
  }
  Hands ha, hb;
  for (Hands* h : {&ha, &hb}) {
    h->sends[0] = h->sends[1] = true;
    h->held[0].forward = 400;
    h->held[0].buttons = sh::kButtonAttack;
    h->held[1].side = -300;
    h->held[1].buttons = sh::kButtonJump;
  }
  for (int step = 0; step < 60; ++step) {
    ha.held[0].angles.y = hb.held[0].angles.y = static_cast<float>(step * 7);
    run(a, ha, 5);
    run(b, hb, 5);
  }
  const sh::RulesWorld &wa = a->world, &wb = b->world;
  CHECK(wa.entity_count == wb.entity_count);
  for (int32_t n = 0; n < wa.entity_count; ++n) {
    const sh::WorldEntity &ea = wa.entities[static_cast<size_t>(n)],
                          &eb = wb.entities[static_cast<size_t>(n)];
    CHECK(ea.free == eb.free && ea.modelindex == eb.modelindex);
    CHECK_BITS(ea.origin.x, eb.origin.x);
    CHECK_BITS(ea.origin.y, eb.origin.y);
    CHECK_BITS(ea.origin.z, eb.origin.z);
  }
  CHECK(a->out.events_total == b->out.events_total);
}
