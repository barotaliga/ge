// Ground asked of the world (gen3/bot_ground.hpp), over two rooms with a near doorway a barrier may
// stand in and a far one always open: a body put in the midst of the marked ground shuts it while
// something stands there and opens it after, but not what is held shut besides; a pair of points
// is found beside a wall that leaves room and not beside one that leaves none; the place under a
// point is met though the point is two units under the floor; a thing's box has one place an area.
//
// ge:summary Test: marked ground shut by a body put there, the way beside a wall, places in a box
// ge:keywords test marked-ground wall-look way-beside-wall place-under places-in-box
// ge:skill gen3 bots testing
#include <algorithm>
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "gen3/aas.hpp"
#include "gen3/aas_route.hpp"
#include "gen3/bot_ground.hpp"
#include "gen3/bot_settings.hpp"
#include "gen3/bot_walls.hpp"
#include "gen3/botmap.hpp"

namespace {

namespace br = ge::brush;
namespace gn = ge::gen3;
namespace sh = ge::shooter;

bool barrier(const br::Map&, const br::Entity& e) { return e.get("classname") == "func_barrier"; }
constexpr gn::BotWallRule kRule{"test-1", barrier};

br::WorldBrush box(float x0, float y0, float z0, float x1, float y1, float z1) {
  const float lo[3] = {x0, y0, z0}, hi[3] = {x1, y1, z1};
  return br::box_brush(lo, hi, 1);
}

constexpr sh::Vec3f kWest{120, 128, 30}, kEast{392, 128, 30};
constexpr sh::Vec3f kGateLow{244, 80, 0}, kGateHigh{268, 176, 128};

// Two rooms, a wall between them at x 240 to 272; the barrier's doorway at y 80 to 176, the open
// one at y 400 to 496.
br::Map two_rooms() {
  br::BrushWorld w;
  w.models.push_back({
      box(-16, -16, -16, 528, 528, 0),
      box(-16, -16, 128, 528, 528, 144),
      box(-16, -16, 0, 0, 528, 128),
      box(512, -16, 0, 528, 528, 128),
      box(0, -16, 0, 512, 0, 128),
      box(0, 512, 0, 512, 528, 128),
      box(240, 0, 0, 272, 80, 128),
      box(240, 176, 0, 272, 400, 128),
      box(240, 496, 0, 272, 512, 128),
  });
  w.models.push_back({box(244, 80, 0, 268, 176, 128)});
  br::Entity spawn;
  spawn.pairs = {{"classname", "info_player_deathmatch"}, {"origin", "120 128 24"}};
  br::Entity gate;
  gate.pairs = {{"classname", "func_barrier"}, {"model", "*1"}};
  w.entities = {spawn, gate};
  std::vector<uint8_t> bytes;
  std::string error;
  br::Map map;
  CHECK(br::write_brush_world(w, &bytes, &error, br::Family::v38));
  CHECK(br::read_bsp(bytes, &map, &error));
  return map;
}

gn::Aas built(const gn::BotWallRule* rule) {
  gn::BotSettings settings = gn::bot_settings();
  settings.walls = rule;
  gn::Aas aas;
  std::string bytes, error;
  CHECK(gn::botmap_build(two_rooms(), 7, settings, {}, aas, bytes, error));
  return aas;
}

int32_t time_of(const gn::Aas& aas, gn::AasRoutes& routes) {
  int32_t time = 0, way = 0;
  const bool found = gn::aas_route(routes, gn::aas_area_at(aas, kWest), &kWest,
                                   gn::aas_area_at(aas, kEast), gn::tfl::kDefault, time, way);
  return found ? time : -1;
}

struct Box {
  sh::Vec3f mins, maxs;
};
bool meet(const Box& a, const Box& b) {
  return a.mins.x < b.maxs.x && a.maxs.x > b.mins.x && a.mins.y < b.maxs.y && a.maxs.y > b.mins.y &&
         a.mins.z < b.maxs.z && a.maxs.z > b.mins.z;
}

}  // namespace

TEST(marked_ground_is_shut_while_a_body_put_there_would_stand_in_something) {
  const gn::Aas aas = built(&kRule);
  gn::AasRoutes routes = gn::aas_routes(aas);
  gn::BotWalls walls = gn::bot_walls(aas);
  gn::BotMarkedGround ground = gn::bot_marked_ground(aas);
  CHECK(!ground.areas.empty());
  const int32_t straight = time_of(aas, routes);
  bool stands = true;
  const gn::BotStands there = [&](sh::Vec3f mins, sh::Vec3f maxs) {
    return stands && meet({mins, maxs}, {kGateLow, kGateHigh});
  };
  const sh::Vec3f half{17, 17, 23};
  CHECK(gn::bot_ground_look(ground, walls, routes, half, there) > 0);
  CHECK(gn::bot_ground_look(ground, walls, routes, half, there) == 0);
  CHECK(time_of(aas, routes) > straight * 2);
  // A bot that opened one for its own route has not opened it for good.
  for (const int32_t a : ground.areas) gn::aas_open_area(routes, a, true);
  gn::bot_held_again(walls, routes);
  CHECK(time_of(aas, routes) > straight * 2);
  stands = false;
  CHECK(gn::bot_ground_look(ground, walls, routes, half, there) > 0);
  CHECK(time_of(aas, routes) == straight);
  CHECK(ground.fills == ground.clears);

  // Held shut by something else besides, it stays so.
  stands = true;
  gn::bot_ground_look(ground, walls, routes, half, there);
  for (const int32_t a : ground.areas) gn::bot_hold_area(walls, routes, a, 1);
  stands = false;
  gn::bot_ground_look(ground, walls, routes, half, there);
  CHECK(time_of(aas, routes) > straight * 2);
}

TEST(marked_ground_without_an_end_is_judged_by_where_its_ways_are) {
  gn::Aas aas = built(&kRule);
  const int32_t area = gn::bot_marked_ground(aas).areas[0];
  gn::AasArea& a = aas.areas[static_cast<size_t>(area)];
  a.mins.x = -1e7f;
  a.center.x = -5e6f;
  const gn::BotMarkedGround ground = gn::bot_marked_ground(aas);
  CHECK(ground.probes[0].x > 200);
  CHECK(ground.probes[0].x < 320);
}

TEST(the_way_beside_a_wall_is_the_nearest_a_body_passes) {
  // The gate slid 60 along y: free from y 80 to 140 between the frame and the gate.
  const Box gate{kGateLow + sh::Vec3f{0, 60, 0}, kGateHigh + sh::Vec3f{0, 60, 0}};
  const std::array<Box, 3> solid{Box{{240, 0, 0}, {272, 80, 128}},
                                 Box{{240, 176, 0}, {272, 400, 128}}, gate};
  const gn::BotPasses passes = [&](sh::Vec3f from, sh::Vec3f to, sh::Vec3f mins, sh::Vec3f maxs) {
    for (int n = 0; n <= 32; ++n) {
      const sh::Vec3f p = from + (to - from) * (static_cast<float>(n) / 32);
      for (const Box& b : solid)
        if (meet({p + mins, p + maxs}, b)) return false;
    }
    return true;
  };
  gn::BotBesideAsk ask;
  ask.at = {216, 150, 24};
  ask.wall_mins = gate.mins;
  ask.wall_maxs = gate.maxs;
  const auto found = gn::bot_way_beside(ask, passes);
  CHECK(found.has_value());
  const gn::BotBeside way = found.value_or(gn::BotBeside{});
  CHECK(way.near.x == 204);
  CHECK(way.far.x == 308);
  CHECK(way.near.y == way.far.y);
  CHECK(way.near.y >= 98 && way.near.y <= 122);
  // From behind, the points change places.
  ask.at = {296, 150, 24};
  const auto back = gn::bot_way_beside(ask, passes);
  CHECK(back.has_value() && back->near.x == 308 && back->far.x == 204);
  // Too little room for a wider body (the far doorway is beyond its tries), or too few tries: none.
  ask.mins.y = -44;
  ask.tries = 10;
  CHECK(!gn::bot_way_beside(ask, passes));
  ask.mins.y = -18;
  ask.tries = 1;
  CHECK(!gn::bot_way_beside(ask, passes));
}

TEST(a_place_is_found_from_two_units_under_the_floor_and_one_for_each_area_of_a_box) {
  const gn::Aas aas = built(&kRule);
  CHECK(gn::bot_place_under(aas, {120, 128, -2}).area == 0);
  constexpr std::array<float, 3> kStarts{0, 12, 40};
  const gn::BotPlace place = gn::bot_place_under(aas, {120, 128, -2}, {.starts = kStarts});
  CHECK(place.area == gn::aas_area_at(aas, kWest));
  CHECK(place.at.x == 120 && place.at.z < 26);
  CHECK(gn::bot_place_under(aas, {120, 128, 90}, {.drop = 20}).area == 0);

  // Both rooms and the doorway between them, nearest to the middle first.
  gn::BotBoxAsk ask;
  ask.place.starts = kStarts;
  const std::vector<gn::BotPlace> all = gn::bot_places_in(aas, {120, 88, 0}, {392, 168, 80}, ask);
  CHECK(all.size() >= 3);
  const auto has = [&](sh::Vec3f p) {
    return std::any_of(all.begin(), all.end(),
                       [&](const gn::BotPlace& q) { return q.area == gn::aas_area_at(aas, p); });
  };
  CHECK(has(kWest));
  CHECK(has(kEast));
  // Inside the wall: nothing, until it is looked for further out.
  const sh::Vec3f lo{252, 20, 0}, hi{260, 40, 40};
  CHECK(gn::bot_places_in(aas, lo, hi, ask).empty());
  ask.wider = 48;
  CHECK(!gn::bot_places_in(aas, lo, hi, ask).empty());
}
