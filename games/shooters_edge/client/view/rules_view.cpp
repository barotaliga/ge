// The rules' own view as the player turns it: rules_view.hpp.
//
// ge:summary The rules' own view as the player turns it: the field of view's screen and the kick
// ge:keywords rules-view field-of-view fov-y rules_fov_y
// ge:skill shooter camera
// ge:test tests/shooters_edge_q2_view_test.cpp
#include "shooters_edge/client/view/rules_view.hpp"

#include "camera/pose.hpp"

namespace shooters_edge::client {

namespace {

constexpr double kDeg = 3.14159265358979323846 / 180;
constexpr double kClassicAspect = 4.0 / 3.0;

}  // namespace

double rules_fov_y(double fov_deg, bool adjust, double aspect) {
  return ge::camera::fov_y_of(fov_deg * kDeg, adjust || !(aspect > 0) ? kClassicAspect : aspect);
}

}  // namespace shooters_edge::client
