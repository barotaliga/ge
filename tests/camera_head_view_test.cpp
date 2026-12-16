// The head's view (engine/camera/head_view.hpp): the eye eases from the death eye onto the head
// and then rides it; the upright look stays level and turns toward what it looks at; the turning
// look turns the death view by the head's turn.
//
// ge:summary Tests: the death camera's ease onto the head, its upright and its turning looks
// ge:keywords test camera head-view deathcam ease upright tumble turn_between
// ge:skill camera testing
#include <cmath>

#include "camera/head_view.hpp"
#include "check.hpp"
#include "core/math.hpp"

namespace cam = ge::camera;
using cam::Vec3;

namespace {

double dist(const Vec3& a, const Vec3& b) {
  return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) +
                   (a.z - b.z) * (a.z - b.z));
}

const Vec3 kUp{0, 1, 0};

}  // namespace

TEST(the_eye_starts_at_the_death_eye_and_lands_on_the_head) {
  cam::HeadView v = cam::start_head_view({0, 46, 0}, {0, 0, 1}, kUp);
  const Vec3 head{10, 8, 20};
  const cam::HeadAxes first =
      cam::step_head_view(v, 0, cam::kHeadUpright, head, ge::core::identity(), {0, 0, 100}, kUp);
  CHECK(dist(first.eye, {0, 46, 0}) < 1e-9);
  cam::HeadAxes a{};
  for (int i = 0; i < 30; ++i)
    a = cam::step_head_view(v, 1.0 / 60, cam::kHeadUpright, head, ge::core::identity(), {0, 0, 100},
                            kUp);
  CHECK_MSG(dist(a.eye, head) < 1e-9, "after the ease the eye is on the head");
}

TEST(the_upright_look_stays_level_and_turns_toward_its_target) {
  cam::HeadView v = cam::start_head_view({0, 10, 0}, {0, 0, 1}, kUp);
  // The head tumbles a half turn; the upright look ignores it.
  const ge::core::Quat flip = ge::core::from_axis_angle(0, 0, 1, 3.0);
  cam::HeadAxes a{};
  for (int i = 0; i < 240; ++i)
    a = cam::step_head_view(v, 1.0 / 60, cam::kHeadUpright, {0, 10, 0}, flip, {100, 10, 0}, kUp);
  CHECK_MSG(std::fabs(a.forward.x - 1) < 1e-3, "it turned to look at its target");
  CHECK_MSG(std::fabs(a.up.y - 1) < 1e-3, "no roll");
  // A target straight below is looked at no steeper than pitch_max.
  for (int i = 0; i < 240; ++i)
    a = cam::step_head_view(v, 1.0 / 60, cam::kHeadUpright, {0, 10, 0}, flip, {0, -1000, 1}, kUp);
  CHECK(a.forward.y >= -std::sin(1.2) - 1e-9);
}

TEST(the_turning_look_turns_the_death_view_with_the_head) {
  cam::HeadView v = cam::start_head_view({0, 10, 0}, {0, 0, 1}, kUp);
  // A quarter roll about the view's own axis: the view's up goes to the side.
  const ge::core::Quat roll = ge::core::from_axis_angle(0, 0, 1, ge::core::kPi / 2);
  cam::HeadAxes a{};
  for (int i = 0; i < 60; ++i)
    a = cam::step_head_view(v, 1.0 / 60, cam::kHeadTurns, {0, 5, 0}, roll, {}, kUp);
  CHECK(std::fabs(a.forward.z - 1) < 1e-9);
  CHECK_MSG(std::fabs(std::fabs(a.up.x) - 1) < 1e-9, "the view rolled with the head");
  // turn_between of a gib's angles at birth and now is the turn since.
  const ge::core::Quat born = ge::core::from_axis_angle(0, 1, 0, 0.7);
  const ge::core::Quat now = ge::core::multiply(roll, born);
  const ge::core::Quat t = cam::turn_between(born, now);
  CHECK(std::fabs(std::fabs(t.w) - std::fabs(roll.w)) < 1e-9 &&
        std::fabs(std::fabs(t.z) - std::fabs(roll.z)) < 1e-9);
}
