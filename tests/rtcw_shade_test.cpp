// Shades under bodies (shooters_edge/games/rtcw/client/rtcw_shade.hpp).
//
// ge:summary A body's shades near and far, high and sunk, in both games; a wader's ripple
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_shade shadow foot-shadow ripple test
// ge:skill testing render
#include "shooters_edge/games/rtcw/client/rtcw_shade.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

#include "check.hpp"
#include "detail/shades.hpp"
#include "detail/wading.hpp"
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_hits.hpp"

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace gd = ge::detail;

namespace {

constexpr float kRippleHalf = 32;
constexpr ge::gen3::FigureAxes kAhead{{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};

// One who stands on a floor at height 0, one foot on it and one lifted out of its own shade.
cl::RtcwShadeBody someone(gc::RtcwRelease release) {
  cl::RtcwShadeBody b{.release = release, .at = {0, 0, 24}};
  b.feet[0] = cl::RtcwShadeJoint{.at = {4, 0, 5}, .axes = kAhead};
  b.feet[1] = cl::RtcwShadeJoint{.at = {-4, 0, 14}, .axes = kAhead};
  b.middle = cl::RtcwShadeJoint{.at = {0, 0, 40}, .axes = kAhead};
  return b;
}

struct Pressed {
  uint8_t kind = 0;
  std::array<float, 3> at{};
  float turn = 0, half = 0, dark = 0;  // degrees
};

// The shades of `body` on a level floor at `floor`, seen from `away` behind it.
std::vector<Pressed> shades(const cl::RtcwShadeBody& body, float away, bool looking = false,
                            double floor = 0) {
  struct Ground {
    double height = 0;
    std::vector<Pressed> out;
  } ground{floor, {}};
  gd::ShadeWorld world{.ctx = &ground};
  world.ground = [](void* ctx, const gd::Vec3& from, double reach, gd::Vec3* at, gd::Vec3* normal) {
    const double height = static_cast<Ground*>(ctx)->height;
    *at = {from.x, height, from.z}, *normal = {0, 1, 0};
    return from.y - height < reach;
  };
  world.lay = [](void* ctx, const gd::ShadeLaw&, const gd::ShadeSpot& spot,
                 std::vector<gd::ShadeVertex>&) {
    constexpr double kDegrees = 57.29577951308232;
    static_cast<Ground*>(ctx)->out.push_back(
        {spot.kind->foot
             ? uint8_t{cl::kRtcwFootShade}
             : uint8_t{spot.kind->seen.come > 0 ? cl::kRtcwRoundShade : cl::kRtcwMiddleShade},
         cl::rtcw_of_engine(spot.ground), float(spot.turn_rad * kDegrees), float(spot.half_m),
         float(spot.strength)});
  };
  const cl::RtcwShadeEye eye{.at = {-away, 0, 24}, .looking = looking};
  std::array<gd::ShadePart, cl::kRtcwShadeParts> parts;
  const size_t count = cl::shade_rtcw_body(body, eye, &parts);
  const gd::ShadeBody casts{cl::rtcw_to_engine(body.at), std::span(parts).first(count), true};
  gd::Shades laid;
  gd::lay_shades(laid, cl::rtcw_shade_law(body.release), world, cl::rtcw_to_engine(eye.at),
                 {&casts, 1});
  return ground.out;
}

bool near(float a, float b) { return std::abs(a - b) < 0.001f; }

}  // namespace

TEST(a_near_body_has_a_shade_for_the_foot_on_the_floor_and_one_for_itself) {
  const std::vector<Pressed> s = shades(someone(gc::RtcwRelease::kSingle), 100);
  CHECK(s.size() == 2);
  if (s.size() != 2) return;
  CHECK(s[0].kind == cl::kRtcwFootShade && s[1].kind == cl::kRtcwMiddleShade);
  CHECK(near(s[0].at[0], 4) && near(s[0].at[1], 4) && near(s[0].at[2], 1));
  CHECK(near(s[0].turn, 90) && near(s[0].half, 10) && near(s[0].dark, 0.5f));
  CHECK(near(s[1].half, 18) && near(s[1].dark, 0.4f));
  const std::vector<Pressed> match = shades(someone(gc::RtcwRelease::kMulti), 100);
  CHECK(match.size() == 2 && near(match[0].dark, 1) && near(match[0].at[1], 0));
}

// The heights each part pales over, in both games.
TEST(a_shade_pales_as_its_part_leaves_the_floor) {
  struct Row {
    float height, foot, foot_match, middle, middle_match;
  };
  constexpr Row kRows[] = {{0, 0.5f, 1, 0.4f, 0.8f},
                           {8, 0.5f, 0.75f, 0.4f, 0.8f},
                           {32, 0, 0, 0.4f, 0.7396f},
                           {64, 0, 0, 0.4f, 0.4063f},
                           {96, 0, 0, 0.0729f, 0.0729f}};
  for (const Row& row : kRows)
    for (const bool single : {true, false}) {
      cl::RtcwShadeBody b = someone(single ? gc::RtcwRelease::kSingle : gc::RtcwRelease::kMulti);
      b.feet[1].reset();
      b.feet[0] = b.middle = cl::RtcwShadeJoint{.at = {0, 0, row.height}, .axes = kAhead};
      float foot = 0, middle = 0;
      for (const Pressed& p : shades(b, 100))
        (p.kind == cl::kRtcwFootShade ? foot : middle) = p.dark;
      CHECK(near(foot, single ? row.foot : row.foot_match));
      CHECK(near(middle, single ? row.middle : row.middle_match));
    }
}

TEST(far_off_the_shades_give_way_to_one_that_fades) {
  const cl::RtcwShadeBody body = someone(gc::RtcwRelease::kSingle);
  CHECK(shades(body, 381).size() == 3);  // half way: both
  const std::vector<Pressed> far = shades(body, 768);
  CHECK(far.size() == 1 && far[0].kind == cl::kRtcwRoundShade && near(far[0].dark, 0.3125f));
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
  CHECK(shades(someone(gc::RtcwRelease::kSingle), 100, false, -50).empty());  // no floor near
}

TEST(through_a_glass_only_what_is_ahead_has_a_shade) {
  cl::RtcwShadeBody aside = someone(gc::RtcwRelease::kSingle);
  CHECK(shades(aside, 100, true).size() == 2);
  aside.at[1] = 80;
  CHECK(shades(aside, 100, true).empty());
  CHECK(shades(aside, 100).size() == 2);
}

TEST(a_wader_has_one_ripple_where_the_water_ends) {
  float surface = 10;
  cl::RtcwHitWorld pool;
  pool.wet = [&](const float(&at)[3]) { return at[2] < surface; };
  pool.trace = [&](const float(&from)[3], const float(&to)[3], bool) {
    cl::RtcwHitTrace t{.fraction = (from[2] - surface) / (from[2] - to[2])};
    std::copy_n(from, 3, t.end);
    t.end[2] = surface;
    return t;
  };
  const gd::WadeLaw law = cl::rtcw_wade_law();
  gd::WadeRings rings;
  const auto ripples = [&](double now_s) {
    const gd::Wader wader = cl::rtcw_wader(3, {1, 2, 24});
    gd::step_wading(rings, law, cl::rtcw_wade_water(pool), {&wader, 1}, now_s);
    std::vector<gd::WadeQuad> out;
    gd::wade_quads(rings, law, out);
    return out;
  };
  for (const double now_s : {1.0, 2.0, 9.0}) {  // and none left behind
    const std::vector<gd::WadeQuad> one = ripples(now_s);
    CHECK(one.size() == 1 && one[0].stays && near(float(one[0].half_m), kRippleHalf));
    if (one.size() != 1) return;
    const std::array<float, 3> at = cl::rtcw_of_engine(one[0].at);
    CHECK(near(at[0], 1) && near(at[1], 2) && near(at[2], 10));
  }
  surface = 100;
  CHECK(ripples(10).empty());
  surface = -5;
  CHECK(ripples(11).empty());
}

// The water's materials take their colour and how much they cover from the corners.
TEST(what_lies_on_the_water_is_white_and_opaque_and_seen_from_above) {
  ge::gen3::MeshList list;
  const ge::gen3::MeshList::Open open = list.add({}, 4, 6);
  cl::put_rtcw_flat(open, {1, 2, 10}, kRippleHalf);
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
