// The cloak's times (viewmodel/cloak.hpp): the sweep on and off, a power taken again on its way
// out, and the falter of the last seconds.
//
// ge:summary Tests: a cloaked held weapon's sweep on and off and its falter as the power runs out
// ge:keywords test viewmodel cloak sweep falter step_cloak
// ge:skill render testing
#include "viewmodel/cloak.hpp"

#include <cmath>

#include "check.hpp"

using namespace ge::viewmodel;

TEST(the_cloak_sweeps_on_and_off_and_never_jumps) {
  const CloakTimes t{.on_s = 0.5, .off_s = 0.25, .warn_s = 2};
  Cloak c;
  step_cloak(c, false, -1, 0.1, t);
  CHECK(c.share == 0);
  step_cloak(c, true, 30, 0.25, t);
  CHECK(std::abs(c.share - 0.5) < 1e-6);
  step_cloak(c, false, 0, 0.0625, t);  // lost half way in: it goes back from there
  CHECK(std::abs(c.share - 0.25) < 1e-6);
  step_cloak(c, true, 30, 10, t);
  CHECK(c.share == 1);
  step_cloak(c, false, 0, 10, t);
  CHECK(c.share == 0);
}

TEST(it_falters_in_the_last_seconds_alone) {
  const CloakTimes t{.on_s = 0.5, .off_s = 0.25, .warn_s = 2};
  Cloak c;
  step_cloak(c, true, 2.5, 1, t);
  CHECK(c.falter == 0);
  step_cloak(c, true, 0.5, 0, t);
  CHECK(std::abs(c.falter - 0.75) < 1e-6);
  step_cloak(c, true, -1, 0, t);  // what is left is not known
  CHECK(c.falter == 0);
  step_cloak(c, false, 0.5, 0, t);
  CHECK(c.falter == 0);
}
