// The game's glows on the engine's (shooters_edge/games/rtcw/client/gpu_rtcw_glows.cpp): places and
// ways turned from the map's axes, the game's sizes and fade, who hides a lamp, how many are lit.
//
// ge:summary Tests: lamps, searchlights and treasures as the engine's glows, in the game's numbers
// ge:keywords rtcw rtcw_glows corona lamp glow fade body-box searchlight dazzle treasure budget
// ge:skill render testing
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_glows.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gr = ge::render;

// Looks along the map's +y from `x`, `y`: a way whose axes the engine's world swaps.
cl::RtcwGlowEye eye_at(float x, float y) {
  cl::RtcwGlowEye eye;
  eye.at[0] = x, eye.at[1] = y;
  eye.axes = {{{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};
  return eye;
}

cl::RtcwSceneGlow lamp_at(int32_t entity, float x, float y, float z) {
  cl::RtcwSceneGlow g{.entity = entity, .colour = {255, 128, 0}};
  g.origin[0] = x, g.origin[1] = y, g.origin[2] = z;
  return g;
}

struct Lit {
  cl::RtcwGlowsDrawn drawn;
  cl::RtcwScene scene;
  cl::RtcwEffects effects;
  cl::RtcwGlowEye eye = eye_at(0, 0);
  bool classic = true;
  bool walled = false;

  Lit() { drawn.reset(); }
  // How many lamps show at `ms`, and in `strength` the first one's.
  size_t at(int32_t ms, float* strength = nullptr) {
    scene.time_ms = ms;
    const cl::RtcwSight sight{.ctx = this,
                              .clear = [](const void* ctx, const float(&)[3], const float(&)[3]) {
                                return !static_cast<const Lit*>(ctx)->walled;
                              }};
    drawn.lamps(scene, eye, effects, classic, sight);
    size_t shown = 0;
    for (const gr::KnownGlow& k : drawn.lamp_set().known) shown += k.share > 0 && k.strength > 0;
    if (strength != nullptr) *strength = drawn.lamp_set().known.at(0).strength;
    return shown;
  }
};

TEST(rtcw_a_lamp_glows_ahead_and_near_enough) {
  struct Case {
    float x, y;
    size_t shown;
  };
  for (const Case& c :
       std::array<Case, 4>{{{100, 500, 1}, {0, -500, 0}, {500, 100, 0}, {0, 2000, 0}}}) {
    Lit lit;
    lit.scene.glows.push_back(lamp_at(5, c.x, c.y, 0));
    CHECK_MSG(lit.at(1000) == c.shown, "a lamp at " + std::to_string(c.x));
  }
  Lit far;
  far.scene.glows.push_back(lamp_at(5, 0, 2000, 0));
  far.effects.glows = 2;
  CHECK(far.at(1000) == 1);
  far.effects.glows = 0;
  CHECK(far.at(1050) == 0);
}

TEST(rtcw_a_glow_is_an_eighth_of_the_picture_and_sixteen_units_more) {
  Lit lit;
  lit.scene.glows.push_back(lamp_at(5, 0, 64, 0));
  lit.at(1000);
  CHECK(std::fabs(lit.drawn.lamp_set().known.at(0).share - (0.125f + 16.0f / 64)) < 1e-5f);
}

TEST(rtcw_a_lamp_fades_over_a_fifth_of_a_second_behind_a_wall) {
  Lit lit;
  lit.scene.glows.push_back(lamp_at(5, 0, 500, 0));
  float strength = 0;
  lit.at(1000, &strength);
  CHECK(strength == 1);  // there when first looked for
  lit.walled = true;
  lit.at(1050, &strength);
  CHECK(strength == 1);
  lit.at(1150, &strength);
  CHECK(std::fabs(strength - 0.5f) < 1e-5f);
  CHECK(lit.at(1300) == 0);
  lit.walled = false;
  lit.at(1400);
  lit.at(1500, &strength);
  CHECK(std::fabs(strength - 0.5f) < 1e-5f);
}

TEST(rtcw_a_body_on_the_way_hides_the_lamp_behind_it) {
  const cl::RtcwSceneBox body{.least = {-18, 100, -24}, .most = {18, 136, 48}};
  struct Case {
    float y, z;
    size_t shown;
  };
  for (const Case& c : std::array<Case, 3>{{{500, 0, 0}, {500, 300, 1}, {90, 0, 1}}}) {
    Lit lit;
    lit.scene.bodies.push_back(body);
    lit.scene.glows.push_back(lamp_at(5, 0, c.y, c.z));
    CHECK_MSG(lit.at(1000) == c.shown, "a lamp " + std::to_string(c.y) + " ahead");
  }
}

TEST(rtcw_the_classic_picture_lights_the_first_lamps_told_and_the_modern_all) {
  for (const bool classic : {true, false}) {
    Lit lit;
    lit.classic = classic;
    lit.scene.glows.push_back(lamp_at(1, 0, -100, 0));  // behind the eye: it takes no place
    for (int32_t n = 0; n < 40; ++n)
      lit.scene.glows.push_back(lamp_at(2 + n, 0, 900.0f - static_cast<float>(n), 0));
    lit.at(1000);
    CHECK(lit.at(1050) == (classic ? cl::kRtcwGlowsTold : 40));
  }
}

TEST(rtcw_only_one_who_looks_into_the_searchlight_is_dazzled) {
  // It shines down the map's -y, at an eye that looks along +y.
  const cl::RtcwBeam beam{.from = {0, 1000, 0}, .way = {0, -1, 0}};
  const auto share = [&](const cl::RtcwGlowEye& eye) {
    gr::Glows set;
    gr::reset_glows(set);
    gr::FrameView view;
    for (size_t i = 0; i < 2; ++i) view.eye[2 * i] = static_cast<double>(eye.at[i]) * 0.025;
    const std::array<gr::Glow, 1> glare{cl::rtcw_glare_glow(7, beam, eye)};
    gr::update_glows(set, {.view = view, .time_s = 1}, cl::rtcw_glow_law(cl::kRtcwGlowReach), {},
                     glare);
    return set.known.at(0).seen ? set.known.at(0).share : 0.0f;
  };
  const float straight = share(eye_at(0, 0));
  CHECK(std::fabs(straight - (0.125f + 16.0f / 1000)) < 1e-4f);
  CHECK(share(eye_at(300, 0)) < straight);
  CHECK(share(eye_at(300, 0)) > 0);
  CHECK(share(eye_at(0, 700)) > straight);
  CHECK(share(eye_at(900, 0)) == 0);
}

}  // namespace
