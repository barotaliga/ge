// The arm's arc on a bot's view at ease: what it carries the pitch stays within the hand's reach.
//
// ge:summary The arm's arc on a bot's view: a match of sweeps never carries the pitch out of reach
// ge:keywords shooterbots bot view arc handarc pitch look-down
// ge:skill shooterbots
#include <cmath>

#include "bot/brain/bot.hpp"
#include "check.hpp"

using namespace ge;
namespace sb = ge::shooterbots;

// hangar2: forty-five degrees of arcs summed left the hand short of his feet, and a rocket jump
// straight up waited eight minutes for its view.
TEST(a_match_of_sweeps_leaves_his_feet_within_reach_of_the_hand) {
  sb::Bot b;
  b.handarc = true;
  double most = 0;
  int carried = 0;
  for (int sweep = 0; sweep < 4000; sweep++) {
    // The hand keeps the view a little below level, so the arcs lean one way (as on a run).
    b.pitch = 3;
    const float way = sweep % 2 == 0 ? 4.f : -4.f;
    for (int k = 0; k < 40; k++) {
      const float arc = sb::hand_arc(b, way, 0.013);
      b.arc_pitch += arc;
      if (arc != 0) carried++;
      most = std::fmax(most, std::fabs(static_cast<double>(b.arc_pitch)));
    }
  }
  CHECK(carried > 1000);  // the arcs go on
  CHECK(most <= 8.01);
}
