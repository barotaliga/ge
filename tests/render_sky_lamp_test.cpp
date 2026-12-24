// engine/render/sky_lamp.hpp: the drawn sky's light goes by what is drawn. Noon outshines a sunset
// and a sunset the moon; the side the sun stands on is the bright one; a cloud before the sun
// takes its straight light and hands a part of it on round it; a painted sky lights in its
// colours; and the frame's call, asked frame by frame, comes to what the call at once says.
//
// ge:summary Tests for the sky's lamp: noon, dusk, moon, clouds before the sun, painted skies
// ge:keywords test render sky-lamp skylight sun moon clouds aureole overcast painted-sky dome
// ge:skill render testing
#include "render/sky_lamp.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "check.hpp"
#include "render/night.hpp"
#include "render/sky_style.hpp"

namespace b = ge::bake;
namespace r = ge::render;

namespace {

bool near(double got, double want, double off) { return std::fabs(got - want) <= off; }

constexpr double kDeg = 3.14159265358979323846 / 180;

r::FrameView under_sun(double elevation, double azimuth = 90) {
  r::FrameView v;
  v.sun_elevation = elevation * kDeg;
  v.sun_azimuth = azimuth * kDeg;
  v.toe = false;
  return v;
}

r::FrameView at_night(double moon_elevation) {
  r::FrameView v = under_sun(-40);
  const r::Moon moon{moon_elevation * kDeg, 90 * kDeg, moon_elevation > 0 ? 1.0 : 0.0, 384400};
  r::set_night(v, moon, 46, 120);
  return v;
}

r::FrameView painted(const char* name) {
  r::FrameView v = under_sun(40);
  CHECK_MSG(r::sky_style_named(name, v.style), std::string(name));
  return v;
}

// A sheet over all of the sky, `depth` deep before what is over it.
r::FrameView under_sheet(double depth) {
  r::FrameView v = under_sun(50);
  v.clouds.count = 1;
  r::CloudLayer& l = v.clouds.layers[0];
  l.base_m = 1500;
  l.top_m = 1900;
  l.cover = 1;
  l.dome = 0;
  l.shadow_tau = depth;
  return v;
}

double lum(const std::array<float, 3>& c) {
  return 0.2126 * double{c[0]} + 0.7152 * double{c[1]} + 0.0722 * double{c[2]};
}
double beam(const r::SkyLight& s) {
  return 0.2126 * s.beam[0] + 0.7152 * s.beam[1] + 0.0722 * s.beam[2];
}
// The piece toward (heading, elevation), degrees; heading 0 = +z, 90 = +x.
const std::array<float, 3>& toward(const r::SkyLight& s, double heading, double elevation) {
  const double flat = std::cos(elevation * kDeg);
  const double d[3] = {flat * std::sin(heading * kDeg), std::sin(elevation * kDeg),
                       flat * std::cos(heading * kDeg)};
  return s.dome.light[static_cast<size_t>(b::dome_piece(d))];
}

}  // namespace

TEST(a_brighter_sky_is_a_brighter_lamp) {
  const double noon = r::sky_light(under_sun(55)).level, low = r::sky_light(under_sun(3)).level,
               moon = r::sky_light(at_night(50)).level, dark = r::sky_light(at_night(-40)).level;
  CHECK_MSG(noon > low * 1.3, std::to_string(noon) + " by noon, " + std::to_string(low) + " late");
  CHECK_MSG(low > moon * 1.2, std::to_string(low) + " late, " + std::to_string(moon) + " by moon");
  CHECK_MSG(moon > dark * 1.5,
            std::to_string(moon) + " by moon, " + std::to_string(dark) + " none");
  CHECK(dark >= 0);
  // In proportion to what shows (curve 1), and twice as strong.
  const double shown = r::sky_light(under_sun(55), {.strength = 1, .curve = 1, .most = 1e6}).level;
  CHECK(near(r::sky_light(under_sun(55), {.strength = 2, .curve = 1, .most = 1e6}).level, shown * 2,
             1e-5));
  // However strong, it burns nothing white.
  CHECK(r::sky_light(under_sun(55), {.strength = 100, .most = 3}).level <= 3);
}

TEST(it_says_how_bright_the_eye_leaves_white) {
  CHECK(near(r::sky_light(under_sun(55)).white, 1, 1e-6));
  CHECK(near(r::sky_light(painted("lavender")).white, 1, 1e-6));
  const double moon = r::sky_light(at_night(50)).white, dark = r::sky_light(at_night(-40)).white;
  CHECK_MSG(dark < moon && moon < 1 && dark > 0,
            std::to_string(moon) + " by moon, " + std::to_string(dark) + " none");
}

TEST(the_suns_side_is_the_bright_one) {
  const r::SkyLight late = r::sky_light(under_sun(5, 90));
  CHECK(lum(toward(late, 90, 5)) > 2 * lum(toward(late, 270, 5)));
  // Red from the sun's side, blue from the other half overhead.
  const auto& low = toward(late, 90, 5);
  const auto& high = toward(late, 270, 45);
  CHECK(low[0] / low[2] > 1.5f * high[0] / high[2]);
  // Turned with it.
  const r::SkyLight west = r::sky_light(under_sun(5, 270));
  CHECK(lum(toward(west, 270, 5)) > 2 * lum(toward(west, 90, 5)));
}

TEST(a_world_with_a_sun_of_its_own_is_told_the_straight_light) {
  const r::SkyLight in = r::sky_light(under_sun(45), {.beam = true}),
                    out = r::sky_light(under_sun(45), {.curve = 1, .beam = false});
  CHECK(beam(out) > 0);
  CHECK(out.toward[0] > 0.6 && out.toward[1] > 0.6);
  CHECK(lum(toward(in, 90, 45)) > 2 * lum(toward(out, 90, 45)));
}

TEST(a_cloud_before_the_sun_dims_it_and_spreads_it) {
  const r::SkyLight clear = r::sky_light(under_sun(50)), thin = r::sky_light(under_sheet(0.8)),
                    thick = r::sky_light(under_sheet(20));
  CHECK(near(clear.pass, 1, 1e-9));
  CHECK_MSG(thin.pass < 0.95 && thin.pass > 0.1, std::to_string(thin.pass));
  CHECK_MSG(thick.pass < 0.02, std::to_string(thick.pass));
  CHECK(beam(thick) < 0.05 * beam(clear));
  CHECK(thick.level < clear.level);
  CHECK(thick.level > 0.1 * clear.level);  // the lid is a lamp itself
  // Alike all round under the thick one, not so in the clear.
  const auto apart = [](const r::SkyLight& s) {
    return lum(toward(s, 90, 45)) / lum(toward(s, 270, 45));
  };
  CHECK_MSG(apart(thick) < 1.6 && apart(clear) > 2,
            std::to_string(apart(thick)) + " and " + std::to_string(apart(clear)));
}

TEST(a_painted_sky_lights_in_its_colours) {
  const r::SkyLight fire = r::sky_light(painted("blaze")), dark = r::sky_light(painted("pitch")),
                    none = r::sky_light(painted("black"));
  CHECK(fire.level > 2 * dark.level);
  CHECK(none.level < 0.02);
  const auto& top = fire.dome.light[size_t{b::kDomeUnder} - 1];
  CHECK(top[0] > top[1] && top[1] > top[2]);
}

TEST(asked_frame_by_frame_it_comes_to_the_same) {
  const r::FrameView v = under_sheet(1.5);
  r::SkyLamp kept;
  r::update_sky_lamp(kept, under_sun(50));
  for (int i = 0; i < 200; i++) r::update_sky_lamp(kept, v);
  const r::SkyLight at_once = r::sky_light(v);
  CHECK(near(kept.light.level, at_once.level, 0.03 * at_once.level));
  for (int p = 0; p < b::kDomePieces; p++) {
    const auto& c = kept.light.dome.light[static_cast<size_t>(p)];
    for (const float x : c) CHECK(std::isfinite(x) && x >= 0);
  }
}

// No sky, however odd its sun, gives light that is no number.
TEST(every_sky_type_gives_a_finite_light) {
  for (const r::SkyType& t : r::sky_types()) {
    for (const double sun : {-30.0, -3.0, 0.0, 12.0, 90.0}) {
      r::FrameView v = under_sun(sun);
      v.style = t.style;
      const r::SkyLight s = r::sky_light(v);
      CHECK_MSG(
          std::isfinite(s.level) && s.level >= 0 && s.level < 4,
          std::string(t.name) + " at " + std::to_string(sun) + ": " + std::to_string(s.level));
    }
  }
}
