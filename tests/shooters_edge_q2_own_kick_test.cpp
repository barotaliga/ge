// Quake II's own hit kick and landing dip are found in the view its server sends
// (games/shooters_edge/games/q2/client/q2_own_kick.hpp), for v_jolt to stand in their place: what
// is left once they are taken off is the view of the same walk with no blow and no fall in it, and
// running, strafing and shooting alone are never taken for either.
//
// ge:summary Tests: Quake II's own hit kick and landing dip found in its view and taken off
// ge:keywords test q2 q2-own-kick damage-kick landing-dip v_jolt view-jolt head-knocks
// ge:skill shooter camera testing
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/view/head_knocks.hpp"
#include "shooters_edge/games/q2/client/q2_own_kick.hpp"
#include "shooters_edge/games/q2/defs/q2_view.hpp"

namespace cl = shooters_edge::client;
namespace sh = ge::shooter;

namespace {

// Quake II's view of three seconds of running at `velocity`, a rules frame at a time; a blow of 40
// from his right at frame 8 and a fall at frame 18 when `struck`.
struct Walk {
  std::vector<ge::classic::Q2View> views;
  std::vector<cl::Q2OwnShare> own;
  cl::HeadKnocks knocks;
};
Walk walk(sh::Vec3f velocity, bool struck) {
  Walk w;
  ge::classic::Q2ViewState st;
  cl::Q2OwnKick k;
  int stock = 100;
  for (int i = 0; i < 30; i++) {
    ge::classic::Q2ViewIn in;
    in.velocity = velocity;
    in.view_angles = {0, 90, 0};  // looking along +y: his right is +x
    const bool blow = struck && i == 8, falling = struck && (i == 16 || i == 17),
               land = struck && i == 18;
    if (blow) ge::classic::q2_view_blow(st, 40, 60, {100, 0, 0}), stock -= 40;
    if (falling) in.on_ground = false, in.velocity.z = -600;
    if (land) ge::classic::q2_view_fall(st, 36);
    in.health = static_cast<float>(stock);
    w.views.push_back(ge::classic::step_q2_view(st, {}, in));
    w.own.push_back(cl::step_q2_own_kick(k,
                                         {.time = 5 + i * 0.1,
                                          .kick = w.views.back().kick,
                                          .view_angles = in.view_angles,
                                          .velocity = in.velocity,
                                          .on_ground = in.on_ground,
                                          .hurt = blow,
                                          .stock = stock},
                                         w.knocks));
  }
  return w;
}

}  // namespace

TEST(a_recording_copied_to_read_ahead_leaves_the_first_its_own_blow) {
  std::shared_ptr<void> slot;
  cl::q2_own_kick_in(slot).pitch = 3;
  std::shared_ptr<void> ahead = slot;
  cl::q2_own_kick_in(ahead).pitch = 7;
  CHECK(cl::q2_own_kick_in(slot).pitch == 3 && cl::q2_own_kick_in(ahead).pitch == 7);
}

TEST(quake_ii_s_own_kick_and_dip_are_found_in_its_view_and_nothing_else_is) {
  for (const sh::Vec3f velocity :
       {sh::Vec3f{0, 0, 0}, sh::Vec3f{0, 300, 0}, sh::Vec3f{300, 0, 0}, sh::Vec3f{-200, 220, 0}}) {
    const Walk calm = walk(velocity, false), hit = walk(velocity, true);
    CHECK(calm.knocks.taken == 0);
    for (const cl::Q2OwnShare& o : calm.own) CHECK(o.kick.x == 0 && o.kick.z == 0 && o.eye == 0);
    if (hit.knocks.taken != 2) {
      CHECK_MSG(false, std::to_string(hit.knocks.taken) + " knocks told");
      continue;
    }
    const cl::HeadKnock &blow = hit.knocks.last[0], &land = hit.knocks.last[1];
    CHECK(blow.kind == cl::HeadKnock::Kind::blow && blow.amount == 40);
    CHECK_MSG(blow.way.x < 0 && std::fabs(blow.way.y) < 0.35f * std::fabs(blow.way.x),
              std::to_string(blow.way.x) + " " + std::to_string(blow.way.y));  // to his left
    CHECK(land.kind == cl::HeadKnock::Kind::landing && land.amount == 600);
    double worst = 0, eye = 0;
    for (size_t i = 0; i < hit.views.size(); i++) {
      const sh::Vec3f left = hit.views[i].kick - hit.own[i].kick - calm.views[i].kick;
      worst = std::max({worst, std::fabs(double(left.x)), std::fabs(double(left.z))});
      eye = std::max(
          eye, std::fabs(double(hit.views[i].offset.z - hit.own[i].eye - calm.views[i].offset.z)));
    }
    // The stride's own step in the frame of the blow or the landing goes with them: a degree.
    CHECK_MSG(worst < 1.5, std::to_string(worst) + " degrees left");
    CHECK_MSG(eye < 1.5, std::to_string(eye) + " units left");
  }
}
