// A HOLDER'S BLIND ROCKETS AT THE SERVER'S RECORDED FIGHTS (bot/brain/spam.hpp,
// `hot_spam_targets`): the victims' ends of a hot file's hits and kills merged into spots, the
// heaviest first, a spot with too few hits left out, the world's deaths and the attackers' ends
// never a spot, each spot on the floor under the players' origins.
//
// ge:summary Tests: the hot file's fights as a holder's blind rocket spots
// ge:keywords test hotspam hot_spam_targets hot-file danger-spots spam blind-rockets
// ge:skill shooterbots testing
#include <string>

#include "bot/brain/spam.hpp"
#include "check.hpp"

namespace sb = ge::shooterbots;

namespace {

sb::HotEvent hit(float ax, float ay, float vx, float vy, int32_t damage) {
  sb::HotEvent e;
  e.kind = sb::HotKind::hit;
  e.from = {ax, ay, 24};
  e.at = {vx, vy, 24};
  e.damage = damage;
  e.what = "rl";
  return e;
}

}  // namespace

TEST(the_heaviest_fights_are_the_spots_and_a_few_hits_are_none) {
  sb::HotSpots h;
  // A busy corner at (1000, 0): ten rocket hits round it, one a kill.
  for (int k = 0; k < 10; k++)
    h.events.push_back(hit(0, 0, 1000 + 8.0f * static_cast<float>(k), 0, 60));
  h.events.back().kind = sb::HotKind::kill;
  // A quieter one at (0, 2000): six hits.
  for (int k = 0; k < 6; k++)
    h.events.push_back(hit(0, 0, 0, 2000 + 8.0f * static_cast<float>(k), 20));
  // Two hits alone at (-3000, 0): too few to be a spot.
  for (int k = 0; k < 2; k++) h.events.push_back(hit(0, 0, -3000, 0, 100));
  // The world's deaths and hurts make no spot, however many.
  for (int k = 0; k < 20; k++) {
    sb::HotEvent d;
    d.kind = k % 2 ? sb::HotKind::death : sb::HotKind::hurt;
    d.at = {500, 500, 24};
    d.damage = 30;
    d.what = "lava";
    h.events.push_back(d);
  }
  const auto spots = sb::hot_spam_targets(h);
  CHECK(spots.size() == 2);
  if (spots.size() != 2) return;
  CHECK(spots[0].x > 1000 && spots[0].x < 1080 && spots[0].y == 0);  // the busy corner first
  CHECK(spots[1].x == 0 && spots[1].y > 2000);
  CHECK(spots[0].z == 4);  // on the floor under the origins (24 above it)
}

TEST(a_map_with_no_file_has_no_spots) { CHECK(sb::hot_spam_targets(sb::HotSpots{}).empty()); }
