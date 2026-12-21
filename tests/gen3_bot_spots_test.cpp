// Where a character goes in a fight (gen3/bot_spots.hpp), over five rooms in a row: the soonest
// hidden room away from an enemy, passed over when the game sees into it or someone is in it, no
// crossing of seen rooms from out of sight, the search's limit and its mark; and the soonest room
// round a place to attack from, within its range and the game's leave.
//
// ge:summary Test: the hiding area and the attack spot searched over the bot map
// ge:keywords test bot hide hiding-area attack-spot area-sight bot_hiding_area bot_attack_spot
// ge:skill gen3 bots testing
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "gen3/aas.hpp"
#include "gen3/aas_cache.hpp"
#include "gen3/bot_spots.hpp"

namespace gn = ge::gen3;
namespace sh = ge::shooter;

namespace {

constexpr int32_t kRooms = 5;
constexpr float middle(int32_t area) { return -64.0f + 128.0f * static_cast<float>(area - 1); }

// Areas 1 to 5 west to east, 128 wide from x = -128, one cluster, a walk each way between
// neighbours, solid west of the first.
gn::Aas five_rooms() {
  gn::Aas a;
  a.version = 8;
  a.areas.resize(kRooms + 1);
  a.settings.resize(kRooms + 1);
  a.ways.push_back({});
  a.nodes.push_back({});
  const auto walk = static_cast<int32_t>(gn::Travel::walk);
  for (int32_t i = 1; i <= kRooms; ++i) {
    const float west = middle(i) - 64, east = middle(i) + 64;
    a.areas[static_cast<size_t>(i)] = {i, 0, 0, {west, -64, 0}, {east, 64, 64}, {middle(i), 0, 0}};
    const auto first = static_cast<int32_t>(a.ways.size());
    if (i < kRooms) a.ways.push_back({i + 1, 0, 0, {east - 1, 0, 0}, {east + 1, 0, 0}, walk, 20});
    if (i > 1) a.ways.push_back({i - 1, 0, 0, {west + 1, 0, 0}, {west - 1, 0, 0}, walk, 20});
    a.settings[static_cast<size_t>(i)] = {0,
                                          gn::kAasGrounded,
                                          gn::kAasPresenceStand,
                                          1,
                                          i - 1,
                                          static_cast<int32_t>(a.ways.size()) - first,
                                          first};
    // Node i cuts at the room's west side: behind it the rooms before (solid for the first).
    a.planes.push_back({{1, 0, 0}, west, 0});
  }
  // From the last room's west side down to the first's: in front the room, behind the next node.
  for (int32_t i = kRooms; i >= 1; --i)
    a.nodes.push_back({i - 1, {-i, i > 1 ? kRooms - i + 2 : 0}});
  a.clusters = {{}, {kRooms, kRooms, 0, 0}};
  return a;
}

// A cache whose `rows[i]` holds the areas area i sees (bit j for area j; 0: no row).
gn::AasCache sight_of(const std::vector<uint64_t>& rows) {
  gn::AasCache c;
  c.area_count = kRooms + 1;
  c.cluster_count = 2;
  c.sight.resize(kRooms + 1);
  c.floor.resize(kRooms + 1);
  for (int32_t i = 1; i <= kRooms; ++i) {
    const auto a = static_cast<size_t>(i);
    if (rows[a] != 0) c.sight[a] = {rows[a]};
    c.floor[a] = {middle(i), 0, 0};
  }
  return c;
}

constexpr uint64_t bit(int32_t area) { return uint64_t{1} << area; }

// A game that says yes to every area but `refused`, or only to `only`, and counts.
struct Game {
  int32_t refused = 0, only = 0, asked = 0;
};
bool all_but(void* user, int32_t area, sh::Vec3f) {
  Game& g = *static_cast<Game*>(user);
  ++g.asked;
  return g.only != 0 ? area == g.only : area != g.refused;
}

struct Fight {
  gn::Aas aas = five_rooms();
  gn::BotLib lib = gn::bot_lib(aas, gn::bot_settings());
  gn::BotHideWork hide_work;
  gn::BotAttackWork attack_work;
  sh::Vec3f floor;
  int32_t hide(const gn::AasCache& cache, const gn::BotHide& ask) {
    return gn::bot_hiding_area(lib, cache, ask, hide_work, floor);
  }
  int32_t attack(const gn::AasCache& cache, const gn::BotAttack& ask) {
    return gn::bot_attack_spot(lib, cache, ask, attack_work, floor);
  }
};

constexpr sh::Vec3f kSelf{160, 0, 24};   // in area 3, nearer its west side
constexpr sh::Vec3f kEnemy{448, 0, 24};  // in area 5

}  // namespace

TEST(the_soonest_room_the_enemy_does_not_see_hides) {
  Fight f;
  CHECK(gn::bot_way_area(f.lib, kSelf) == 3 && gn::bot_way_area(f.lib, kEnemy) == 5);
  // The enemy sees 3, 4 and 5: 2 hides.
  const gn::AasCache cache =
      sight_of({0, bit(1), bit(2), bit(3), bit(4), bit(3) | bit(4) | bit(5)});
  gn::BotHide ask{.self = kSelf, .enemy = kEnemy};
  CHECK(f.hide(cache, ask) == 2);
  CHECK(f.floor.x == middle(2));
  // The game still sees its floor point: on to 1, each room asked once.
  Game game{.refused = 2};
  ask.hidden = {all_but, &game};
  CHECK(f.hide(cache, ask) == 1);
  CHECK(game.asked == 2);
  // A room with no sight row never hides.
  const gn::AasCache bare = sight_of({0, 0, 0, bit(3), bit(4), bit(5)});
  CHECK(f.hide(bare, {.self = kSelf, .enemy = kEnemy}) == 0);
}

TEST(no_way_toward_a_far_enemy_is_taken) {
  Fight f;
  // Only 4, beside the enemy, is out of its sight.
  const gn::AasCache cache =
      sight_of({0, bit(1), bit(2), bit(3), bit(4), bit(1) | bit(2) | bit(3) | bit(5)});
  CHECK(f.hide(cache, {.self = kSelf, .enemy = kEnemy}) == 0);
}

TEST(beside_the_enemy_the_nearest_room_hides_unless_someone_is_in_it) {
  Fight f;
  const gn::AasCache cache = sight_of({0, bit(1), bit(2), bit(3), bit(4), bit(5)});
  gn::BotHide ask{.self = kSelf, .enemy = {170, 0, 24}};
  CHECK(f.hide(cache, ask) == 2);
  Game game{.only = 2};
  ask.taken = {all_but, &game};
  CHECK(f.hide(cache, ask) == 4);
}

TEST(out_of_sight_a_seen_room_is_never_crossed) {
  Fight f;
  const gn::AasCache cache = sight_of({0, bit(1), bit(2), bit(3), bit(4), bit(2) | bit(5)});
  CHECK(f.hide(cache, {.self = kSelf, .enemy = kEnemy}) == 1);
  CHECK(f.hide(cache, {.self = kSelf, .enemy = kEnemy, .unseen = true}) == 0);
}

TEST(a_hiding_search_past_its_limit_marks_its_buffers) {
  Fight f;
  const gn::AasCache cache = sight_of({0, bit(1), bit(2), bit(3), bit(4), bit(2) | bit(5)});
  gn::BotHide ask{.self = kSelf, .enemy = kEnemy, .most_ways = 2};
  CHECK(f.hide(cache, ask) == 0);  // 2 is reached but never walked from
  CHECK(f.hide_work.capped);
  ask.most_ways = gn::kHideMostWays;
  CHECK(f.hide(cache, ask) == 0);
  f.hide_work.capped = false;
  CHECK(f.hide(cache, ask) == 1);
  CHECK(!f.hide_work.capped);
}

TEST(the_soonest_room_round_a_place_that_the_enemy_sees_is_attacked_from) {
  Fight f;
  // The enemy in 4 sees 1, 2 and 3; the character in 1 looks round 3.
  const gn::AasCache cache =
      sight_of({0, bit(1), bit(2), bit(3), bit(1) | bit(2) | bit(3) | bit(4), bit(5)});
  gn::BotAttack ask{
      .self = {-64, 0, 24}, .centre = {middle(3), 0, 0}, .enemy = {middle(4), 0, 24}, .range = 200};
  CHECK(f.attack(cache, ask) == 2);  // 1 is out of range, 3 farther than 2
  CHECK(f.floor.x == middle(2));
  // Not from 2: the place's own room, reached back from it.
  Game game{.refused = 2};
  ask.can_attack = {all_but, &game};
  CHECK(f.attack(cache, ask) == 3);
  CHECK(game.asked == 2);
  // The limit after the first question: nothing further is looked at.
  ask.most_ways = 5;
  CHECK(f.attack(cache, ask) == 0);
  // Nothing in range.
  ask.most_ways = gn::kAttackMostWays;
  ask.range = 100;
  CHECK(f.attack(cache, ask) == 0);
}
