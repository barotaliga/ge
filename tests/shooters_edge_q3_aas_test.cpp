// Quake III Arena's bot map (games/q3/server/q3_aas.hpp, the kit's under the game's names): a small
// map of two areas side by side, one way from each into the other, written and read back the same;
// a point's area by the side of the wall it is on; a damaged file refused with the lump and the
// record named; the route across, timed from an area or from a bot's place, and refused when the
// way's kind or the goal's contents are not allowed or the goal is shut; a bot's hands jumping
// once until let go, and a bot on the floor walked across to a goal in the other room; items placed
// from the map's entities and handed over, and a bot choosing the item it wants most for the time
// to get there, avoiding what it took.
//
// ge:summary Tests Quake III Arena's bot map: written and read back, a point's area, damage refused
// ge:keywords q3 aas bot-map test q3_aas_read q3_aas_bytes q3_aas_area_at refusal q3_aas_route
// ge:skill bots shooter testing
#include <cmath>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/games/q3/server/q3_aas.hpp"
#include "shooters_edge/games/q3/server/q3_aas_move.hpp"
#include "shooters_edge/games/q3/server/q3_bot_goals.hpp"
#include "shooters_edge/games/q3/server/q3_bot_hands.hpp"
#include "shooters_edge/games/q3/server/q3_bot_move.hpp"
#include "shooters_edge/games/q3/server/q3_bot_settings.hpp"
#include "shooters_edge/games/q3/server/q3_bot_world.hpp"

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

// `n` boxes 128 units wide in a row along x, area k from x = 128 (k - 1) to 128 k, a walk each way
// through each face between neighbours; one cluster. The areas in `portals` are view portals.
sv::Q3Aas row_of_rooms(int32_t n, const std::vector<int32_t>& portals) {
  sv::Q3Aas a;
  a.boxes = {{sv::kQ3AasPresenceStand, 0, {-15, -15, -24}, {15, 15, 32}}};
  a.corners = {{0, 0, 0}, {0, -64, 0}, {0, 64, 0}};
  a.edges = {{{0, 0}}, {{1, 2}}};
  a.edge_index = {1};
  a.faces = {{}};
  a.areas = {{}};
  a.settings = {{}};
  a.ways = {{}};
  a.nodes = {{}};
  const int32_t walk = static_cast<int32_t>(sv::Q3Travel::walk);
  for (int32_t j = 1; j < n; ++j) {
    a.planes.push_back({{1, 0, 0}, 128.0f * static_cast<float>(j), 0});
    a.faces.push_back({j - 1, 0, 1, 0, j + 1, j});
  }
  for (int32_t k = 1; k <= n; ++k) {
    const auto first_face = static_cast<int32_t>(a.face_index.size());
    const auto first_way = static_cast<int32_t>(a.ways.size());
    const float left = 128.0f * static_cast<float>(k - 1);
    if (k > 1) {
      a.face_index.push_back(k - 1);
      a.ways.push_back({k - 1, -(k - 1), 1, {left + 1, 0, 0}, {left - 1, 0, 0}, walk, 12});
    }
    if (k < n) {
      a.face_index.push_back(-k);
      a.ways.push_back({k + 1, k, 1, {left + 127, 0, 0}, {left + 129, 0, 0}, walk, 12});
    }
    const auto faces = static_cast<int32_t>(a.face_index.size()) - first_face;
    a.areas.push_back(
        {k, faces, first_face, {left, -64, 0}, {left + 128, 64, 64}, {left + 64, 0, 0}});
    int32_t contents = 0;
    for (const int32_t p : portals) contents |= p == k ? sv::kQ3AasViewPortal : 0;
    a.settings.push_back({contents, sv::kQ3AasGrounded, sv::kQ3AasPresenceStand, 1, k - 1,
                          static_cast<int32_t>(a.ways.size()) - first_way, first_way});
    if (k < n) a.nodes.push_back({k - 1, {k + 1 < n ? k + 1 : -n, -k}});
  }
  a.clusters = {{}, {n, n, 0, 0}};
  return a;
}

}  // namespace

TEST(a_bot_map_written_reads_back_the_same) {
  const sv::Q3Aas made = two_rooms();
  const std::vector<uint8_t> bytes = ge::gen3::aas_bytes(made);
  sv::Q3Aas read;
  std::string error;
  CHECK_MSG(ge::gen3::aas_read(bytes, read, error), error);
  CHECK(read.version == 5 && read.map_checksum == 0x1234567);
  CHECK(read.areas.size() == size_t{3} && read.ways.size() == size_t{3});
  CHECK(read.ways[2].time == 13 && read.ways[2].area == 1);
  CHECK(ge::gen3::travel_of(read.ways[2]) == sv::Q3Travel::walk);
  CHECK((read.ways[2].kind & sv::kQ3TravelNotBlue) != 0);
  CHECK(read.areas[2].center.x == 64.0f);
  CHECK(read.face_index[1] == -1);
  CHECK(ge::gen3::aas_bytes(read) == bytes);
}

TEST(a_points_area_is_found_by_the_side_of_the_wall) {
  const sv::Q3Aas a = two_rooms();
  CHECK(ge::gen3::aas_area_at(a, {-40, 0, 16}) == 1);
  CHECK(ge::gen3::aas_area_at(a, {40, 0, 16}) == 2);
  CHECK(ge::gen3::aas_area_at(a, {0, 0, 16}) == 1);  // on the wall: the back side's
}

TEST(a_damaged_bot_map_is_refused_with_what_is_wrong) {
  std::string error;
  sv::Q3Aas read;
  std::vector<uint8_t> bytes = ge::gen3::aas_bytes(two_rooms());
  bytes[0] = 'X';
  CHECK(!ge::gen3::aas_read(bytes, read, error));
  CHECK_MSG(error.find("not a bot map") != std::string::npos, error);

  sv::Q3Aas bad = two_rooms();
  bad.ways[1].area = 9;
  CHECK(!ge::gen3::aas_read(ge::gen3::aas_bytes(bad), read, error));
  CHECK_MSG(error == "the bot map's way 1 points at area 9, outside 0..2", error);

  bad = two_rooms();
  bad.areas[1].face_count = 5;
  CHECK(!ge::gen3::aas_read(ge::gen3::aas_bytes(bad), read, error));
  CHECK_MSG(error.find("area 1 runs 5 faces from 1") != std::string::npos, error);

  bytes = ge::gen3::aas_bytes(two_rooms());
  bytes.resize(bytes.size() - 3);
  CHECK(!ge::gen3::aas_read(bytes, read, error));
  CHECK_MSG(error.find("lump") != std::string::npos, error);
}

TEST(the_route_across_is_timed_and_refused_when_not_allowed) {
  const sv::Q3Aas a = two_rooms();
  sv::Q3AasRoutes routes = ge::gen3::aas_routes(a);
  int32_t time = 0, way = 0;
  CHECK(ge::gen3::aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK_MSG(time == 13 && way == 1, std::to_string(time) + " " + std::to_string(way));
  // From a bot's own place: a third of the 63 units to the way's start more.
  const sh::Vec3f at{-64, 0, 0};
  CHECK(ge::gen3::aas_route(routes, 1, &at, 2, sv::q3tfl::kDefault, time, way));
  CHECK_MSG(time == 13 + 20, std::to_string(time));
  CHECK(ge::gen3::aas_route(routes, 2, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK(time == 1 && way == 0);
  // Walking not allowed, or air not allowed in the goal: no route.
  CHECK(!ge::gen3::aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault & ~sv::q3tfl::kWalk, time,
                             way));
  CHECK(!ge::gen3::aas_route(routes, 1, nullptr, 2, sv::q3tfl::kWalk, time, way));
  // The goal shut, then opened again.
  CHECK(ge::gen3::aas_open_area(routes, 2, false));
  CHECK(!ge::gen3::aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK(!ge::gen3::aas_open_area(routes, 2, true));
  CHECK(ge::gen3::aas_route(routes, 1, nullptr, 2, sv::q3tfl::kDefault, time, way));
  CHECK(ge::gen3::aas_area_time(a, 1, {0, 0, 0}, {300, 0, 0}) == 99);
}

TEST(a_body_is_stopped_where_it_cannot_stand_and_lines_name_their_areas) {
  sv::Q3Aas a = two_rooms();
  sv::Q3AasHit hit =
      ge::gen3::aas_trace(a, {-40, 0, 16}, {40, 0, 16}, sv::kQ3AasPresenceStand, nullptr, -1);
  CHECK(!hit.start_solid && hit.fraction == 1.0f && hit.last_area == 2);
  // The far room only for crouching: a standing body stops an eighth short of the cut, and an
  // eighth back again, on the wall's plane turned to face it.
  a.settings[2].presence = sv::kQ3AasPresenceCrouch;
  hit = ge::gen3::aas_trace(a, {-40, 0, 16}, {40, 0, 16}, sv::kQ3AasPresenceStand, nullptr, -1);
  CHECK_MSG(hit.fraction == 0.4984375f && hit.end.x == -0.25f,
            std::to_string(hit.fraction) + " " + std::to_string(hit.end.x));
  CHECK(hit.area == 2 && hit.last_area == 1 && hit.plane == 1);
  hit = ge::gen3::aas_trace(a, {40, 0, 16}, {-40, 0, 16}, sv::kQ3AasPresenceStand, nullptr, -1);
  CHECK(hit.start_solid && hit.fraction == 0.0f && hit.area == 2);
  const std::vector<sv::Q3AasCrossing> crossed =
      ge::gen3::aas_trace_areas(a, {-40, 0, 16}, {40, 0, 16}, 20);
  CHECK(crossed.size() == size_t{2} && crossed[0].area == 1 && crossed[1].area == 2);
  CHECK(crossed[1].at.x == 0.0f);
}

TEST(entities_are_linked_into_the_areas_their_boxes_touch) {
  const sv::Q3Aas a = two_rooms();
  sv::Q3AasLinks links;
  ge::gen3::aas_link(a, links, 5, {-10, -10, 0}, {10, 10, 10});
  CHECK(links.in_area[1].size() == size_t{1} && links.in_area[2].size() == size_t{1});
  ge::gen3::aas_link(a, links, 5, {10, -10, 0}, {20, 10, 10});
  CHECK(links.in_area[1].empty() && links.of_entity[5] == std::vector<int32_t>{2});
  CHECK(ge::gen3::aas_box_areas(a, {-20, 0, 0}, {-10, 1, 1}, 4) == std::vector<int32_t>{1});
  ge::gen3::aas_unlink(links, 5);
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
  CHECK(ge::gen3::aas_predict(a, nullptr, world,
                              ge::gen3::aas_physics_from(ge::gen3::bot_settings()), ask, move));
  CHECK_MSG(move.stopped_by == sv::q3se::kEnterArea && move.end_area == 2,
            std::to_string(move.stopped_by) + " " + std::to_string(move.frames));
  CHECK(move.end.x == 0.0f && move.frames > 0);
  // Asked nothing to stop on, it runs every frame.
  ask.stop = 0;
  CHECK(ge::gen3::aas_predict(a, nullptr, world,
                              ge::gen3::aas_physics_from(ge::gen3::bot_settings()), ask, move));
  CHECK(move.stopped_by == 0 && move.frames == 10 && move.end.x > 0);
  // The run a jump needs: up at 270, 100 units on at the same height.
  float speed = 0;
  CHECK(ge::gen3::aas_jump_run_speed(ge::gen3::aas_physics_from(ge::gen3::bot_settings()), 270,
                                     {0, 0, 0}, {100, 0, 0}, speed));
  CHECK_MSG(speed > 148.1f && speed < 148.2f, std::to_string(speed));
  CHECK(!ge::gen3::aas_jump_run_speed(ge::gen3::aas_physics_from(ge::gen3::bot_settings()), 270,
                                      {0, 0, 0}, {0, 0, 100}, speed));
  CHECK(!ge::gen3::aas_against_ladder(a, {-40, 0, 16}));
}

TEST(a_bots_hands_jump_once_until_they_are_let_go) {
  sv::Q3BotHands h;
  ge::gen3::bot_move(h, {1, 0, 0}, 900);
  CHECK(h.speed == sv::kQ3BotMostSpeed);
  ge::gen3::bot_act(h, sv::q3act::kJump);
  CHECK(h.actions & sv::q3act::kJump);
  ge::gen3::bot_hands_reset(h);
  // The jump is remembered for one frame: a second jump straight after is dropped.
  CHECK(h.speed == 0 && (h.actions & sv::q3act::kJumpedBefore));
  ge::gen3::bot_act(h, sv::q3act::kJump);
  CHECK(!(h.actions & sv::q3act::kJump));
  ge::gen3::bot_hands_reset(h);
  ge::gen3::bot_act(h, sv::q3act::kJump);
  CHECK(h.actions & sv::q3act::kJump);
}

TEST(a_bot_on_the_floor_walks_across_to_a_goal_in_the_other_room) {
  const sv::Q3Aas a = two_rooms();
  sv::Q3BotLib lib = ge::gen3::bot_lib(a, ge::gen3::bot_settings());
  sv::Q3BotMoveState ms;
  sv::Q3BotMoveInit init;
  init.origin = {-64, 0, 24};
  init.think_time = 0.1f;
  init.flags = sv::q3mfl::kOnGround;
  ge::gen3::bot_move_begin(ms, init);
  sv::Q3BotGoal goal;
  goal.origin = {64, 0, 24};
  goal.area = 2;
  const sv::Q3BotMoveResult r = ge::gen3::bot_move_to_goal(lib, ms, &goal, sv::q3tfl::kDefault);
  CHECK_MSG(!r.failure && !r.blocked, std::to_string(r.why));
  CHECK(ms.area == 1 && ms.last_way == 1);
  CHECK_MSG((r.travel & sv::kQ3TravelKindMask) == static_cast<int32_t>(sv::Q3Travel::walk),
            std::to_string(r.travel));
  const sv::Q3BotHands& h = lib.hands[0];
  CHECK_MSG(h.dir.x > 0.99f && h.speed > 0,
            std::to_string(h.dir.x) + " " + std::to_string(h.speed));
  // Without a goal there is nowhere to go.
  CHECK(ge::gen3::bot_move_to_goal(lib, ms, nullptr, sv::q3tfl::kDefault).failure);
}

// The hook's way (bot_grapple): walked to looking at its end, the hook thrown once aimed, held
// while it pulls, let go when the pull brings the bot no nearer; never taken unless allowed.
TEST(a_bot_rides_the_grappling_hooks_way_only_when_allowed) {
  sv::Q3Aas a = two_rooms();
  a.ways[1].kind = static_cast<int32_t>(sv::Q3Travel::grapple);
  a.ways[1].start = {-100, 0, 24};
  a.ways[1].end = {-8, 0, 24};
  sv::Q3BotLib lib = ge::gen3::bot_lib(a, ge::gen3::bot_settings());
  CHECK(lib.grapple_weapon == 10 && lib.missile_kind == 3);
  sv::Q3BotMoveState ms;
  sv::Q3BotGoal goal;
  goal.origin = {64, 0, 24};
  goal.area = 2;
  float clock = 1;
  sv::Q3BotHands& h = lib.hands[0];
  const auto frame = [&](sh::Vec3f at, sh::Vec3f view, int32_t flags, int32_t allowed) {
    clock += 0.1f;
    ge::gen3::bot_start_frame(lib, clock);
    ge::gen3::bot_hands_reset(h);
    sv::Q3BotMoveInit init;
    init.origin = at;
    init.view = view;
    init.think_time = 0.1f;
    init.flags = sv::q3mfl::kOnGround | flags;
    ge::gen3::bot_move_begin(ms, init);
    return ge::gen3::bot_move_to_goal(lib, ms, &goal, allowed);
  };
  // Not allowed: no way across.
  CHECK(frame({-120, 0, 24}, {}, 0, sv::q3tfl::kDefault).failure);
  constexpr int32_t kHook = sv::q3tfl::kDefault | sv::q3tfl::kGrapple;
  // Away from the start: walks there looking at the end, the hook in hand, no throw yet.
  sv::Q3BotMoveResult r = frame({-120, 0, 24}, {}, 0, kHook);
  CHECK(!r.failure && ms.last_way == 1);
  CHECK((r.flags & sv::q3mr::kMovementView) && (r.flags & sv::q3mr::kMovementWeapon));
  CHECK(r.weapon == 10 && h.dir.x > 0.99f && (h.actions & sv::q3act::kAttack) == 0);
  // At the start but looking elsewhere: it turns first.
  r = frame({-100, 0, 24}, {0, 90, 0}, 0, kHook);
  CHECK((h.actions & sv::q3act::kAttack) == 0 && !(ms.flags & sv::q3mfl::kActiveGrapple));
  // Aimed: thrown.
  r = frame({-100, 0, 24}, r.view, 0, kHook);
  CHECK((h.actions & sv::q3act::kAttack) != 0 && (ms.flags & sv::q3mfl::kActiveGrapple));
  // Pulled along: fire held.
  frame({-40, 0, 24}, r.view, sv::q3mfl::kGrapplePull, kHook);
  CHECK((h.actions & sv::q3act::kAttack) != 0 && ms.grapple_distance == 32);
  frame({-20, 0, 24}, r.view, sv::q3mfl::kGrapplePull, kHook);
  CHECK((h.actions & sv::q3act::kAttack) != 0);
  // Close to the end and no closer: let go, the way done.
  frame({-20, 0, 24}, r.view, sv::q3mfl::kGrapplePull, kHook);
  CHECK((h.actions & sv::q3act::kAttack) == 0 && !(ms.flags & sv::q3mfl::kActiveGrapple));
  CHECK((ms.flags & sv::q3mfl::kGrappleReset) != 0);
}

TEST(the_bot_librarys_settings_start_as_shipped_and_take_any_name) {
  sv::Q3BotSettings s = ge::gen3::bot_settings();
  CHECK(ge::gen3::bot_setting_number(s, "phys_jumpvel") == 270.0f);
  CHECK(ge::gen3::bot_setting(s, "weaponconfig") == "weapons.c");
  CHECK(!ge::gen3::bot_setting_changed(s, "maxclients"));
  ge::gen3::bot_setting_set(s, "maxclients", "8");
  ge::gen3::bot_setting_set(s, "bot_reloadcharacters", "1");
  CHECK(ge::gen3::bot_setting_changed(s, "bot_reloadcharacters"));
  CHECK(!ge::gen3::bot_setting_changed(s, "bot_reloadcharacters"));
  CHECK(ge::gen3::bot_setting_number(s, "maxclients") == 8.0f);
  CHECK(ge::gen3::bot_setting(s, "never_set").empty() &&
        ge::gen3::bot_setting_number(s, "never_set") == 0.0f);
  const sv::Q3AasPhysics p = ge::gen3::aas_physics_from(s);
  CHECK(p.max_steepness == 0.7f && p.max_step == 19.0f && p.friction == 6.0f);
}

TEST(the_bots_world_keeps_the_entities_handed_over_and_the_maps_movers) {
  const sv::Q3Aas a = two_rooms();
  // A map of the world and one plat, model 1.
  ge::bsp::Map map;
  map.models.resize(2);
  map.models[1].mins[0] = -32;
  map.models[1].maxs[0] = 32;
  map.models[1].maxs[2] = 8;
  ge::bsp::Entity world, plat_entity;
  world.pairs = {{"classname", "worldspawn"}};
  plat_entity.pairs = {{"classname", "func_plat"}, {"model", "*1"}};
  map.entities = {world, plat_entity};
  const std::vector<sv::Q3BotModel> models = ge::gen3::bot_models(map);
  CHECK(models.size() == size_t{2} && models[1].kind == sv::Q3BotModelKind::plat &&
        models[0].kind == sv::Q3BotModelKind::other);
  sh::Vec3f lo, hi;
  ge::gen3::bot_model_box(models, 1, {0, 90, 0}, lo, hi);
  CHECK(lo.x == -hi.x && hi.x > 32.0f && hi.y == hi.x);

  sv::Q3BotLib lib = ge::gen3::bot_lib(a, ge::gen3::bot_settings(), models);
  CHECK(lib.entities.entities.size() == size_t{1024});
  ge::gen3::bot_start_frame(lib, 1.0f);
  sv::Q3BotEntityState plat;
  plat.kind = sv::kQ3BotMoverKind;
  plat.solid = sv::q3bsolid::kModel;
  plat.model = 1;
  plat.origin = {-64, 0, 0};
  CHECK(ge::gen3::bot_world_update(lib.entities, a, lib.links, 7, &plat, 1.0f));
  sv::Q3BotEntityState item;
  item.solid = sv::q3bsolid::kTrigger;
  item.origin = {60, 10, 0};
  CHECK(ge::gen3::bot_world_update(lib.entities, a, lib.links, 9, &item, 1.0f));
  CHECK(!ge::gen3::bot_world_update(lib.entities, a, lib.links, 5000, &item, 1.0f));
  // The plat takes its model's box and stands in the first room; the item is in the second.
  CHECK(lib.entities.entities[7].state.maxs.x == 32.0f);
  CHECK(ge::gen3::bot_entity_area(a, lib.links, 7) == 1);
  CHECK(ge::gen3::bot_entity_area(a, lib.links, 9) == 2);
  sh::Vec3f at;
  CHECK(ge::gen3::bot_mover_origin(lib.entities, 1, at) && at.x == -64.0f);
  CHECK(!ge::gen3::bot_mover_origin(lib.entities, 2, at));
  CHECK(ge::gen3::bot_entity_model(lib.entities, 7) == 1);
  CHECK(ge::gen3::bot_nearest_entity(lib.entities, {-40, 20, 50}, 1) == 7);
  CHECK(ge::gen3::bot_nearest_entity(lib.entities, {0, 0, 0}, 1) == 0);
  CHECK(ge::gen3::bot_next_entity(lib.entities, -1) == 7 &&
        ge::gen3::bot_next_entity(lib.entities, 7) == 9);
  // A frame later only the plat is handed over: the item leaves the areas.
  ge::gen3::bot_start_frame(lib, 1.1f);
  plat.origin.z = 16;
  CHECK(ge::gen3::bot_world_update(lib.entities, a, lib.links, 7, &plat, 1.1f));
  ge::gen3::bot_start_frame(lib, 1.2f);
  CHECK(ge::gen3::bot_entity_area(a, lib.links, 9) == 0);
  CHECK(ge::gen3::bot_entity_area(a, lib.links, 7) == 1);
  const sv::Q3BotEntity& e = lib.entities.entities[7];
  CHECK(e.before.z == 0.0f && e.state.origin.z == 16.0f && e.since > 0.09f && e.since < 0.11f);
}

namespace {

// A floor at z = 0 under the two rooms.
sv::Q3AasWorld floor_world() {
  sv::Q3AasWorld w;
  w.contents = [](void*, sh::Vec3f p) { return p.z < 0 ? 1 : 0; };
  w.trace = [](void*, sh::Vec3f from, sh::Vec3f mins, sh::Vec3f, sh::Vec3f to, int32_t, int32_t,
               sv::Q3AasWorldHit& hit) {
    hit = {};
    hit.end = to;
    const float low_from = from.z + mins.z, low_to = to.z + mins.z;
    if (low_from < 0) {
      hit.start_solid = true;
      hit.fraction = 0;
      hit.end = from;
      hit.entity = sv::kQ3AasWorldEntity;
    } else if (low_to < 0) {
      hit.fraction = low_from / (low_from - low_to);
      hit.end = from + (to - from) * hit.fraction;
      hit.entity = sv::kQ3AasWorldEntity;
    }
  };
  return w;
}

ge::bsp::Entity map_entity(std::vector<std::pair<std::string, std::string>> pairs) {
  ge::bsp::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

}  // namespace

TEST(a_bot_chooses_the_item_it_wants_most_for_the_way_and_avoids_what_it_took) {
  const std::map<std::string, std::string> files{
      {"items.c",
       "#define WEAPON 2\n"
       "iteminfo \"item_near\" { name \"Near\" modelindex 5 type WEAPON index 1 respawntime 20\n"
       "  mins {-15,-15,-15} maxs {15,15,15} }\n"
       "iteminfo \"item_far\" { name \"Far\" modelindex 6 index 2 mins {-15,-15,-15}\n"
       "  maxs {15, 15, 15} }\n"},
      {"w.c", "weight \"item_near\" return 10;\nweight \"item_far\" return 50;\n"},
      {"bad.c", "iteminfo \"x\" { name \"X\" respawntime 2 colour 3 }"}};
  const ge::gen3::ScriptOpen open = [files](const std::string& p, std::string& t) {
    const auto f = files.find(p);
    if (f == files.end()) return false;
    t = f->second;
    return true;
  };
  sv::Q3BotItems items;
  CHECK(ge::gen3::bot_read_item_kinds(open, "items.c", items.kinds, items.notes));
  CHECK(items.kinds.size() == 2 && items.kinds[0].type == 2 && items.kinds[0].respawn == 20.0f);
  CHECK(items.kinds[1].maxs.y == 15.0f && items.kinds[1].model_index == 6);
  std::vector<sv::Q3BotItemKind> bad;
  CHECK(!ge::gen3::bot_read_item_kinds(open, "bad.c", bad, items.notes));
  CHECK_MSG(items.notes.back().find("colour") != std::string::npos, items.notes.back());

  const sv::Q3Aas a = two_rooms();
  sv::Q3BotLib lib = ge::gen3::bot_lib(a, ge::gen3::bot_settings());
  lib.world = floor_world();
  const std::vector<ge::bsp::Entity> map{
      map_entity({{"classname", "worldspawn"}}),
      map_entity({{"classname", "item_near"}, {"origin", "-96 0 40"}}),
      map_entity({{"classname", "item_far"}, {"origin", "96 0 40"}}),
      map_entity({{"classname", "item_far"}, {"origin", "100 40 40"}, {"notfree", "1"}}),
      map_entity({{"classname", "target_location"}, {"origin", "64 0 16"}, {"message", "Hall"}}),
      map_entity({{"classname", "info_camp"}, {"origin", "-64 0 16"}, {"range", "64"}})};
  ge::gen3::bot_items_for_level(items, lib, map);
  CHECK_MSG(items.level.size() == 3, std::to_string(items.level.size()));
  // The newest first; each dropped to the floor.
  CHECK(items.level.back().number == 1 && items.level.back().origin.z == 15.0f);
  CHECK(items.level.back().goal_area == 1 && items.level[1].goal_area == 2);
  CHECK(ge::gen3::bot_goal_name(items, 2) == "Far");
  sv::Q3BotGoal spot;
  CHECK(ge::gen3::bot_place_goal(items, "hall", spot) && spot.area == 2);
  CHECK(ge::gen3::bot_camp_goal(items, 0, spot) == 1 && spot.area == 1);
  CHECK(ge::gen3::bot_camp_goal(items, 1, spot) == 0);

  // No entity handed over yet: no item is a goal.
  sv::Q3BotWeightBook book;
  book.open = open;
  sv::Q3BotGoalState gs;
  CHECK(ge::gen3::bot_goal_weights(gs, book, items, "w.c"));
  const std::vector<int32_t> inventory(8, 0);
  const sh::Vec3f bot{-64, 0, 24};
  CHECK(!ge::gen3::bot_choose_long_goal(gs, items, lib, bot, inventory, sv::q3tfl::kDefault));
  // The game hands the items over, still, two frames running; the free-for-all keeps out the
  // third.
  for (int frame = 0; frame < 2; ++frame) {
    ge::gen3::bot_start_frame(lib, lib.time);
    for (int32_t i = 0; i < 2; ++i) {
      sv::Q3BotEntityState st;
      st.kind = items.item_entity;
      st.model = items.kinds[static_cast<size_t>(i)].model_index;
      st.origin = items.level[i == 0 ? 2 : 1].origin;
      ge::gen3::bot_world_update(lib.entities, a, lib.links, 10 + i, &st, lib.time);
    }
    ge::gen3::bot_update_items(items, lib);
    lib.time += 0.1f;
  }
  CHECK(items.level.size() == 3 && items.level.back().entity == 10 && items.level[1].entity == 11);
  // Near weighs 10 in the bot's own area, Far 50 across the way: Near first, then Far while Near
  // is still gone, then nothing.
  sv::Q3BotGoal goal;
  CHECK(ge::gen3::bot_choose_long_goal(gs, items, lib, bot, inventory, sv::q3tfl::kDefault));
  CHECK(ge::gen3::bot_top_goal(gs, goal) && goal.number == 1 && goal.flags == sv::q3gfl::kItem);
  CHECK_MSG(ge::gen3::bot_avoid_goal_time(gs, 1, lib.time) == 20.0f,
            std::to_string(ge::gen3::bot_avoid_goal_time(gs, 1, lib.time)));
  CHECK(ge::gen3::bot_choose_long_goal(gs, items, lib, bot, inventory, sv::q3tfl::kDefault));
  CHECK(ge::gen3::bot_top_goal(gs, goal) && goal.number == 2 && goal.area == 2);
  CHECK(ge::gen3::bot_second_goal(gs, goal) && goal.number == 1);
  // Far has no respawn time: it is avoided for the usual 30 seconds.
  CHECK(ge::gen3::bot_avoid_goal_time(gs, 2, lib.time) == 30.0f);
  CHECK(!ge::gen3::bot_choose_long_goal(gs, items, lib, bot, inventory, sv::q3tfl::kDefault));
  // Near forgotten: chosen again; a near goal needs the way back to the long goal no longer.
  ge::gen3::bot_forget_avoid_goal(gs, 1, lib.time);
  ge::gen3::bot_reset_goals(gs);
  CHECK(ge::gen3::bot_avoid_goal_time(gs, 2, lib.time) == 0.0f);
  CHECK(!ge::gen3::bot_choose_near_goal(gs, items, lib, bot, inventory, sv::q3tfl::kDefault,
                                        nullptr, 0.5f));
  CHECK(ge::gen3::bot_choose_near_goal(gs, items, lib, bot, inventory, sv::q3tfl::kDefault, nullptr,
                                       100));
  CHECK(ge::gen3::bot_top_goal(gs, goal) && goal.number == 1);
  // Touching: a standing body's box against the goal's.
  CHECK(ge::gen3::bot_touching_goal({-96 + 30, 0, 15 + 39}, goal));
  CHECK(!ge::gen3::bot_touching_goal({-96 + 31, 0, 15}, goal));
  // Taken: not handed over for half a second, seen from the bot's eye.
  for (int frame = 0; frame < 6; ++frame) {
    ge::gen3::bot_start_frame(lib, lib.time);
    lib.time += 0.1f;
  }
  CHECK(ge::gen3::bot_goal_seen_gone(lib, 0, {-64, 0, 50}, goal));
}

// Detour spots: portal areas on the way, touching ones one patch with its spot nearest the middle;
// an area that is no portal is none.
TEST(a_detour_spot_is_a_patch_of_portal_areas_on_the_way) {
  const sv::Q3Aas a = row_of_rooms(6, {2, 4, 5});
  sv::Q3AasRoutes routes = ge::gen3::aas_routes(a);
  const sh::Vec3f start{64, 0, 0};
  const std::vector<sv::Q3Detour> spots =
      ge::gen3::aas_detours(routes, start, 1, 6, sv::q3tfl::kDefault, 32);
  std::string got;
  for (const sv::Q3Detour& d : spots)
    got += std::to_string(d.area) + ":" + std::to_string(d.out) + "/" + std::to_string(d.on) + "/" +
           std::to_string(d.added) + " ";
  CHECK_MSG(spots.size() == 2, got);
  // Area 2 alone; areas 4 and 5 touch: one patch, its spot the first of the two nearest its middle.
  CHECK(spots.size() == 2 && spots[0].area == 2 && spots[1].area == 4);
  CHECK(spots.size() == 2 && spots[1].out > 0 && spots[1].on > 0);
  CHECK(ge::gen3::aas_detours(routes, start, 1, 6, sv::q3tfl::kDefault, 1).size() <= 1);
  CHECK(ge::gen3::aas_detours(routes, start, 0, 6, sv::q3tfl::kDefault, 32).empty());
}

// A goal in the bot's own area is walked at slower and slower over the last 100 units; a goal run
// past (no_slow_approach) is gone at full speed.
TEST(a_goal_run_past_is_approached_at_full_speed) {
  const sv::Q3Aas a = two_rooms();
  for (const bool run_past : {false, true}) {
    sv::Q3BotLib lib = ge::gen3::bot_lib(a, ge::gen3::bot_settings());
    sv::Q3BotMoveState ms;
    sv::Q3BotMoveInit init;
    init.origin = {40, 0, 24};
    init.think_time = 0.1f;
    init.flags = sv::q3mfl::kOnGround;
    ge::gen3::bot_move_begin(ms, init);
    sv::Q3BotGoal goal;
    goal.origin = {64, 0, 24};
    goal.area = 2;
    goal.no_slow_approach = run_past;
    const sv::Q3BotMoveResult r = ge::gen3::bot_move_to_goal(lib, ms, &goal, sv::q3tfl::kDefault);
    CHECK(!r.failure && !r.blocked);
    // 24 units left: four times that, 96, unless run past.
    const float speed = lib.hands[0].speed;
    CHECK_MSG(run_past ? speed == 400.0f : speed == 96.0f, std::to_string(speed));
  }
}

// LOOK AHEAD: after a move along a way, a view round the corner: the goal once the route enters
// its area, else the end of the first way well nearer the goal; only when the game asks for it.
TEST(a_bot_looks_ahead_along_its_route_when_asked) {
  const auto look_from = [](const sv::Q3Aas& a, sh::Vec3f goal_at, int32_t goal_area, bool asked,
                            sv::Q3BotMoveResult& r) {
    sv::Q3BotLib lib = ge::gen3::bot_lib(a, ge::gen3::bot_settings());
    sv::Q3BotMoveState ms;
    ms.look_ahead = asked;
    sv::Q3BotMoveInit init;
    init.origin = {64, 0, 24};
    init.think_time = 0.1f;
    init.flags = sv::q3mfl::kOnGround;
    ge::gen3::bot_move_begin(ms, init);
    sv::Q3BotGoal goal;
    goal.origin = goal_at;
    goal.area = goal_area;
    r = ge::gen3::bot_move_to_goal(lib, ms, &goal, sv::q3tfl::kDefault);
  };
  sv::Q3BotMoveResult r;
  // Three rooms: the next way after the bot's enters the goal's room, so the view is at the goal.
  const sv::Q3Aas three = row_of_rooms(3, {});
  look_from(three, {320, 64, 24}, 3, true, r);
  CHECK(!r.failure && (r.flags & sv::q3mr::kLookAhead));
  const float yaw = std::atan2(64.0f, 320.0f - 64.0f) * 57.2957795f;
  CHECK_MSG(std::abs(r.look.y - yaw) < 0.05f, std::to_string(r.look.y));
  look_from(three, {320, 64, 24}, 3, false, r);
  CHECK(!(r.flags & sv::q3mr::kLookAhead));
  // A long row: the view is a way's end straight down the row, well short of the goal.
  const sv::Q3Aas row = row_of_rooms(9, {});
  look_from(row, {1100, 0, 24}, 9, true, r);
  CHECK(r.flags & sv::q3mr::kLookAhead);
  CHECK_MSG(std::abs(r.look.y) < 0.01f, std::to_string(r.look.y));
  // In the goal's own room there is no way, and no look ahead.
  look_from(two_rooms(), {100, 0, 24}, 2, true, r);
  CHECK(!(r.flags & sv::q3mr::kLookAhead));
}
