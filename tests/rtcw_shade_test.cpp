// Shades under bodies (shooters_edge/rtcw/client/rtcw_shade.hpp).
//
// ge:summary A body's shades near and far, high and sunk, in both games; a wader's ripple
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_shade shadow foot-shadow ripple test
// ge:skill testing render
#include "shooters_edge/rtcw/client/rtcw_shade.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/rtcw/client/gpu_rtcw_hits.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

namespace {

constexpr ge::gen3::FigureAxes kAhead{{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};

// One who stands on a floor at height 0, one foot on it and one lifted out of its own shade.
cl::RtcwShadeBody someone(gc::RtcwRelease release) {
  cl::RtcwShadeBody b{.release = release, .at = {0, 0, 24}};
  b.feet[0] = cl::RtcwShadeJoint{.at = {4, 0, 5}, .axes = kAhead};
  b.feet[1] = cl::RtcwShadeJoint{.at = {-4, 0, 14}, .axes = kAhead};
  b.middle = cl::RtcwShadeJoint{.at = {0, 0, 40}, .axes = kAhead};
  return b;
}

std::vector<cl::RtcwShade> shades(const cl::RtcwShadeBody& body, float away, bool looking = false) {
  std::vector<cl::RtcwShade> out;
  const cl::RtcwShadeGround floor{.share = 0.375f};
  cl::shade_rtcw_body(body, floor, {.at = {-away, 0, 24}, .looking = looking}, &out);
  return out;
}

bool near(float a, float b) { return std::abs(a - b) < 0.001f; }

}  // namespace

TEST(a_near_body_has_a_shade_for_the_foot_on_the_floor_and_one_for_itself) {
  const std::vector<cl::RtcwShade> s = shades(someone(gc::RtcwRelease::kSingle), 100);
  CHECK(s.size() == 2);
  if (s.size() != 2) return;
  CHECK(s[0].kind == cl::RtcwShadeKind::kFoot && s[1].kind == cl::RtcwShadeKind::kBody);
  CHECK(near(s[0].at[0], 4) && near(s[0].at[1], 4) && near(s[0].at[2], 1));
  CHECK(near(s[0].turn, 90) && near(s[0].half, 10) && near(s[0].dark, 0.5f));
  CHECK(near(s[1].half, 18) && near(s[1].dark, 0.4f));
  const std::vector<cl::RtcwShade> match = shades(someone(gc::RtcwRelease::kMulti), 100);
  CHECK(match.size() == 2 && near(match[0].dark, 1) && near(match[0].at[1], 0));
}

TEST(far_off_the_shades_give_way_to_one_that_fades) {
  const cl::RtcwShadeBody body = someone(gc::RtcwRelease::kSingle);
  CHECK(shades(body, 381).size() == 3);  // half way: both
  const std::vector<cl::RtcwShade> far = shades(body, 768);
  CHECK(far.size() == 1 && near(far[0].dark, 0.3125f));
  CHECK(shades(body, 1100).empty());
}

TEST(who_has_no_shade) {
  cl::RtcwShadeBody dead = someone(gc::RtcwRelease::kSingle);
  dead.dead = true;
  CHECK(shades(dead, 100).empty());
  cl::RtcwShadeBody passed = someone(gc::RtcwRelease::kSingle);
  passed.girth = 0;
  CHECK(shades(passed, 100).empty());
  passed.own = true;
  CHECK(shades(passed, 100).size() == 2);
  cl::RtcwShadeBody sunk = someone(gc::RtcwRelease::kSingle);
  if (sunk.middle.has_value()) sunk.middle->at[2] = -10;
  CHECK(shades(sunk, 100).empty());
  std::vector<cl::RtcwShade> out;
  cl::shade_rtcw_body(someone(gc::RtcwRelease::kSingle), {}, {}, &out);  // no floor near
  CHECK(out.empty());
}

TEST(through_a_glass_only_what_is_ahead_has_a_shade) {
  cl::RtcwShadeBody aside = someone(gc::RtcwRelease::kSingle);
  CHECK(shades(aside, 100, true).size() == 2);
  aside.at[1] = 80;
  CHECK(shades(aside, 100, true).empty());
  CHECK(shades(aside, 100).size() == 2);
}

TEST(a_wader_has_a_ripple_where_the_water_ends) {
  float surface = 10;
  cl::RtcwHitWorld pool;
  pool.wet = [&](const float(&at)[3]) { return at[2] < surface; };
  pool.trace = [&](const float(&from)[3], const float(&to)[3], bool) {
    cl::RtcwHitTrace t{.fraction = (from[2] - surface) / (from[2] - to[2])};
    std::copy_n(from, 3, t.end);
    t.end[2] = surface;
    return t;
  };
  const auto at = cl::ripple_rtcw_body({1, 2, 24}, pool);
  CHECK(at && near((*at)[0], 1) && near((*at)[2], 10));
  surface = 100;
  CHECK(!cl::ripple_rtcw_body({1, 2, 24}, pool));
  surface = -5;
  CHECK(!cl::ripple_rtcw_body({1, 2, 24}, pool));
}

// The water's materials take their colour and how much they cover from the corners.
TEST(what_lies_on_the_water_is_white_and_opaque_and_seen_from_above) {
  ge::gen3::MeshList list;
  const ge::gen3::MeshList::Open open = list.add({}, 4, 6);
  cl::put_rtcw_flat(open, {1, 2, 10}, cl::kRtcwRippleHalf);
  for (const auto& v : open.vertices) {
    CHECK(near(std::abs(v.pos[0] - 1), 32) && near(std::abs(v.pos[1] - 2), 32));
    CHECK(near(v.pos[2], 10));
    for (const uint8_t channel : v.rgba) CHECK(channel == 255);
  }
  for (size_t n = 0; n < open.indices.size(); n += 3) {
    const auto& a = open.vertices[open.indices[n]].pos;
    const auto& b = open.vertices[open.indices[n + 1]].pos;
    const auto& c = open.vertices[open.indices[n + 2]].pos;
    CHECK((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) > 0);
  }
}
