// Quake III Arena's bot map (q3/server/q3_aas.hpp) and its routes (q3_aas_route.hpp): a small map
// of two areas side by side, one way from each into the other, written and read back the same; a
// point's area by the side of the wall it is on; a damaged file refused with the lump and the
// record named; the route across, timed from an area or from a bot's place, and refused when the
// way's kind or the goal's contents are not allowed or the goal is shut; a bot's hands jumping
// once until let go, and a bot on the floor walked across to a goal in the other room.
//
// ge:summary Tests Quake III Arena's bot map: written and read back, a point's area, damage refused
// ge:keywords q3 aas bot-map test q3_aas_read q3_aas_bytes q3_aas_area_at refusal q3_aas_route
// ge:skill bots shooter testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/q3/server/q3_aas.hpp"
#include "shooters_edge/q3/server/q3_aas_move.hpp"
#include "shooters_edge/q3/server/q3_aas_route.hpp"
#include "shooters_edge/q3/server/q3_aas_sample.hpp"
#include "shooters_edge/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/q3/server/q3_bot_move.hpp"
#include "shooters_edge/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/q3/server/q3_bot_world.hpp"

namespace {

namespace sv = shooters_edge::server;
namespace sh = ge::shooter;

// Two boxes 128 units wide meeting at x = 0: area 1 on the -x side, area 2 on the +x side, a
// walk from each into the other through the face between them; one cluster, numbering its areas
// from 0.
sv::Q3Aas two_rooms() {
  sv::Q3Aas a;
  a.map_checksum = 0x1234567;
  a.boxes = {{sv::kQ3AasPresenceStand, 0, {-15, -15, -24}, {15, 15, 32}}};
  a.corners = {{0, 0, 0}, {0, -64, 0}, {0, 64, 0}};
  a.planes = {{{1, 0, 0}, 0, 0}, {{-1, 0, 0}, 0, 0}};
  a.edges = {{{0, 0}}, {{1, 2}}};
  a.edge_index = {1};
  a.faces = {{}, {0, 0, 1, 0, 2, 1}};
  a.face_index = {1, -1};
  a.areas = {{},
             {1, 1, 1, {-128, -64, 0}, {0, 64, 64}, {-64, 0, 0}},
             {2, 1, 0, {0, -64, 0}, {128, 64, 64}, {64, 0, 0}}};
  a.settings = {{},
                {0, sv::kQ3AasGrounded, sv::kQ3AasPresenceStand, 1, 0, 1, 1},
                {0, sv::kQ3AasGrounded, sv::kQ3AasPresenceStand, 1, 1, 1, 2}};
  const int32_t walk = static_cast<int32_t>(sv::Q3Travel::walk);
  a.ways = {{},
            {2, 1, 1, {-1, 0, 0}, {1, 0, 0}, walk, 12},
            {1, -1, 1, {1, 0, 0}, {-1, 0, 0}, walk | sv::kQ3TravelNotBlue, 13}};
  a.nodes = {{}, {0, {-2, -1}}};
  a.clusters = {{}, {2, 2, 0, 0}};
  return a;
}

}  // namespace

TEST(a_bot_map_written_reads_back_the_same) {
  const sv::Q3Aas made = two_rooms();
  const std::vector<uint8_t> bytes = sv::q3_aas_bytes(made);
  sv::Q3Aas read;
  std::string error;
  CHECK_MSG(sv::q3_aas_read(bytes, read, error), error);
  CHECK(read.version == 5 && read.map_checksum == 0x1234567);
  CHECK(read.areas.size() == size_t{3} && read.ways.size() == size_t{3});
  CHECK(read.ways[2].time == 13 && read.ways[2].area == 1);
  CHECK(sv::q3_travel_of(read.ways[2]) == sv::Q3Travel::walk);
  CHECK((read.ways[2].kind & sv::kQ3TravelNotBlue) != 0);
  CHECK(read.areas[2].center.x == 64.0f);
  CHECK(read.face_index[1] == -1);
  CHECK(sv::q3_aas_bytes(read) == bytes);
}

TEST(a_points_area_is_found_by_the_side_of_the_wall) {
  const sv::Q3Aas a = two_rooms();
  CHECK(sv::q3_aas_area_at(a, {-40, 0, 16}) == 1);
  CHECK(sv::q3_aas_area_at(a, {40, 0, 16}) == 2);
  CHECK(sv::q3_aas_area_at(a, {0, 0, 16}) == 1);  // on the wall: the back side's
}

TEST(a_damaged_bot_map_is_refused_with_what_is_wrong) {
  std::string error;
  sv::Q3Aas read;
  std::vector<uint8_t> bytes = sv::q3_aas_bytes(two_rooms());
  bytes[0] = 'X';
  CHECK(!sv::q3_aas_read(bytes, read, error));
  CHECK_MSG(error.find("not a bot map") != std::string::npos, error);

  sv::Q3Aas bad = two_rooms();
  bad.ways[1].area = 9;
  CHECK(!sv::q3_aas_read(sv::q3_aas_bytes(bad), read, error));
  CHECK_MSG(error == "the bot map's way 1 points at area 9, outside 0..2", error);

  bad = two_rooms();
  bad.areas[1].face_count = 5;
  CHECK(!sv::q3_aas_read(sv::q3_aas_bytes(bad), read, error));
  CHECK_MSG(error.find("area 1 runs 5 faces from 1") != std::string::npos, error);

  bytes = sv::q3_aas_bytes(two_rooms());
  bytes.resize(bytes.size() - 3);
  CHECK(!sv::q3_aas_read(bytes, read, error));
  CHECK_MSG(error.find("lump") != std::string::npos, error);
}

TEST(the_route_across_is_timed_and_refused_when_not_allowed) {
  const sv::Q3Aas a = two_rooms();
  sv::Q3AasRoutes routes = sv::q3_aas_routes(a);
  int32_t time = 0, way = 0;
  CHECK(sv::q3_aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK_MSG(time == 13 && way == 1, std::to_string(time) + " " + std::to_string(way));
  // From a bot's own place: a third of the 63 units to the way's start more.
  const sh::Vec3f at{-64, 0, 0};
  CHECK(sv::q3_aas_route(routes, 1, &at, 2, sv::q3tfl::kDefault, time, way));
  CHECK_MSG(time == 13 + 20, std::to_string(time));
  CHECK(sv::q3_aas_route(routes, 2, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK(time == 1 && way == 0);
  // Walking not allowed, or air not allowed in the goal: no route.
  CHECK(
      !sv::q3_aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault & ~sv::q3tfl::kWalk, time, way));
  CHECK(!sv::q3_aas_route(routes, 1, nullptr, 2, sv::q3tfl::kWalk, time, way));
  // The goal shut, then opened again.
  CHECK(sv::q3_aas_open_area(routes, 2, false));
  CHECK(!sv::q3_aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK(!sv::q3_aas_open_area(routes, 2, true));
  CHECK(sv::q3_aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK(sv::q3_aas_area_time(a, 1, {0, 0, 0}, {300, 0, 0}) == 99);
}

TEST(a_body_is_stopped_where_it_cannot_stand_and_lines_name_their_areas) {
  sv::Q3Aas a = two_rooms();
  sv::Q3AasHit hit =
      sv::q3_aas_trace(a, {-40, 0, 16}, {40, 0, 16}, sv::kQ3AasPresenceStand, nullptr, -1);
  CHECK(!hit.start_solid && hit.fraction == 1.0f && hit.last_area == 2);
  // The far room only for crouching: a standing body stops an eighth short of the cut, and an
  // eighth back again, on the wall's plane turned to face it.
  a.settings[2].presence = sv::kQ3AasPresenceCrouch;
  hit = sv::q3_aas_trace(a, {-40, 0, 16}, {40, 0, 16}, sv::kQ3AasPresenceStand, nullptr, -1);
  CHECK_MSG(hit.fraction == 0.4984375f && hit.end.x == -0.25f,
            std::to_string(hit.fraction) + " " + std::to_string(hit.end.x));
  CHECK(hit.area == 2 && hit.last_area == 1 && hit.plane == 1);
  hit = sv::q3_aas_trace(a, {40, 0, 16}, {-40, 0, 16}, sv::kQ3AasPresenceStand, nullptr, -1);
  CHECK(hit.start_solid && hit.fraction == 0.0f && hit.area == 2);
  const std::vector<sv::Q3AasCrossing> crossed =
      sv::q3_aas_trace_areas(a, {-40, 0, 16}, {40, 0, 16}, 20);
  CHECK(crossed.size() == size_t{2} && crossed[0].area == 1 && crossed[1].area == 2);
  CHECK(crossed[1].at.x == 0.0f);
}

TEST(entities_are_linked_into_the_areas_their_boxes_touch) {
  const sv::Q3Aas a = two_rooms();
  sv::Q3AasLinks links;
  sv::q3_aas_link(a, links, 5, {-10, -10, 0}, {10, 10, 10});
  CHECK(links.in_area[1].size() == size_t{1} && links.in_area[2].size() == size_t{1});
  sv::q3_aas_link(a, links, 5, {10, -10, 0}, {20, 10, 10});
  CHECK(links.in_area[1].empty() && links.of_entity[5] == std::vector<int32_t>{2});
  CHECK(sv::q3_aas_box_areas(a, {-20, 0, 0}, {-10, 1, 1}, 4) == std::vector<int32_t>{1});
  sv::q3_aas_unlink(links, 5);
  CHECK(links.in_area[2].empty());
}

TEST(a_bots_move_is_foreseen_until_it_enters_the_area_asked) {
  const sv::Q3Aas a = two_rooms();
  sv::Q3AasWorld world;
  sv::Q3AasMoveAsk ask;
  ask.origin = {-40, 0, 16};
  ask.wish = {400, 0, 0};
  ask.wish_frames = 10;
  ask.frames = 10;
  ask.stop = sv::q3se::kEnterArea;
  ask.stop_area = 2;
  sv::Q3AasMove move;
  CHECK(sv::q3_aas_predict(a, nullptr, world, sv::q3_aas_physics_from(sv::q3_bot_settings()), ask,
                           move));
  CHECK_MSG(move.stopped_by == sv::q3se::kEnterArea && move.end_area == 2,
            std::to_string(move.stopped_by) + " " + std::to_string(move.frames));
  CHECK(move.end.x == 0.0f && move.frames > 0);
  // Asked nothing to stop on, it runs every frame.
  ask.stop = 0;
  CHECK(sv::q3_aas_predict(a, nullptr, world, sv::q3_aas_physics_from(sv::q3_bot_settings()), ask,
                           move));
  CHECK(move.stopped_by == 0 && move.frames == 10 && move.end.x > 0);
  // The run a jump needs: up at 270, 100 units on at the same height.
  float speed = 0;
  CHECK(sv::q3_aas_jump_run_speed(sv::q3_aas_physics_from(sv::q3_bot_settings()), 270, {0, 0, 0},
                                  {100, 0, 0}, speed));
  CHECK_MSG(speed > 148.1f && speed < 148.2f, std::to_string(speed));
  CHECK(!sv::q3_aas_jump_run_speed(sv::q3_aas_physics_from(sv::q3_bot_settings()), 270, {0, 0, 0},
                                   {0, 0, 100}, speed));
  CHECK(!sv::q3_aas_against_ladder(a, {-40, 0, 16}));
}

TEST(a_bots_hands_jump_once_until_they_are_let_go) {
  sv::Q3BotHands h;
  sv::q3_bot_move(h, {1, 0, 0}, 900);
  CHECK(h.speed == sv::kQ3BotMostSpeed);
  sv::q3_bot_act(h, sv::q3act::kJump);
  CHECK(h.actions & sv::q3act::kJump);
  sv::q3_bot_hands_reset(h);
  // The jump is remembered for one frame: a second jump straight after is dropped.
  CHECK(h.speed == 0 && (h.actions & sv::q3act::kJumpedBefore));
  sv::q3_bot_act(h, sv::q3act::kJump);
  CHECK(!(h.actions & sv::q3act::kJump));
  sv::q3_bot_hands_reset(h);
  sv::q3_bot_act(h, sv::q3act::kJump);
  CHECK(h.actions & sv::q3act::kJump);
}

TEST(a_bot_on_the_floor_walks_across_to_a_goal_in_the_other_room) {
  const sv::Q3Aas a = two_rooms();
  sv::Q3BotLib lib = sv::q3_bot_lib(a, sv::q3_bot_settings());
  sv::Q3BotMoveState ms;
  sv::Q3BotMoveInit init;
  init.origin = {-64, 0, 24};
  init.think_time = 0.1f;
  init.flags = sv::q3mfl::kOnGround;
  sv::q3_bot_move_begin(ms, init);
  sv::Q3BotGoal goal;
  goal.origin = {64, 0, 24};
  goal.area = 2;
  const sv::Q3BotMoveResult r = sv::q3_bot_move_to_goal(lib, ms, &goal, sv::q3tfl::kDefault);
  CHECK_MSG(!r.failure && !r.blocked, std::to_string(r.why));
  CHECK(ms.area == 1 && ms.last_way == 1);
  CHECK_MSG((r.travel & sv::kQ3TravelKindMask) == static_cast<int32_t>(sv::Q3Travel::walk),
            std::to_string(r.travel));
  const sv::Q3BotHands& h = lib.hands[0];
  CHECK_MSG(h.dir.x > 0.99f && h.speed > 0,
            std::to_string(h.dir.x) + " " + std::to_string(h.speed));
  // Without a goal there is nowhere to go.
  CHECK(sv::q3_bot_move_to_goal(lib, ms, nullptr, sv::q3tfl::kDefault).failure);
}

TEST(the_bot_librarys_settings_start_as_shipped_and_take_any_name) {
  sv::Q3BotSettings s = sv::q3_bot_settings();
  CHECK(sv::q3_bot_setting_number(s, "phys_jumpvel") == 270.0f);
  CHECK(sv::q3_bot_setting(s, "weaponconfig") == "weapons.c");
  CHECK(!sv::q3_bot_setting_changed(s, "maxclients"));
  sv::q3_bot_setting_set(s, "maxclients", "8");
  sv::q3_bot_setting_set(s, "bot_reloadcharacters", "1");
  CHECK(sv::q3_bot_setting_changed(s, "bot_reloadcharacters"));
  CHECK(!sv::q3_bot_setting_changed(s, "bot_reloadcharacters"));
  CHECK(sv::q3_bot_setting_number(s, "maxclients") == 8.0f);
  CHECK(sv::q3_bot_setting(s, "never_set").empty() &&
        sv::q3_bot_setting_number(s, "never_set") == 0.0f);
  const sv::Q3AasPhysics p = sv::q3_aas_physics_from(s);
  CHECK(p.max_steepness == 0.7f && p.max_step == 19.0f && p.friction == 6.0f);
}

TEST(the_bots_world_keeps_the_entities_handed_over_and_the_maps_movers) {
  const sv::Q3Aas a = two_rooms();
  // A map of the world and one plat, model 1.
  ge::brush::Map map;
  map.models.resize(2);
  map.models[1].mins[0] = -32;
  map.models[1].maxs[0] = 32;
  map.models[1].maxs[2] = 8;
  ge::brush::Entity world, plat_entity;
  world.pairs = {{"classname", "worldspawn"}};
  plat_entity.pairs = {{"classname", "func_plat"}, {"model", "*1"}};
  map.entities = {world, plat_entity};
  const std::vector<sv::Q3BotModel> models = sv::q3_bot_models(map);
  CHECK(models.size() == size_t{2} && models[1].kind == sv::Q3BotModelKind::plat &&
        models[0].kind == sv::Q3BotModelKind::other);
  sh::Vec3f lo, hi;
  sv::q3_bot_model_box(models, 1, {0, 90, 0}, lo, hi);
  CHECK(lo.x == -hi.x && hi.x > 32.0f && hi.y == hi.x);

  sv::Q3BotLib lib = sv::q3_bot_lib(a, sv::q3_bot_settings(), models);
  CHECK(lib.entities.entities.size() == size_t{1024});
  sv::q3_bot_start_frame(lib, 1.0f);
  sv::Q3BotEntityState plat;
  plat.kind = sv::kQ3BotMoverKind;
  plat.solid = sv::q3bsolid::kModel;
  plat.model = 1;
  plat.origin = {-64, 0, 0};
  CHECK(sv::q3_bot_world_update(lib.entities, a, lib.links, 7, &plat, 1.0f));
  sv::Q3BotEntityState item;
  item.solid = sv::q3bsolid::kTrigger;
  item.origin = {60, 10, 0};
  CHECK(sv::q3_bot_world_update(lib.entities, a, lib.links, 9, &item, 1.0f));
  CHECK(!sv::q3_bot_world_update(lib.entities, a, lib.links, 5000, &item, 1.0f));
  // The plat takes its model's box and stands in the first room; the item is in the second.
  CHECK(lib.entities.entities[7].state.maxs.x == 32.0f);
  CHECK(sv::q3_bot_entity_area(a, lib.links, 7) == 1);
  CHECK(sv::q3_bot_entity_area(a, lib.links, 9) == 2);
  sh::Vec3f at;
  CHECK(sv::q3_bot_mover_origin(lib.entities, 1, at) && at.x == -64.0f);
  CHECK(!sv::q3_bot_mover_origin(lib.entities, 2, at));
  CHECK(sv::q3_bot_entity_model(lib.entities, 7) == 1);
  CHECK(sv::q3_bot_nearest_entity(lib.entities, {-40, 20, 50}, 1) == 7);
  CHECK(sv::q3_bot_nearest_entity(lib.entities, {0, 0, 0}, 1) == 0);
  CHECK(sv::q3_bot_next_entity(lib.entities, -1) == 7 && sv::q3_bot_next_entity(lib.entities, 7) == 9);
  // A frame later only the plat is handed over: the item leaves the areas.
  sv::q3_bot_start_frame(lib, 1.1f);
  plat.origin.z = 16;
  CHECK(sv::q3_bot_world_update(lib.entities, a, lib.links, 7, &plat, 1.1f));
  sv::q3_bot_start_frame(lib, 1.2f);
  CHECK(sv::q3_bot_entity_area(a, lib.links, 9) == 0);
  CHECK(sv::q3_bot_entity_area(a, lib.links, 7) == 1);
  const sv::Q3BotEntity& e = lib.entities.entities[7];
  CHECK(e.before.z == 0.0f && e.state.origin.z == 16.0f && e.since > 0.09f && e.since < 0.11f);
}
