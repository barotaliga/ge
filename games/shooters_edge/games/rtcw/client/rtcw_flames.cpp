// The fire of rtcw_flames.hpp: a jet handed to the engine's thrown fire, and what comes back drawn
// as this game's ribbons and pictures.
//
// ge:summary Flames handed to the engine's thrown fire, drawn as the game's ribbons and pictures
// ge:keywords rtcw return-to-castle-wolfenstein rtcw_flames flamethrower fire stream jet flame
// ge:skill render
// ge:test tests/rtcw_flames_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_flames.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/libm/libm.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

namespace sh = ge::shooter;
namespace gp = ge::particles;
using V3 = std::array<float, 3>;

constexpr size_t kPictures = 45;
constexpr float kDegree = 0.017453292519943295f;

V3 along(const V3& from, const V3& way, float far) {
  return {from[0] + way[0] * far, from[1] + way[1] * far, from[2] + way[2] * far};
}

// How a flame is turned to the eye, degrees: its own all its life, and no two neighbours alike.
float roll_of(double lit) {
  const auto n = static_cast<uint32_t>(static_cast<int64_t>(lit * 1e5));
  return static_cast<float>((n * 2654435761u >> 8) % 359u) - 179;
}

gp::FirePart part_of(const sh::FlameLaw& law, const sh::Flame& f) {
  const float lived = sh::flame_age(f);
  return {.at = {f.at.x, f.at.y, f.at.z},
          .way = {f.way.x, f.way.y, f.way.z},
          .size = sh::flame_width(law, f),
          .age_s = lived,
          .burnt = lived / sh::flame_life(law, f.force),
          .roll = roll_of(f.lit) * kDegree};
}

// A strip as ribbons, with a picture along it: the jet's runs on and on, the cone's is drawn out
// once.
void hang(RtcwFlames& flames, const gp::FireStrip& strip, int32_t now_ms) {
  if (strip.count < 2) return;
  constexpr float kJetLong = 100, kConeFrom = 0.05f;
  const bool jet = strip.kind == gp::FireStripKind::jet;
  const auto points = std::span(flames.drawn.points).subspan(strip.first, strip.count);
  const float start = 3 * (1 - static_cast<float>(now_ms % 1000) * 0.001f);
  const float whole = std::max(1.0f, points.back().along);
  RtcwRibbon r;
  r.look = jet ? RtcwRibbonLook::kJet : RtcwRibbonLook::kCone;
  for (size_t n = points.size(); n-- > 0;) {  // a ribbon's oldest joint is its first
    const gp::FireStripPoint& p = points[n];
    RtcwRibbon::Joint& j = r.joints.emplace_back();
    for (size_t i = 0; i < 3; ++i) j.at[i] = static_cast<float>(p.at[i]);
    j.made_ms = now_ms;
    j.along = jet ? start + p.along / kJetLong : kConeFrom + (1 - kConeFrom) * p.along / whole;
    j.wide = j.widened = p.width;
    j.strength = j.faded = p.strength;
  }
  if (!jet) return flames.ribbons.push_back(std::move(r));
  // Two blades of the jet lean apart, so it has a body from any side.
  constexpr float kLean = 0.3f;
  r.lean = kLean;
  flames.ribbons.push_back(r);
  r.lean = -kLean;
  flames.ribbons.push_back(std::move(r));
}

// A picture lies on its side: its long way runs to the eye's left before it is turned.
void show(RtcwFlames& flames, const gp::FireBillow& b, const RtcwGlowEye& eye) {
  const auto c = static_cast<float>(ge::core::libm::cos(b.roll));
  const auto s = static_cast<float>(ge::core::libm::sin(b.roll));
  RtcwFlames::Shown& out = flames.shown.emplace_back();
  constexpr float kSides[4][2] = {{0.5f, -0.5f}, {-0.5f, -0.5f}, {-0.5f, 0.5f}, {0.5f, 0.5f}};
  for (size_t n = 0; n < 4; ++n) {
    const float side = kSides[n][0] * b.tall, rise = kSides[n][1] * b.wide;
    const float left = side * c - rise * s, up = side * s + rise * c;
    for (size_t i = 0; i < 3; ++i)
      out.corners[n][i] = static_cast<float>(b.at[i]) + left * eye.axes[1][i] + up * eye.axes[2][i];
  }
  out.picture = static_cast<size_t>(std::min(b.film, 0.999f) * kPictures);
}

// One jet; the flames that joined others are taken out of it.
void draw(RtcwFlames& flames, sh::FlameJet& jet, const gp::FireEye& eye, bool classic) {
  std::vector<gp::FirePart>& parts = flames.parts;
  parts.clear();
  size_t first = 0;
  if (jet.open) {  // the jet always starts at the nozzle
    const sh::FlameNozzle& n = jet.told;
    parts.push_back(
        part_of(jet.law, sh::light_flame(jet.law, n.at, n.way, n.look, n.force, jet.told_at)));
    first = 1;
  }
  for (size_t n = jet.flames.size(); n-- > 0;) parts.push_back(part_of(jet.law, jet.flames[n]));
  const double let_go_s = jet.open ? -1 : flames.fire.now - jet.told_at;
  gp::draw_fire(gc::rtcw_fire_look(flames.fire, jet, classic), parts, eye, let_go_s, flames.drawn);
  const size_t all = jet.flames.size();
  for (const uint32_t n : flames.drawn.joined)  // the newest first, so those before it stay put
    if (n >= first)
      jet.flames.erase(jet.flames.begin() + static_cast<std::ptrdiff_t>(all - 1 - (n - first)));
}

// What a jet throws on the room, from the middle of its fire: a pilot flame a faint blue, a stream
// the colour of its fire, stronger and farther the more of it burns.
void light(RtcwFlames& flames, const sh::FlameJet& jet, bool pilot, int32_t now_ms) {
  constexpr float kLeast = 80, kMost = 500;
  V3 middle{};
  float all = 0;
  for (const sh::Flame& f : jet.flames) {
    const float size = sh::flame_width(jet.law, f);
    middle = along(middle, {f.at.x, f.at.y, f.at.z}, size), all += size;
  }
  if (all <= 0) return;
  const double t = static_cast<double>(now_ms);
  const auto waves =
      static_cast<float>(ge::core::libm::sin(t / 50.0) * ge::core::libm::cos(t / 43.0));
  const float size = std::clamp(all, kLeast, kMost) * (1 + 0.2f * waves);
  const float strong = std::min(1.0f, size / kMost);
  RtcwTrailLight& out = flames.lights.emplace_back();
  std::ranges::copy(along({}, middle, 1 / all), std::begin(out.at));
  if (pilot) {
    out.colour[2] = 0.5f * strong;
    out.reach = 90 + std::min(kLeast, size);
    return;
  }
  constexpr float kFire[3] = {1, 0.6f, 0.21f};
  for (size_t i = 0; i < 3; ++i) out.colour[i] = kFire[i] * strong;
  out.reach = 90 + size;
}

}  // namespace

std::vector<std::string> rtcw_flame_pictures() {
  std::vector<std::string> names;
  names.reserve(kPictures + kRtcwConePictures);
  for (size_t n = 1; n <= kPictures; ++n) names.push_back("flamethrowerFire" + std::to_string(n));
  for (size_t n = 1; n <= kRtcwConePictures; ++n)
    names.push_back("nozzleFlame" + std::to_string(n));
  return names;
}

size_t rtcw_cone_picture(int32_t now_ms) {
  const auto n = static_cast<size_t>(std::max(0, now_ms) / 50);
  return kPictures + (n + n / 2) % kRtcwConePictures;
}

void step_rtcw_flames(RtcwFlames& flames, std::span<const RtcwNozzle> nozzles,
                      const RtcwGlowEye& eye, int32_t now_ms, bool classic,
                      const RtcwFlameSweep& sweep) {
  flames.shown.clear(), flames.ribbons.clear(), flames.lights.clear();
  gc::rtcw_fire_step(flames.fire, nozzles, now_ms, sweep);
  gp::clear_fire(flames.drawn);
  gp::FireEye from;
  for (size_t i = 0; i < 3; ++i) from.at[i] = eye.at[i], from.ahead[i] = eye.axes[0][i];
  for (sh::FlameJet& j : flames.fire.jets) {
    draw(flames, j, from, classic);
    // The campaign's stream threw no light as it was first drawn.
    const bool pilot = gc::rtcw_is_pilot(flames.fire, j);
    if (pilot || !classic || !flames.fire.laws.single) light(flames, j, pilot, now_ms);
  }
  for (const gp::FireStrip& strip : flames.drawn.strips) hang(flames, strip, now_ms);
  for (const gp::FireBillow& b : flames.drawn.billows) show(flames, b, eye);
}

}  // namespace shooters_edge::client
