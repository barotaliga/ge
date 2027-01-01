// engine/ragdoll's posture: a frame with nothing bent is the frame; an elbow bent turns the forearm
// by that much about the elbow and nothing above it, takes what the hand holds with it and stops
// where an elbow stops; the skin does not tear; a head grown keeps its shape and its neck.
//
// ge:summary Test: joints bent over a frame, their range, the skin at the joint, a big head
// ge:keywords test ragdoll posture bend_body elbow range head size stretch gear
// ge:skill assets testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "ragdoll/posture.hpp"
#include "ragdoll_support.hpp"

namespace {

namespace gr = ge::ragdoll;
namespace gd = ge::detail;
using ge::test::dummy;
using gr::PartKind;
using gr::Vec3;

constexpr double kDegree = 3.14159265358979323846 / 180;
double apart(const Vec3& a, const Vec3& b) { return gd::length(gd::sub(a, b)); }

std::vector<Vec3> bent(const std::vector<gr::Bent>& how, int frame = 5) {
  const auto at = dummy().pose(frame);
  std::vector<Vec3> out(at.size());
  gr::bend_body(dummy().hide, how, at, out);
  return out;
}

// The bone of a part as its own skin lies: from its nearest to its farthest end.
Vec3 middle(const std::vector<Vec3>& at, int part) {
  Vec3 sum{0, 0, 0};
  double n = 0;
  for (size_t v = 0; v < at.size(); v++)
    if (dummy().hide.owner[v] == part) sum = gd::add(sum, at[v]), n++;
  return gd::mul(sum, 1 / n);
}

// The longest any edge of the mesh grew, times what it was; edges of a few units only.
double stretch(const std::vector<Vec3>& a, const std::vector<Vec3>& b) {
  double most = 0;
  const auto& tris = dummy().man.tris;
  for (size_t t = 0; t < tris.size(); t += 3)
    for (size_t k = 0; k < 3; k++) {
      const size_t i = tris[t + k], j = tris[t + (k + 1) % 3];
      const double was = apart(a[i], a[j]);
      if (was > 0.4) most = std::max(most, apart(b[i], b[j]) / was);
    }
  return most;
}

}  // namespace

TEST(nothing_bent_is_the_frame_itself) {
  const auto at = dummy().pose(7);
  std::vector<Vec3> out(at.size());
  const gr::Bent none{PartKind::forearm, 1};
  CHECK(!gr::bend_body(dummy().hide, std::vector{none}, at, out));
  for (size_t v = 0; v < at.size(); v++)
    CHECK(out[v].x == at[v].x && out[v].y == at[v].y && out[v].z == at[v].z);
}

TEST(an_elbow_bends_as_far_as_it_is_told_and_no_further_than_it_goes) {
  const auto frame = dummy().pose(5);
  const std::vector<Vec3> at(frame.begin(), frame.end());
  const int fore = dummy().part("fore.l"), other = dummy().part("fore.r");
  const auto angle = [&](double degrees) {
    const auto out = bent({{PartKind::forearm, 1, degrees * kDegree}});
    for (size_t v = 0; v < at.size(); v++)
      if (dummy().hide.owner[v] == other) CHECK(apart(out[v], at[v]) == 0);
    std::vector<gr::Placed> was(gr::kMostParts), is(gr::kMostParts);
    gr::place_parts(dummy().hide, at, was);
    gr::place_parts(dummy().hide, out, is);
    const auto& a = was[size_t(fore)].q;
    const auto& b = is[size_t(fore)].q;
    const double d = std::fabs(a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w);
    return 2 * std::acos(std::min(1.0, d)) / kDegree;
  };
  CHECK_MSG(std::fabs(angle(50) - 50) < 4, std::to_string(angle(50)) + " degrees for 50");
  const double most = angle(400);
  CHECK_MSG(most > 90 && most < 150, std::to_string(most) + " degrees at most");
}

TEST(the_skin_holds_and_the_rifle_goes_with_the_hand) {
  const auto frame = dummy().pose(5);
  const std::vector<Vec3> at(frame.begin(), frame.end());
  const auto out = bent({{PartKind::forearm, -1, 60 * kDegree},
                         {PartKind::upper_arm, 1, 0, 70 * kDegree},
                         {PartKind::shin, 1, 50 * kDegree}});
  const double most = stretch(at, out);
  // The widest is the armpit's, as on a corpse with its arm up.
  CHECK_MSG(most < 3.5, "an edge grew to " + std::to_string(most) + " times its length");
  const int gun = dummy().part("rifle"), hand = dummy().part("hand.r"), arm = dummy().part("arm.l");
  CHECK(std::fabs(apart(middle(at, gun), middle(at, hand)) -
                  apart(middle(out, gun), middle(out, hand))) < 0.5);
  // An arm that hung goes up and out to his left, which is -z.
  const Vec3 was = middle(at, arm), is = middle(out, arm);
  CHECK_MSG(is.y > was.y + 3 && is.z < was.z - 1, "the arm did not go out to its side");
}

TEST(a_head_twice_the_size_keeps_its_shape) {
  const auto frame = dummy().pose(5);
  const std::vector<Vec3> at(frame.begin(), frame.end());
  const auto out = bent({{PartKind::head, 0, 0, 0, 0, 2}});
  const int head = dummy().part("head"), chest = dummy().part("chest");
  const auto tall = [&](const std::vector<Vec3>& p) {
    double lo = 1e9, hi = -1e9;
    for (size_t v = 0; v < p.size(); v++)
      if (dummy().hide.owner[v] == head) lo = std::min(lo, p[v].y), hi = std::max(hi, p[v].y);
    return hi - lo;
  };
  CHECK_MSG(tall(out) > 1.7 * tall(at) && tall(out) < 2.1 * tall(at), std::to_string(tall(out)));
  CHECK(apart(middle(at, chest), middle(out, chest)) < 0.2);
  CHECK(gr::bends(dummy().hide.skeleton, {PartKind::head}));
  CHECK(!gr::bends(dummy().hide.skeleton, {PartKind::wing}));
}
