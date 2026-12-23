// Walls that come and go on a bot map (gen3/bot_walls.hpp), over two rooms built here with a near
// doorway a barrier stands in and a far one always open: the game's rule makes the barrier ground
// (without it, plain open ground a bot runs into), and names another kept file; while it stands the
// way leads round, with it gone straight through; the way with every wall open says what the detour
// costs and which wall is met; half out of its place it leaves a gap beside, under or over it only
// where a body fits, and a doorway two walls hold opens when the last one leaves; ground joined up
// wrongly is found and shut.
//
// ge:summary Test: a bot map's walls that come and go, their gaps, the way behind, false ground
// ge:keywords test bot-walls breakable-wall shut-area door-gap false-ground wall-on-way
// ge:skill gen3 bots testing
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

}  // namespace

TEST(the_games_rule_makes_a_barrier_ground_that_is_shut_while_it_stands) {
  const gn::Aas aas = built(&kRule);
  gn::AasRoutes routes = gn::aas_routes(aas);
  const int32_t straight = time_of(aas, routes);
  CHECK(straight > 0);
  gn::BotWalls walls = gn::bot_walls(aas);
  CHECK(gn::bot_walls_add(walls, aas, 40, 1, kGateLow, kGateHigh) == 0);
  CHECK(gn::bot_walls_see(walls, aas, routes, 0, {true, kGateLow, kGateHigh}));
  CHECK(!gn::bot_walls_see(walls, aas, routes, 0, {true, kGateLow, kGateHigh}));
  const int32_t round = time_of(aas, routes);
  CHECK(round > straight * 2);

  // What lies behind it, and which wall is met.
  const int32_t from = gn::aas_area_at(aas, kWest), to = gn::aas_area_at(aas, kEast);
  int32_t behind = 0;
  CHECK(gn::bot_wall_on_way(walls, aas, from, kWest, to, gn::tfl::kDefault, behind) == 0);
  CHECK(behind == straight);

  CHECK(gn::bot_walls_see(walls, aas, routes, 0, {}));
  CHECK(time_of(aas, routes) == straight);
  CHECK(gn::bot_wall_on_way(walls, aas, from, kWest, to, gn::tfl::kDefault, behind) == -1);
  CHECK(walls.shuts == 1 && walls.opens == 1);

  // Without the rule the build knows nothing of it: open ground, unmarked, a bot runs into it.
  const gn::Aas plain = built(nullptr);
  const auto marks = [](const gn::Aas& a) {
    int32_t n = 0;
    for (const gn::AasAreaSettings& s : a.settings) n += (s.contents & gn::kAasMover) != 0 ? 1 : 0;
    return n;
  };
  CHECK(marks(plain) == 0 && marks(aas) > 0);
}

TEST(a_rule_names_a_kept_file_of_its_own) {
  gn::BotSettings plain = gn::bot_settings(), ruled = plain, other = plain;
  constexpr gn::BotWallRule kOther{"test-2", barrier};
  ruled.walls = &kRule;
  other.walls = &kOther;
  const std::string a = gn::botmap_key("room", 7, plain, {});
  const std::string b = gn::botmap_key("room", 7, ruled, {});
  CHECK(a != b && b != gn::botmap_key("room", 7, other, {}));
}

TEST(a_doorway_two_walls_hold_opens_when_the_last_one_leaves) {
  const gn::Aas aas = built(&kRule);
  gn::AasRoutes routes = gn::aas_routes(aas);
  const int32_t straight = time_of(aas, routes);
  gn::BotWalls walls = gn::bot_walls(aas);
  CHECK(gn::bot_walls_add(walls, aas, 40, 1, kGateLow, kGateHigh) == 0);
  CHECK(gn::bot_walls_add(walls, aas, 41, 0, kGateLow, kGateHigh) == 1);  // found by its place
  const gn::BotWallNow there{true, kGateLow, kGateHigh};
  gn::bot_walls_see(walls, aas, routes, 0, there);
  gn::bot_walls_see(walls, aas, routes, 1, there);
  gn::bot_walls_see(walls, aas, routes, 0, {});
  CHECK(time_of(aas, routes) > straight);
  gn::bot_walls_drop(walls, routes);
  CHECK(time_of(aas, routes) == straight);
}

TEST(a_wall_half_out_of_its_place_leaves_a_gap_where_a_body_fits) {
  const gn::Aas aas = built(&kRule);
  const auto moved = [&](sh::Vec3f by) {
    return gn::bot_wall_gap(aas, kGateLow, kGateHigh, {true, kGateLow + by, kGateHigh + by});
  };
  CHECK(moved({0, 0, 0}).presence == 0);
  CHECK(moved({0, 24, 0}).presence == 0);  // a body is 30 wide
  const gn::BotWallGap side = moved({0, 40, 0});
  CHECK(side.presence == gn::kAasPresenceStand);
  CHECK(side.mins.y == 95 && side.maxs.y == 105 && side.mins.z == 24);
  CHECK(moved({0, -40, 0}).mins.y == 151);
  CHECK(moved({0, 0, 20}).presence == 0);
  CHECK(moved({0, 0, 44}).presence == gn::kAasPresenceCrouch);
  CHECK(moved({0, 0, 60}).presence == gn::kAasPresenceStand);
  CHECK(moved({0, 0, -100}).presence == 0);  // too tall yet to step over
  CHECK(moved({0, 0, -116}).presence == gn::kAasPresenceStand);

  gn::AasRoutes routes = gn::aas_routes(aas);
  gn::BotWalls walls = gn::bot_walls(aas);
  gn::bot_walls_add(walls, aas, 40, 1, kGateLow, kGateHigh);
  const sh::Vec3f ajar{0, 24, 0}, open{0, 40, 0};
  CHECK(gn::bot_walls_see(walls, aas, routes, 0, {true, kGateLow + ajar, kGateHigh + ajar}));
  CHECK(gn::bot_walls_see(walls, aas, routes, 0, {true, kGateLow + open, kGateHigh + open}));
  CHECK(!walls.all[0].shut);
}

TEST(ground_is_found_under_a_point_and_ground_joined_up_wrongly_is_shut) {
  gn::Aas aas = built(&kRule);
  sh::Vec3f at;
  CHECK(gn::bot_ground_under(aas, {120, 128, 90}, 128, &at) == gn::aas_area_at(aas, kWest));
  CHECK(at.x == 120 && at.y == 128);
  CHECK(gn::bot_ground_under(aas, {120, 128, 400}, 64) == 0);

  constexpr gn::BotFalseRule kRound{.slack = 32}, kEndlessOnly{.slack = -1};
  CHECK(gn::bot_false_ground(aas, kRound).empty());
  const int32_t west = gn::aas_area_at(aas, kWest);
  const gn::AasAreaSettings& s = aas.settings[static_cast<size_t>(west)];
  aas.ways[static_cast<size_t>(s.first_way)].start.x += 900;
  CHECK(gn::bot_false_ground(aas, kRound) == std::vector<int32_t>{west});
  // An area without an end: by its ways alone.
  CHECK(gn::bot_false_ground(aas, kEndlessOnly).empty());
  const sh::Vec3f end = aas.areas[static_cast<size_t>(west)].maxs;
  aas.areas[static_cast<size_t>(west)].maxs.x = 1e6f;
  CHECK(gn::bot_false_ground(aas, {.slack = -1, .endless = 800}) == std::vector<int32_t>{west});
  CHECK(gn::bot_false_ground(aas, {.endless = 5000}).empty());
  aas.areas[static_cast<size_t>(west)].maxs = end;
  gn::AasRoutes routes = gn::aas_routes(aas);
  gn::BotWalls walls = gn::bot_walls(aas);
  CHECK(gn::bot_shut_false_ground(walls, aas, routes, kRound) == 1);
  CHECK(routes.disabled[static_cast<size_t>(west)] &&
        walls.through.disabled[static_cast<size_t>(west)]);
}

TEST(ground_in_a_walls_place_is_its_own_though_marked_for_another) {
  gn::Aas aas = built(&kRule);
  gn::BotWalls first = gn::bot_walls(aas);
  CHECK(gn::bot_walls_add(first, aas, 40, 1, kGateLow, kGateHigh) == 0);
  // The mark a second wall in the same doorway left there, one this match has not brought in.
  const std::vector<int32_t> areas = first.all[0].areas;
  gn::AasAreaSettings& s = aas.settings[static_cast<size_t>(areas.back())];
  s.contents = (s.contents & ~(0xFF << gn::kAasModelShift)) | (6 << gn::kAasModelShift);
  gn::BotWalls walls = gn::bot_walls(aas);
  CHECK(gn::bot_walls_add(walls, aas, 40, 1, kGateLow, kGateHigh) == 0);
  CHECK(walls.all[0].areas == areas);
}
