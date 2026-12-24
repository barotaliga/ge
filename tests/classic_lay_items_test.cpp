// A set of items laid over a map that has none (classic/lay_items.hpp): one a kind, on floors a
// player reaches, apart from each other and from the starts, the same set every time; a place no
// one reaches gets nothing, and a map too small for its set says so.
//
// ge:summary Test: items laid over the reachable floors, spread, apart from starts, repeatable
// ge:keywords test lay_items laid-items reach spread starts repeat too-small
// ge:skill classic testing
#include "shooters_edge/classic/lay_items.hpp"

#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooterbots_way_halls.hpp"

namespace {

namespace gc = ge::classic;
using ge::tests::Hall;

constexpr gc::ItemKind kKinds[] = {{"weapon_a", 0}, {"weapon_b", 0}, {"item_a", 1}, {"item_b", 1}};

void start_at(Hall& h, const char* origin) {
  ge::brush::Entity e;
  e.pairs = {{"classname", "info_player_deathmatch"}, {"origin", origin}};
  h.w.entities.push_back(e);
}

float across(ge::shooter::Vec3f a, ge::shooter::Vec3f b) {
  return std::hypot(a.x - b.x, a.y - b.y);
}

}  // namespace

TEST(a_set_is_spread_over_the_floors_a_player_reaches) {
  Hall h;
  h.room(0, 0, 0, 1024, 1024, 192);
  h.solid(512, 0, 0, 528, 1024, 192);  // the far half has no way in
  start_at(h, "64 64 24");
  h.build();
  std::vector<gc::LaidItem> set, again;
  std::string error;
  CHECK_MSG(gc::lay_items(h.map, kKinds, set, error), error);
  CHECK(set.size() == 4);
  if (set.size() != 4) return;
  for (size_t i = 0; i < set.size(); i++) {
    CHECK(set[i].class_name == kKinds[i].class_name);
    const ge::shooter::Vec3f at = set[i].floor;
    CHECK(at.x > 0 && at.x < 512 && at.y > 0 && at.y < 1024 && std::fabs(at.z) < 2);
    CHECK(across(at, {64, 64, 0}) > 90);
    for (size_t k = 0; k < i; k++) CHECK(across(at, set[k].floor) > 128);
  }
  CHECK(gc::lay_items(h.map, kKinds, again, error) && again.size() == set.size());
  for (size_t i = 0; i < again.size(); i++) CHECK(across(again[i].floor, set[i].floor) == 0);
}

TEST(a_map_with_no_start_or_no_room_for_a_set_says_so) {
  Hall bare;
  bare.room(0, 0, 0, 512, 512, 128);
  bare.build();
  std::vector<gc::LaidItem> set;
  std::string error;
  CHECK(!gc::lay_items(bare.map, kKinds, set, error) && !error.empty());
  Hall closet;
  closet.room(0, 0, 0, 64, 64, 128);
  start_at(closet, "32 32 24");
  closet.build();
  error.clear();
  CHECK(!gc::lay_items(closet.map, kKinds, set, error) && !error.empty());
}
