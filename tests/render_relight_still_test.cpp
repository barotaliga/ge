// engine/render/relight's still view: a floor with a guest over it is brighter by `group` than by
// `still_group`, by which it is just as it is with no guest and none of the guest's bounce; and
// nothing is written for it unless it is asked for.
//
// ge:summary Tests the living light's still view: a guest's light is in the one group alone
// ge:keywords test render relight still_view still_group guest-lamp world-only mirror
// ge:skill render testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "relight_two_rooms.hpp"
#include "relight_wall.hpp"

TEST(the_still_view_has_none_of_a_guests_light) {
  auto d = ge::test::test_device();
  if (!d) return;
  ge::test::WallRoom w;
  CHECK(ge::test::make_wall_room(*d, w, ge::test::two_rooms(false)));
  // On the lit room's floor, the scene's first face.
  const wgpu::RenderPipeline floor = ge::test::wall_at(*d, w, 0, {-2.6f, 0, -0.4f});
  const double bare = ge::test::wall_light(*d, w, floor, {}, false, 1);
  ge::bake::Light rocket;
  rocket.pos[0] = -2.4, rocket.pos[1] = 0.7, rocket.pos[2] = -0.4;
  for (double& c : rocket.colour) c = 5;
  rocket.radius = 0.05;
  rocket.core = 0.3;
  rocket.reach = 6;

  // Not asked for, nothing is kept up for it.
  ge::test::wall_light(*d, w, floor, {rocket}, false, 1);
  CHECK(w.relight.staged_still.empty());

  w.relight.settings.still_view = true;
  const double live = ge::test::wall_light(*d, w, floor, {rocket}, false, 8),
               still = ge::test::wall_light(*d, w, floor, {rocket}, true, 1);
  CHECK_MSG(bare > 0.01, "with no guest the floor holds " + std::to_string(bare));
  CHECK_MSG(live > bare * 1.5, "with one it holds " + std::to_string(live));
  CHECK_MSG(
      std::fabs(still - bare) <= bare * 1e-5,
      "by the still group it holds " + std::to_string(still) + " for " + std::to_string(bare));
  // Its bounce, which runs on a while after it has gone, is not there either.
  const double after = ge::test::wall_light(*d, w, floor, {}, true, 1);
  CHECK_MSG(std::fabs(after - bare) <= bare * 1e-5, "after it " + std::to_string(after));
  CHECK(d->errors.load() == 0u);
}
