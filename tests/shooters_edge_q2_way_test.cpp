// WAYS FOUND AND PLAYED BY QUAKE II'S OWN MOVE (kits/shooterbots/way.hpp, way_feet.hpp): each kind
// of leg on a map of brushes, up and down a ladder, stooped, through a narrow gap, through water,
// over gaps, gone by the player's commands (games/q2/defs/q2_step.hpp).
//
// ge:summary Tests: the way search's legs on a brush map played to their goals by Quake II's move
// ge:keywords test q2 way feet way_play q2_plays leap ladder stoop swim bank tight-gap
// ge:skill shooterbots classic testing
#include <string>

#include "check.hpp"
#include "shooterbots/way_play.hpp"
#include "shooterbots/way_world.hpp"
#include "shooterbots_way_halls.hpp"
#include "shooters_edge/games/q2/defs/q2_step.hpp"

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;
using ge::tests::Hall;

namespace {

sh::MoveSettings quake2() {
  sh::MoveSettings set;
  ge::classic::q2_plays(set);
  return set;
}

void plays(const Hall& h, sb::WayMemory& memory, sh::Vec3f from, sh::Vec3f to,
           const std::string& what, float health = 100) {
  sb::WaySearch search(memory);
  sb::WayPlaySettings how;
  how.limit_s = 20;
  how.health = health;
  how.asks = 2;
  const sb::WayPlayed p = sb::way_play(search, h.way.level(), h.way.body, h.world, h.move, from,
                                       sb::way_to_spot(to, 12), how);
  CHECK_MSG(p.found, what + ": no way");
  CHECK_MSG(p.reached, what + ": not reached, " + std::to_string(p.asked) + " ways asked for");
}

}  // namespace

TEST(a_ladder_is_played_up_and_down) {
  Hall h(quake2());
  h.room(-256, -128, 0, 256, 128, 512);
  h.solid(64, -128, 0, 256, 128, 300);
  h.ladder(60, -24, 0, 64, 24, 300);
  h.build();
  plays(h, h.memory, {-128, 40, 24}, {160, -60, 324}, "up");
  plays(h, h.memory, {160, -60, 324}, {-128, 40, 24}, "down", 6);
}

TEST(a_beam_and_a_narrow_gap_are_played) {
  Hall h(quake2());
  h.room(-256, -128, 0, 256, 128, 256);
  h.solid(-64, -128, 40, -32, 128, 256);
  h.solid(64, -128, 0, 96, 4, 256);
  h.solid(64, 38, 0, 96, 128, 256);
  h.build();
  plays(h, h.memory, {-160, -64, 24}, {200, -64, 24}, "through");
}

TEST(ledges_narrower_than_a_column_are_climbed) {
  Hall h(quake2());
  h.room(-256, -128, 0, 256, 128, 256);
  h.solid(9, -128, 0, 19, 128, 36);  // two ledges 10 deep, then the top
  h.solid(19, -128, 0, 29, 128, 72);
  h.solid(29, -128, 0, 256, 128, 108);
  h.build();
  plays(h, h.memory, {-160, 0, 24}, {160, 0, 132}, "up the ledges");
}

TEST(a_pool_is_played_under_a_wall_and_out_over_the_bank) {
  Hall h(quake2());
  h.room(-256, -128, 0, 512, 128, 256);
  h.solid(-256, -128, 0, -64, 128, 100);
  h.solid(320, -128, 0, 512, 128, 100);
  h.solid(112, -128, 80, 144, 128, 256);
  h.water(-64, -128, 0, 320, 128, 96);
  h.build();
  plays(h, h.memory, {-160, 0, 124}, {420, 0, 124}, "under");
}

TEST(gaps_of_every_width_he_can_leap_are_played) {
  for (const float wide : {48.f, 96.f, 144.f, 176.f}) {
    Hall h(quake2());
    h.room(-256, -64, -512, 512, 64, 256);
    h.solid(-256, -64, -512, 0, 64, 0);
    h.solid(wide, -64, -512, 512, 64, 0);
    h.build();
    plays(h, h.memory, {-200, 0, 24}, {wide + 120, 0, 24}, "gap " + std::to_string(wide));
  }
}
