// Tests: Quake II's movers and triggers on its runner
// (games/shooters_edge/games/q2/server/q2_map.cpp) over a hall built here. A plat sent down by a
// use follows the accelerated move frame by frame (the clean-room note's worked example: 0, 5, 15,
// 30, 50, 70, 90, 107, 119, 126, 128); a player who steps on it at the bottom rides it up; a door
// opens when a player walks into its field, stops his shots while closed, and closes after its
// wait; a push sets the velocity; a hurting trigger takes health; a teleporter moves the player to
// its destination; a trigger_once fires a level change.
//
// ge:summary Tests: Quake II's movers and triggers: plat's curve, riders, doors, push, teleport
// ge:keywords coop_elevator_delay coop_pickup_weapons
// ge:keywords test q2 func-plat func-door accelerated-move riders trigger-push trigger-hurt
// ge:keywords teleporter target-changelevel use-targets g_teleporter_nofreeze
// ge:skill shooter testing
// ge:test tests/shooters_edge_q2_map_test.cpp
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/games/q2/defs/q2_move.hpp"
#include "shooters_edge/games/q2/server/q2_commands.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace {

namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

br::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  br::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, sh::kSqSolid, "world/wall");
}

// A long floored hall: a plat (named `lift`, raised 128 above its bottom), a door across the hall
// that rises when walked to, a push and a hurting trigger, a teleporter and a trigger_once that
// ends the level.
// `quake`: the hall as one of Quake's maps, with two of its teleporters (the second named).
std::shared_ptr<const br::Map> hall(bool quake = false) {
  br::BrushWorld w;
  w.models.resize(quake ? 13 : 10);
  w.models[0].push_back(box(-1024, -256, -16, 1024, 256, 0));
  w.models[1].push_back(box(400, -48, 0, 496, 48, 136));      // the plat, raised
  w.models[2].push_back(box(-300, -256, 0, -290, 256, 128));  // the door
  w.models[3].push_back(box(600, -64, 0, 700, 64, 64));       // the push
  w.models[4].push_back(box(800, -64, 0, 900, 64, 64));       // the hurt
  w.models[5].push_back(box(-1000, -64, 0, -950, 64, 64));    // the exit's trigger
  w.models[6].push_back(box(0, -4, 0, 64, 4, 96));            // the swing door, about its hinge
  w.models[7].push_back(box(-32, -32, 0, 32, 32, 16));        // the turntable, about its middle
  w.models[8].push_back(box(300, 200, 0, 364, 210, 64));      // the secret door, by the wall
  w.entities.push_back(
      entity({{"classname", "info_player_start"}, {"origin", "-600 0 24"}, {"angle", "0"}}));
  w.entities.push_back(entity({{"classname", "light"}, {"origin", "0 0 200"}}));
  w.entities.push_back(
      entity({{"classname", "func_plat"}, {"model", "*1"}, {"targetname", "lift"}}));
  w.entities.push_back(
      entity({{"classname", "trigger_relay"}, {"targetname", "go"}, {"target", "lift"}}));
  w.entities.push_back(entity({{"classname", "func_door"}, {"model", "*2"}, {"angle", "-1"}}));
  w.entities.push_back(
      entity({{"classname", "trigger_push"}, {"model", "*3"}, {"angle", "-1"}, {"speed", "50"}}));
  w.entities.push_back(entity({{"classname", "trigger_hurt"}, {"model", "*4"}}));
  w.entities.push_back(
      entity({{"classname", "misc_teleporter"}, {"origin", "-800 150 0"}, {"target", "far"}}));
  w.entities.push_back(entity({{"classname", "misc_teleporter_dest"},
                               {"origin", "300 -150 24"},
                               {"targetname", "far"},
                               {"angle", "90"}}));
  w.entities.push_back(entity({{"classname", "trigger_once"}, {"model", "*5"}, {"target", "out"}}));
  w.entities.push_back(
      entity({{"classname", "target_changelevel"}, {"targetname", "out"}, {"map", "next"}}));
  w.entities.push_back(entity({{"classname", "func_door_rotating"},
                               {"model", "*6"},
                               {"origin", "0 -200 0"},
                               {"targetname", "swing"},
                               {"target", "portal"},
                               {"distance", "90"}}));
  w.entities.push_back(
      entity({{"classname", "trigger_relay"}, {"targetname", "go_swing"}, {"target", "swing"}}));
  w.entities.push_back(
      entity({{"classname", "func_areaportal"}, {"targetname", "portal"}, {"style", "1"}}));
  w.entities.push_back(entity({{"classname", "func_rotating"},
                               {"model", "*7"},
                               {"origin", "200 -200 0"},
                               {"targetname", "table"},
                               {"speed", "90"},
                               {"spawnflags", "1"}}));
  w.entities.push_back(
      entity({{"classname", "trigger_relay"}, {"targetname", "stop_table"}, {"target", "table"}}));
  w.entities.push_back(entity(
      {{"classname", "light"}, {"targetname", "lamp"}, {"style", "33"}, {"origin", "0 0 100"}}));
  w.entities.push_back(
      entity({{"classname", "trigger_relay"}, {"targetname", "switch"}, {"target", "lamp"}}));
  w.entities.push_back(entity({{"classname", "weapon_shotgun"}, {"origin", "-500 -150 16"}}));
  w.entities.push_back(  // a monster, for single player (deathmatch leaves it out)
      entity({{"classname", "monster_infantry"}, {"origin", "-800 -180 24"}, {"angle", "0"}}));
  w.entities.push_back(entity({{"classname", "weapon_shotgun"}, {"origin", "-500 150 16"}}));
  w.entities.push_back(
      entity({{"classname", "func_door_secret"}, {"model", "*8"}, {"angle", "0"}}));
  if (!quake) {  // a train whose front is a brush that stops players alone
    const float lo[3] = {-140, 140, 0}, hi[3] = {-124, 240, 96};
    w.models[9].push_back(br::box_brush(lo, hi, sh::kSqPlayerClip, "world/clip"));
    w.entities.push_back(entity({{"classname", "func_train"},
                                 {"model", "*9"},
                                 {"targetname", "drill"},
                                 {"target", "from"},
                                 {"speed", "100"},
                                 {"dmg", "1"}}));
    w.entities.push_back(entity({{"classname", "path_corner"},
                                 {"targetname", "from"},
                                 {"target", "to"},
                                 {"origin", "-140 140 0"}}));
    w.entities.push_back(entity({{"classname", "path_corner"},
                                 {"targetname", "to"},
                                 {"target", "from"},
                                 {"wait", "-1"},
                                 {"origin", "60 140 0"}}));
    w.entities.push_back(
        entity({{"classname", "trigger_relay"}, {"targetname", "go_drill"}, {"target", "drill"}}));
  }
  if (quake) {
    w.models[9].push_back(box(-700, 100, 0, -660, 140, 64));
    w.models[10].push_back(box(-700, -140, 0, -660, -100, 64));
    w.models[11].push_back(box(500, 240, 32, 532, 256, 64));  // a button in the north wall
    w.entities.push_back(entity({{"classname", "func_button"},
                                 {"model", "*11"},
                                 {"angle", "90"},
                                 {"target", "spring"},
                                 {"wait", "1"}}));
    w.models[12].push_back(box(600, 240, 32, 632, 256, 64));  // one that slides out, at the player
    w.entities.push_back(
        entity({{"classname", "func_button"}, {"model", "*12"}, {"angle", "270"}, {"wait", "-1"}}));
    w.entities.push_back(
        entity({{"classname", "trigger_teleport"}, {"model", "*9"}, {"target", "out1"}}));
    w.entities.push_back(entity({{"classname", "trigger_teleport"},
                                 {"model", "*10"},
                                 {"target", "out1"},
                                 {"targetname", "ambush"}}));
    w.entities.push_back(entity({{"classname", "info_teleport_destination"},
                                 {"origin", "100 100 5"},
                                 {"targetname", "out1"},
                                 {"angle", "90"}}));
    w.entities.push_back(
        entity({{"classname", "trigger_relay"}, {"targetname", "spring"}, {"target", "ambush"}}));
  }
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_brush_world(w, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  if (quake) map->family = br::Family::v29;
  return map;
}

struct Hall {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  sv::Q2Server& s() const { return *sv::q2_of(r); }
  sv::Q2Player& p() const { return s().players[0]; }
  int called(const char* targetname) const {
    for (size_t i = 0; i < s().entities.size(); i++)
      if (s().entities[i].targetname == targetname) return static_cast<int>(i);
    return -1;
  }
  int named(const char* classname) const {
    for (size_t i = 0; i < s().entities.size(); i++)
      if (s().entities[i].classname == classname) return static_cast<int>(i);
    return -1;
  }
  sv::Q2Entity& e(const char* classname) const { return s().entities[size_t(named(classname))]; }
};

std::unique_ptr<Hall> open_hall(const char* deathmatch = "1", int fps = 10, bool quake = false) {
  auto h = std::make_unique<Hall>();
  h->r = sv::q2_runner(sv::make_q2_server({}));
  h->r.console(std::string("deathmatch ") + deathmatch);
  h->r.console("sv_fps " + std::to_string(fps));
  sv::MapSpec map;
  map.name = "hall";
  map.brushes = hall(quake);
  std::string error;
  CHECK_MSG(h->r.start(map, error), error);
  h->r.connect(0, "Ana", false, false);
  return h;
}

// Host ticks of 13 ms, Ana walking `forward` along yaw `yaw`.
void run(Hall& h, int ticks, int16_t forward = 0, float yaw = 0) {
  for (int i = 0; i < ticks; i++) {
    sh::Packet pk;
    pk.client = 0;
    pk.sequence = ++h.sequence;
    sh::MoveCmd c;
    c.msec = 13;
    c.forward = forward;
    c.angles = {0, yaw, 0};
    pk.cmds[0] = pk.cmds[1] = pk.cmds[2] = c;
    h.r.frame(&pk, 1);
  }
}

// The rules frames, one at a time: host ticks until the next one has run.
void frames(Hall& h, int n) {
  for (int i = 0; i < n; i++) {
    const int64_t at = h.s().frame_number;
    while (h.s().frame_number == at) run(h, 1);
  }
}

void place(Hall& h, float x, float y, float z) {
  int32_t* o = h.p().move.origin;
  o[0] = static_cast<int16_t>(x * 8);
  o[1] = static_cast<int16_t>(y * 8);
  o[2] = static_cast<int16_t>(z * 8);
  for (int32_t& v : h.p().move.velocity) v = 0;
}

float z_of(const sv::Q2Player& p) { return float(p.move.origin[2]) / 8; }

TEST(a_shut_area_portal_cuts_hearing_between_rooms) {
  // The fixture's hall in area 1, its east door and side room in area 2, portal 1 between them.
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v38, &bytes, &error), error);
  auto map = std::make_shared<br::Map>();
  CHECK_MSG(br::read_bsp(bytes, map.get(), &error), error);
  br::build_phs(map.get());
  map->areas = {{0, 0}, {1, 1}, {1, 2}};
  map->area_portals = {{0, 0}, {1, 2}, {1, 1}};
  for (size_t i = 1; i < map->leaves.size(); i++) map->leaves[i].area = i == 2 || i == 3 ? 2 : 1;
  sv::Q2Server s;
  s.map = map;
  s.portals.assign(2, 0);
  const sh::Vec3f hall = {256, 192, 64}, side = {700, 256, 64}, corridor = {224, 600, 64};
  CHECK(!sv::map_areas_connected(s, hall, side) && !sv::map_hears(s, hall, side));
  CHECK(sv::map_areas_connected(s, hall, corridor));
  s.portals[1] = 1;  // the door opens
  CHECK(sv::map_areas_connected(s, hall, side) && sv::map_hears(s, hall, side));
  s.portals[1] = 0;  // and shuts
  CHECK(!sv::map_areas_connected(s, side, hall));
  std::vector<uint8_t> bits;
  sv::map_area_bits(s, hall, bits);
  CHECK(!bits.empty() && (bits[0] & 4) == 0 && !sv::map_area_groups(s).empty());
  // map_noareas: the portals ignored, every area joined and every bit set.
  sv::commands_cvars(s);
  s.cvars.set("map_noareas", "1", ge::console::Source::local);
  CHECK(sv::map_areas_connected(s, side, hall) && sv::map_hears(s, hall, side));
  sv::map_area_bits(s, hall, bits);
  CHECK(!bits.empty() && bits[0] == 0xff && sv::map_area_groups(s).empty());
}

}  // namespace

void plat_curve(int fps) {
  auto h = open_hall("1", fps);
  run(*h, 40);
  place(*h, -600, 0, 24);
  const int lift = h->named("func_plat");
  const float top = h->s().entities[size_t(lift)].origin.z;
  sv::map_use_targets(h->s(), h->named("trigger_relay"), -1);
  const float want[] = {0, 5, 15, 30, 50, 70, 90, 107.5f, 120, 127.5f, 130};
  for (const float w : want) {
    frames(*h, 1);
    const float down = top - h->s().entities[size_t(lift)].origin.z;
    CHECK_MSG(down > w - 0.07f && down < w + 0.07f, std::to_string(w) + " " + std::to_string(down));
  }
  frames(*h, 1);
  CHECK(h->s().entities[size_t(lift)].origin.z == top - 130);  // at rest at the bottom
  CHECK(h->s().entities[size_t(lift)].velocity.z == 0);
}

TEST(a_plat_sent_down_follows_the_accelerated_move) { plat_curve(10); }

// Faster rules frames (`sv_fps`) step it in shorter pushes: at every tenth it stands where it
// stood at 10, and it comes to rest at the same bottom.
TEST(at_sv_fps_40_and_60_the_plat_stands_at_each_tenth_where_it_stood_at_10) {
  plat_curve(40);
  plat_curve(60);
}

TEST(at_sv_fps_40_a_door_opens_and_closes_in_the_same_time_and_frames_still_count_tenths) {
  auto h = open_hall("1", 40);
  CHECK(h->s().fps == 40);
  run(*h, 40);
  sv::Q2Entity& door = h->e("func_door");
  place(*h, -400, 0, 24);
  run(*h, 8 * 10, 200);
  CHECK(door.state != 0);
  run(*h, 8 * 10);
  CHECK(door.origin.z == 122);
  place(*h, -600, 0, 24);
  run(*h, 8 * 40);
  CHECK(door.origin.z == 0 && door.state == 0);
  // The level's frame number still counts tenths of its clock.
  const auto tenths = static_cast<int64_t>(h->s().host_time * 10 + 1e-6);
  CHECK_MSG(h->s().frame_number == tenths, std::to_string(h->s().frame_number));
  auto odd = open_hall("1", 47);  // taken down to its ten
  CHECK(odd->s().fps == 40);
}

TEST(a_player_on_the_lowered_plat_rides_it_up) {
  auto h = open_hall();
  run(*h, 40);
  sv::map_use_targets(h->s(), h->named("trigger_relay"), -1);
  frames(*h, 20);  // down at the bottom: its top 6 above the floor
  place(*h, 448, 0, 6 + 24 + 1);
  run(*h, 8 * 25);  // into the field above it: it rises, and him with it
  CHECK_MSG(z_of(h->p()) > 136 + 23 && z_of(h->p()) < 136 + 26, std::to_string(z_of(h->p())));
  CHECK(h->e("func_plat").origin.z == 0);
}

TEST(a_train_whose_front_only_players_meet_pushes_him_along_and_never_holds_him) {
  auto h = open_hall();
  run(*h, 40);
  place(*h, -90, 190, 24.125f);  // a hair over the floor, as he rests
  sv::map_use_targets(h->s(), h->called("go_drill"), -1);
  frames(*h, 30);  // 200 units at 100 a second
  const float x = float(h->p().move.origin[0]) / 8;
  CHECK_MSG(x > 60 && x < 110, std::to_string(x));  // ahead of its front at 76
  run(*h, 60, 200, 0);
  CHECK_MSG(float(h->p().move.origin[0]) / 8 > x + 40, std::to_string(x));  // he walks off
}

TEST(a_door_opens_for_a_player_stops_shots_while_shut_and_closes_after_its_wait) {
  auto h = open_hall();
  run(*h, 40);
  sv::Q2Entity& door = h->e("func_door");
  // Shut, it stands between the start and the far side: a line through it is stopped.
  const ge::classic::Q2Trace t =
      sv::map_trace(h->s(), {-400, 0, 40}, {}, {}, {-200, 0, 40}, sh::kSqSolid);
  CHECK(t.fraction < 1 && t.entity == sv::map_row(h->named("func_door")));
  place(*h, -400, 0, 24);
  run(*h, 8 * 10, 200);  // toward it: into its field, which reaches 64 out
  CHECK(door.state != 0);
  run(*h, 8 * 10);
  CHECK(door.origin.z == 122);  // up by its height (bounds a unit wider each side) less the lip
  place(*h, -600, 0, 24);       // away from its field
  run(*h, 8 * 40);              // 3 s open, then down at 200 units/s
  CHECK(door.origin.z == 0 && door.state == 0);
}

// The door's field reaches 64 units out from its box, and a player whose box only meets its face
// opens it: the door's west face is at x -300, so a player at -380 (box to -364) opens it and one
// half a unit further back does not.
TEST(a_door_opens_for_a_player_whose_box_just_meets_its_field_64_out) {
  auto near = open_hall();
  run(*near, 40);
  place(*near, -380, 0, 24);
  run(*near, 8 * 10);
  CHECK(near->e("func_door").state != 0);
  auto far = open_hall();
  run(*far, 40);
  place(*far, -380.5f, 0, 24);
  run(*far, 8 * 10);
  CHECK(far->e("func_door").state == 0);
}

TEST(a_push_sets_the_velocity_a_hurt_takes_health_and_a_pad_teleports) {
  auto h = open_hall();
  run(*h, 40);
  place(*h, 650, 0, 24);
  run(*h, 1);
  CHECK_MSG(h->p().move.velocity[2] / 8 > 300, std::to_string(h->p().move.velocity[2] / 8));
  place(*h, 850, 0, 24);
  run(*h, 8 * 10);
  CHECK(h->p().health < 100 && h->p().alive);
  CHECK(h->s().obituaries.empty());
  place(*h, -800, 150, 24);
  int bursts = 0;  // its sound at the pad and at the exit
  for (int i = 0; i < 2; i++) {
    const int64_t before = h->s().out.events_total;
    run(*h, 1);
    const auto& ev = h->s().out.events;
    for (size_t k = 0; k < ev.size(); k++)
      if (h->s().out.events_total - int64_t(ev.size() - k) >= before &&
          ev[k].text == "misc/tele1.wav")
        bursts++;
  }
  CHECK_MSG(bursts == 2, std::to_string(bursts));
  CHECK(h->p().move.origin[0] == 300 * 8 && h->p().move.origin[1] == -150 * 8);
  CHECK(h->p().view_angles.y == 90);
}

// g_teleporter_nofreeze 1, a match server's: the player leaves the exit at the speed he came in
// along the ground, turned the exit's way (90: along +y), with no hold.
TEST(a_teleporter_without_the_freeze_keeps_the_speed_along_the_exits_way) {
  auto h = open_hall();
  run(*h, 40);
  h->r.console("g_teleporter_nofreeze 1");
  place(*h, -800, 150, 24);
  h->p().move.velocity[0] = 300 * 8;  // running east into the pad
  run(*h, 1);
  CHECK(h->p().move.origin[1] / 8 > -160 && h->p().move.origin[1] / 8 < -100);  // at the exit
  CHECK_MSG(h->p().move.velocity[1] > 250 * 8,
            std::to_string(h->p().move.velocity[1] / 8));  // less a frame of friction
  CHECK(std::abs(h->p().move.velocity[0]) < 8 * 8);
  CHECK((h->p().move.flags & ge::classic::kSqTimeTeleport) == 0);
  // 0, the game as it was made: stopped dead and held.
  h->r.console("g_teleporter_nofreeze 0");
  place(*h, -800, 150, 24);
  h->p().move.velocity[0] = 300 * 8;
  run(*h, 1);
  CHECK(h->p().move.velocity[0] == 0 && h->p().move.velocity[1] == 0);
}

TEST(a_trigger_once_fires_the_level_change_outside_deathmatch) {
  auto h = open_hall("0");
  run(*h, 40);
  CHECK(h->r->pending_map.empty());
  place(*h, -975, 0, 24);
  run(*h, 2);
  CHECK(h->r->pending_map == "next");
}

// A trigger let into a case reaches whoever is pressed flat against it: its field is three units
// wider than its brush (strike's receptacle, which nobody could set off).
TEST(a_trigger_fires_for_a_player_pressed_flat_against_its_brush) {
  for (const float gap : {0.03f, 2.5f, 3.5f}) {
    auto h = open_hall("0");
    run(*h, 40);
    place(*h, -950 + 16 + gap, 0, 24);
    run(*h, 2);
    CHECK_MSG((h->r->pending_map == "next") == (gap < 3), std::to_string(gap));
  }
}

TEST(a_swing_door_turns_in_nine_frames_opens_its_portal_and_stops_a_line_where_it_points) {
  auto h = open_hall();
  run(*h, 40);
  place(*h, -600, 0, 24);
  sv::Q2Entity& door = h->e("func_door_rotating");
  const auto across = [&] {  // a line across where the open door stands
    return sv::map_trace(h->s(), {-50, -170, 40}, {}, {}, {50, -170, 40}, sh::kSqSolid);
  };
  CHECK(across().fraction == 1);
  CHECK(h->s().portals.size() == 2 && h->s().portals[1] == 0);
  sv::map_use_targets(h->s(), h->called("go_swing"), -1);
  for (int f = 1; f <= 9; f++) {
    frames(*h, 1);
    if (f < 9) CHECK_MSG(door.angles.y > 0 && door.angles.y < 90, std::to_string(door.angles.y));
  }
  frames(*h, 1);
  CHECK_MSG(door.angles.y == 90 && door.state == 2, std::to_string(door.angles.y));
  CHECK(h->s().portals[1] == 1);
  const ge::classic::Q2Trace t = across();
  CHECK_MSG(t.fraction < 1 && t.entity == sv::map_row(h->named("func_door_rotating")),
            std::to_string(t.fraction));
  CHECK_MSG(t.end.x > -6 && t.end.x < -3,
            std::to_string(t.end.x));  // its near face, 4 from the hinge
  run(*h, 8 * 50);                     // 3 s, then back
  CHECK(door.angles.y == 0 && door.state == 0 && h->s().portals[1] == 0);
}

TEST(a_turntable_spins_from_the_start_carries_its_rider_round_and_stops_when_used) {
  auto h = open_hall();
  run(*h, 40);
  sv::Q2Entity& table = h->e("func_rotating");
  place(*h, 224, -200, 16 + 24 + 1);
  run(*h, 8 * 2);  // landed on it
  const float at = table.angles.y;
  const int16_t yaw = h->p().move.delta_angles[1];
  frames(*h, 10);  // 90 degrees at 90 a second
  CHECK_MSG(table.angles.y - at > 89.9f && table.angles.y - at < 90.1f,
            std::to_string(table.angles.y - at));
  const float x = float(h->p().move.origin[0]) / 8, y = float(h->p().move.origin[1]) / 8;
  // A quarter turn round (200, −200): from 24 out on +x to about 24 out on +y.
  CHECK_MSG(x > 190 && x < 210 && y > -185 && y < -170,
            std::to_string(x) + " " + std::to_string(y));
  // His view barely turns: each frame's 9 degrees count as 9 of a turn's 65536 parts.
  CHECK_MSG(h->p().move.delta_angles[1] - yaw == 90,
            std::to_string(h->p().move.delta_angles[1] - yaw));
  sv::map_use_targets(h->s(), h->called("stop_table"), -1);
  const float stopped = table.angles.y;
  frames(*h, 3);
  CHECK(table.angles.y == stopped);
}

// lab's saw: its box is as wide every way as it turns, and he died walking past, a stride off it.
TEST(a_turning_blade_cuts_by_its_touch_and_not_beside_it) {
  auto h = open_hall();
  run(*h, 40);
  sv::Q2Entity& table = h->e("func_rotating");
  table.spawnflags |= 16;  // hurts whoever touches it
  table.dmg = 60;
  place(*h, 255, -145, 25);  // off its corners, inside the cube they sweep
  frames(*h, 10);
  CHECK_MSG(h->p().health == 100, std::to_string(h->p().health));
  place(*h, 244, -200, 25);
  frames(*h, 4);
  CHECK_MSG(h->p().health < 100, std::to_string(h->p().health));
}

// One of Quake's maps under these rules (classic remix) brings its own teleporters: the player
// comes out 27 over the far end's marker, turned its way and leaving at 300 units/s, with no hold.
TEST(on_one_of_quakes_maps_its_teleporters_take_the_player_as_quake_does) {
  auto h = open_hall("1", 10, true);
  run(*h, 40);
  CHECK(!h->e("trigger_teleport").gone && !h->e("info_teleport_destination").gone);
  place(*h, -680, 120, 24);
  run(*h, 1);
  const sv::Q2Player& p = h->p();
  CHECK_MSG(
      p.move.origin[0] / 8 == 100 && p.move.origin[1] / 8 >= 100 && p.move.origin[1] / 8 < 110,
      std::to_string(p.move.origin[0] / 8) + " " + std::to_string(p.move.origin[1] / 8));
  CHECK_MSG(std::abs(z_of(p) - 32) < 2, std::to_string(z_of(p)));
  CHECK(p.view_angles.y == 90);
  CHECK_MSG(p.move.velocity[1] / 8 > 250, std::to_string(p.move.velocity[1] / 8));
  CHECK((p.move.flags & ge::classic::kSqTimeTeleport) == 0);
  // The named one takes nobody until it is used, then for a fifth of a second.
  place(*h, -680, -120, 24);
  run(*h, 4);
  CHECK(h->p().move.origin[0] / 8 == -680);
  sv::map_use_targets(h->s(), h->called("spring"), 0);
  run(*h, 1);
  CHECK(h->p().move.origin[0] / 8 == 100);
  run(*h, 40);
  place(*h, -680, -120, 24);
  run(*h, 4);
  CHECK(h->p().move.origin[0] / 8 == -680);
}

// A player who walks into a Quake map's button presses it, and it slides in by its own size less
// its lip: 16 deep, 4 left out.
TEST(on_one_of_quakes_maps_a_button_walked_into_goes_in_by_its_own_size) {
  auto h = open_hall("1", 10, true);
  run(*h, 40);
  place(*h, 516, 200, 24);
  run(*h, 30, 200, 90);
  const sv::Q2Entity& b = h->e("func_button");
  CHECK_MSG(b.state != 0, std::to_string(h->p().move.origin[1] / 8.0));
  CHECK_MSG(std::abs(b.open.y - b.closed.y - 12) < 0.01f, std::to_string(b.open.y - b.closed.y));
}

// A button that slides out at the player pushes them back and arrives, where Quake II's own would
// stop against them and never fire.
TEST(on_one_of_quakes_maps_a_button_pushes_the_player_in_its_way) {
  auto h = open_hall("1", 10, true);
  run(*h, 40);
  place(*h, 616, 200, 24);
  sv::Q2Entity* out = nullptr;
  for (sv::Q2Entity& e : h->s().entities)
    if (e.model == "*12") out = &e;
  CHECK(out != nullptr);
  run(*h, 30, 200, 90);
  run(*h, 80);
  CHECK_MSG(std::abs(out->origin.y + 12) < 0.1f, std::to_string(out->origin.y));
  CHECK(float(h->p().move.origin[1]) / 8 < 216);  // pushed off its face at 224
}

TEST(a_named_light_switches_its_style) {
  auto h = open_hall();
  run(*h, 8);
  CHECK(h->r->world.lightstyles[33] == "m");
  sv::map_use_targets(h->s(), h->called("switch"), -1);
  CHECK(h->r->world.lightstyles[33] == "a");
  sv::map_use_targets(h->s(), h->called("switch"), -1);
  CHECK(h->r->world.lightstyles[33] == "m");
}

TEST(in_coop_the_plat_waits_coop_elevator_delay_for_the_others) {
  auto h = open_hall("0");
  h->r.console("coop 1");
  run(*h, 40);
  sv::map_use_targets(h->s(), h->named("trigger_relay"), -1);
  frames(*h, 20);
  const float bottom = h->e("func_plat").origin.z;
  place(*h, 448, 0, 6 + 24 + 1);
  frames(*h, 8);  // 0.8 s: still waiting
  CHECK_MSG(h->e("func_plat").origin.z == bottom, std::to_string(h->e("func_plat").origin.z));
  frames(*h, 25);  // past the second, and up
  CHECK(h->e("func_plat").origin.z == 0);
  CHECK_MSG(z_of(h->p()) > 136 + 23 && z_of(h->p()) < 136 + 26, std::to_string(z_of(h->p())));
}

TEST(in_coop_weapons_stay_and_a_holder_takes_each_copy_once) {
  for (const char* pickup : {"1", "0"}) {
    auto h = open_hall("0");
    h->r.console("coop 1");
    h->r.console(std::string("coop_pickup_weapons ") + pickup);
    run(*h, 40);
    std::vector<int> guns;
    for (size_t i = 0; i < h->s().entities.size(); i++)
      if (h->s().entities[i].classname == "weapon_shotgun") guns.push_back(static_cast<int>(i));
    CHECK(guns.size() == 2);
    const int shells = static_cast<int>(sv::SqAmmo::shells);
    auto stand_on = [&](int gun) {
      const sv::Q2Entity& g = h->s().entities[size_t(gun)];
      place(*h, g.origin.x, g.origin.y, g.origin.z + 24);
      frames(*h, 2);
      place(*h, -600, 0, 24);  // off again
      frames(*h, 2);
    };
    stand_on(guns[0]);
    const int first = h->p().body.ammo[shells];
    CHECK(first > 0);
    CHECK(!h->s().entities[size_t(guns[0])].hidden && !h->s().entities[size_t(guns[0])].gone);
    CHECK(h->s().entities[size_t(guns[0])].coop_taken);
    stand_on(guns[0]);  // a copy he has taken: refused
    CHECK(h->p().body.ammo[shells] == first);
    stand_on(guns[1]);  // a copy nobody has taken: his once with coop_pickup_weapons 1
    CHECK_MSG((h->p().body.ammo[shells] > first) == (pickup[0] == '1'),
              std::string(pickup) + ": " + std::to_string(h->p().body.ammo[shells]));
  }
}

TEST(a_monster_on_the_lowered_plat_rides_it_up_and_one_at_a_door_opens_it) {
  auto h = open_hall("0");
  run(*h, 40);
  h->p().notarget = true;  // the monster minds its own business
  place(*h, -900, 200, 24);
  sv::Q2Entity& m = h->e("monster_infantry");
  sv::map_use_targets(h->s(), h->named("trigger_relay"), -1);
  frames(*h, 20);  // the plat down: its top 6 above the floor
  m.origin = {416, -20, 6 + 24 + 1};
  h->s().monsters[0].enemy = -1;  // whatever it saw before she hid
  frames(*h, 3);                  // settled on it
  CHECK_MSG(m.origin.z > 29 && m.origin.z < 32, std::to_string(m.origin.x) + " " +
                                                    std::to_string(m.origin.y) + " " +
                                                    std::to_string(m.origin.z));
  place(*h, 478, 30, 6 + 24 + 1);  // she steps on beside it: it rises with both
  run(*h, 8 * 25);
  CHECK_MSG(m.origin.z > 136 + 23 && m.origin.z < 136 + 26, std::to_string(m.origin.z));
  // At the door: its field opens it.
  sv::Q2Entity& door = h->e("func_door");
  m.origin = {-340, 0, 24};
  h->s().monsters[0].enemy = -1;
  frames(*h, 2);
  CHECK(door.state != 0);
}

TEST(a_secret_door_shot_slides_aside_then_along_its_arrow_waits_and_comes_home_silently) {
  auto h = open_hall();
  run(*h, 40);
  const int i = h->named("func_door_secret");
  sv::Q2Entity& d = h->s().entities[size_t(i)];
  CHECK(d.solid && d.on);
  CHECK(sv::map_damage(h->s(), i, 0, 1, {}, false));
  run(*h, 8 * 5);  // 12 units at 50 a second
  CHECK_MSG(d.origin.y == -12 && d.origin.x == 0, std::to_string(d.origin.y));
  run(*h, 8 * 30);  // the second's pause, then 66 along +x
  CHECK_MSG(d.origin.x == 66 && d.origin.y == -12, std::to_string(d.origin.x));
  CHECK(!d.on);
  CHECK(sv::map_damage(h->s(), i, 0, 1, {}, false) == false);  // no use while away
  run(*h, 8 * 100);  // its wait of 5 s, back, a second, home
  CHECK(d.origin.x == 0 && d.origin.y == 0 && d.on);
  for (const auto& ev : h->s().out.events) CHECK(ev.text.find("doors/") == std::string::npos);
}

TEST(an_item_and_a_body_on_the_plat_ride_it_up) {
  auto h = open_hall();
  run(*h, 40);
  sv::map_use_targets(h->s(), h->named("trigger_relay"), -1);
  frames(*h, 20);  // down at the bottom: its top 6 above the floor
  sv::Q2Entity& gun = h->e("weapon_shotgun");
  gun.origin = {485, 35, 6 + 15};  // clear of his box
  sv::Q2Body& body = h->s().bodies[0];
  body.live = true;
  body.origin = {410, -35, 6 + 24};
  place(*h, 448, 0, 6 + 24 + 1);
  run(*h, 8 * 25);  // it rises with him on it
  CHECK_MSG(gun.origin.z > 136 + 14 && gun.origin.z < 136 + 16, std::to_string(gun.origin.z));
  CHECK_MSG(body.origin.z > 136 + 23 && body.origin.z < 136 + 25, std::to_string(body.origin.z));
  CHECK(!gun.gone && body.live);
}

// A player's box caught a fraction inside a monster's (the move's snap to the eighth-unit grid can
// leave him there) walks out of it, and only a move that stays inside is held: before, every move
// met the box at once and the two stood locked together for good (base1's script beside a soldier).
TEST(a_box_caught_inside_another_walks_out_of_it) {
  const sh::Vec3f mins{-16, -16, -24}, maxs{16, 16, 32};
  const sh::Vec3f lo{-723, 217, -48}, hi{-691, 249, 8};  // a soldier's box
  const sh::Vec3f in{-738.875f, 230, -24};               // an eighth of a unit into it
  sh::Vec3f n;
  CHECK(sv::sweep_box(in, in + sh::Vec3f{-8, 0, 0}, mins, maxs, lo, hi, n) < 0);  // away: free
  CHECK(sv::sweep_box(in, in + sh::Vec3f{0, 8, 0}, mins, maxs, lo, hi, n) == 0);  // along: held
  CHECK(sv::sweep_box(in, in, mins, maxs, lo, hi, n) == 0);                       // standing: in
  // From outside, the face is met where it was.
  const sh::Vec3f out{-747, 230, -24};
  CHECK_BITS(sv::sweep_box(out, out + sh::Vec3f{16, 0, 0}, mins, maxs, lo, hi, n), 0.5f);
  CHECK(n.x == -1);
}

// And the player's move is told he is in it all the way, so it never sets him down there: stopped
// at a swimmer's side he was put an eighth of a unit into it, and hung there (strike's pool).
TEST(a_box_held_inside_a_monster_is_solid_all_the_way) {
  auto h = open_hall("0");
  const sh::Vec3f mins{-16, -16, -24}, maxs{16, 16, 32};
  const sv::Q2Entity& m = h->e("monster_infantry");
  const float west = m.origin.x + m.mins.x - 16;  // his box's east face on its west one
  const auto at = [&](float x) {
    const sh::Vec3f p{x, m.origin.y, m.origin.z};
    return sv::map_trace(h->s(), p, mins, maxs, p, sh::kSqSolid | sh::kSqMonster, 0);
  };
  CHECK(at(west + 0.125f).start_solid && at(west + 0.125f).all_solid);
  CHECK(!at(west - 0.125f).start_solid && !at(west - 0.125f).all_solid);
}

// A box touching another's face meets it at once with that face's normal when it moves into it,
// is free moving off it or along it, and is not inside it: a hit at 0 with no normal had held him
// falling in place between two bodies by base2's south pool.
TEST(a_box_touching_a_face_meets_it_with_its_normal) {
  const sh::Vec3f mins{-16, -16, -24}, maxs{16, 16, 32};
  const sh::Vec3f lo{432, 336, -136}, hi{464, 368, -120};  // a body lying as scenery
  const sh::Vec3f at{480, 372, -120};                      // his box's west face on its east one
  sh::Vec3f n;
  CHECK_BITS(sv::sweep_box(at, at + sh::Vec3f{-8, 0, 0}, mins, maxs, lo, hi, n), 0.0f);
  CHECK(n.x == 1 && n.y == 0 && n.z == 0);
  CHECK(sv::sweep_box(at, at + sh::Vec3f{8, 0, 0}, mins, maxs, lo, hi, n) < 0);   // off it
  CHECK(sv::sweep_box(at, at + sh::Vec3f{0, -8, 0}, mins, maxs, lo, hi, n) < 0);  // along it
}

// lab has 1600 blocks, most of them lamps that only lit its bake; with an entity each, its last
// walls were numbered past the 1024 a client is ever sent.
TEST(a_lamp_nothing_switches_takes_no_entity) {
  auto h = open_hall("0");
  CHECK(h->called("lamp") >= 0);
  for (const sv::Q2Entity& e : h->s().entities) {
    CHECK(e.classname != "light" || !e.targetname.empty());
    if (e.block < 0) continue;  // each still knows its own block of the map's text
    CHECK(h->s().map->entities[size_t(e.block)].get_any_case("classname") == e.classname);
  }
}
