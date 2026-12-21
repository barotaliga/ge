// The first place on a route that someone can see (gen3/bot_seen_route.hpp): over four rooms in a
// row, the start itself when its area sees the viewer's, the end of the first way into an area
// that does, the point a way into the viewer's own area was taken from, and no answer without a
// sight row, outside every area or with no route.
//
// ge:summary Test: the first point on the route toward a viewer that the viewer's area sees
// ge:keywords test bot first-seen area-sight route-cache bot_first_seen
// ge:skill gen3 bots testing
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/aas.hpp"
#include "gen3/aas_cache.hpp"
#include "gen3/bot_seen_route.hpp"

namespace gn = ge::gen3;
namespace sh = ge::shooter;

namespace {

// Areas 1 to 4 west to east, 128 wide from x = -128, one cluster, a walk each way between
// neighbours (ways 1-3 east, 4-6 west), cut by planes at x = 0, 128 and 256, solid west of -128.
gn::Aas four_rooms() {
  gn::Aas a;
  a.version = 8;
  a.planes = {{{1, 0, 0}, 0, 0}, {{1, 0, 0}, 128, 0}, {{1, 0, 0}, 256, 0}, {{1, 0, 0}, -128, 0}};
  a.areas.resize(5);
  a.settings.resize(5);
  for (int32_t i = 1; i <= 4; ++i) {
    const float west = -128.0f + 128.0f * static_cast<float>(i - 1);
    a.areas[static_cast<size_t>(i)] = {
        i, 0, 0, {west, -64, 0}, {west + 128, 64, 64}, {west + 64, 0, 0}};
  }
  const auto walk = static_cast<int32_t>(gn::Travel::walk);
  a.ways.push_back({});
  for (int32_t i = 1; i <= 3; ++i) {  // east: from area i into i + 1 over x = 128 (i - 1)
    const float x = 128.0f * static_cast<float>(i - 1);
    a.ways.push_back({i + 1, 0, 0, {x - 1, 0, 0}, {x + 1, 0, 0}, walk, 20});
  }
  for (int32_t i = 2; i <= 4; ++i) {  // west: from area i into i - 1
    const float x = 128.0f * static_cast<float>(i - 2);
    a.ways.push_back({i - 1, 0, 0, {x + 1, 0, 0}, {x - 1, 0, 0}, walk, 20});
  }
  // Area 1's only way is 1; areas 2 and 3 go east first, then west; area 4's only way is 6.
  a.settings[1] = {0, gn::kAasGrounded, gn::kAasPresenceStand, 1, 0, 1, 1};
  a.settings[2] = {0, gn::kAasGrounded, gn::kAasPresenceStand, 1, 1, 2, 2};
  a.settings[3] = {0, gn::kAasGrounded, gn::kAasPresenceStand, 1, 2, 2, 3};
  a.settings[4] = {0, gn::kAasGrounded, gn::kAasPresenceStand, 1, 3, 1, 6};
  // Reorder ways so each area's are consecutive: 1: [1]; 2: [2, 4]; 3: [3, 5]; 4: [6].
  const std::vector<gn::AasWay> w = a.ways;
  a.ways = {w[0], w[1], w[2], w[4], w[3], w[5], w[6]};
  a.nodes = {{}, {0, {2, 4}}, {1, {3, -2}}, {2, {-4, -3}}, {3, {-1, 0}}};  // solid west of -128
  a.clusters = {{}, {4, 4, 0, 0}};
  return a;
}

// The sight rows: `rows[i]` the areas area i sees (bit j for area j).
gn::AasCache sight_of(std::vector<uint64_t> rows) {
  gn::AasCache c;
  c.area_count = 5;
  c.cluster_count = 2;
  c.sight.resize(5);
  for (size_t i = 1; i < rows.size() && i < 5; ++i)
    if (rows[i] != 0) c.sight[i] = {rows[i]};
  c.floor.resize(5);
  return c;
}

constexpr int32_t kAllowed = gn::tfl::kDefault;
constexpr sh::Vec3f kStart{-64, 0, 24};   // in area 1
constexpr sh::Vec3f kViewer{320, 0, 24};  // in area 4

}  // namespace

TEST(a_start_its_viewer_sees_is_the_answer_itself) {
  const gn::Aas a = four_rooms();
  gn::BotLib lib = gn::bot_lib(a, gn::bot_settings());
  CHECK(gn::bot_way_area(lib, kStart) == 1 && gn::bot_way_area(lib, kViewer) == 4);
  sh::Vec3f at;
  // Area 1 sees area 4 (bit 4).
  CHECK(gn::bot_first_seen(lib, sight_of({0, 0b10010, 0, 0, 0b10000}), kStart, kViewer, kAllowed,
                           at));
  CHECK(at.x == kStart.x);
  // Both in one area.
  CHECK(gn::bot_first_seen(lib, sight_of({}), kStart, {-32, 0, 24}, kAllowed, at));
  CHECK(at.x == kStart.x);
}

TEST(the_end_of_the_first_way_into_a_seeing_area_is_the_answer) {
  const gn::Aas a = four_rooms();
  gn::BotLib lib = gn::bot_lib(a, gn::bot_settings());
  sh::Vec3f at;
  // Only area 3 sees area 4: the way from 2 into 3 ends at x = 129.
  CHECK(gn::bot_first_seen(lib, sight_of({0, 0b10, 0b100, 0b11000, 0b11000}), kStart, kViewer,
                           kAllowed, at));
  CHECK_MSG(at.x == 129.0f, std::to_string(at.x));
  // Area 2 sees area 4: the way from 1 into 2 ends at x = 1.
  CHECK(gn::bot_first_seen(lib, sight_of({0, 0b10, 0b10100, 0b1000, 0b10100}), kStart, kViewer,
                           kAllowed, at));
  CHECK(at.x == 1.0f);
}

TEST(a_way_into_the_viewers_area_answers_where_it_was_taken) {
  const gn::Aas a = four_rooms();
  gn::BotLib lib = gn::bot_lib(a, gn::bot_settings());
  sh::Vec3f at;
  // Nobody sees area 4 but itself: the walk reaches area 3 at x = 129 and its way leads into 4.
  CHECK(gn::bot_first_seen(lib, sight_of({0, 0b10, 0b100, 0b1000, 0b10000}), kStart, kViewer,
                           kAllowed, at));
  CHECK(at.x == 129.0f);
}

TEST(no_answer_without_a_sight_row_an_area_or_a_route) {
  const gn::Aas a = four_rooms();
  gn::BotLib lib = gn::bot_lib(a, gn::bot_settings());
  sh::Vec3f at;
  // The viewer's area has no row.
  CHECK(!gn::bot_first_seen(lib, sight_of({0, 0b10, 0b100, 0b1000, 0}), kStart, kViewer, kAllowed,
                            at));
  // A start outside every area.
  CHECK(!gn::bot_first_seen(lib, sight_of({0, 0, 0, 0, 0b10000}), {-900, 0, 24}, kViewer, kAllowed,
                            at));
  // Walking not allowed: no route.
  CHECK(!gn::bot_first_seen(lib, sight_of({0, 0b10, 0b100, 0b1000, 0b10000}), kStart, kViewer,
                            gn::tfl::kSwim, at));
}
