// Spent cases: their kinds and landing sounds (shells.hpp).
//
// ge:summary Spent cases: sizes, looks and the landing sounds from their modes
// ge:keywords classicenhance shells casing look sound modes
// ge:skill classic classicenhance
// ge:test tests/classic_enhance_shells_test.cpp
#include "shooters_edge/classic/enhance/shells.hpp"

#include <algorithm>
#include <cstdlib>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"

namespace ge::classic {

namespace {

namespace lm = ge::core::libm;

// A decaying sine: amplitude `a`, frequency `f` Hz, decay time `tau` s (to 1/e), at `t` s.
double mode(double a, double f, double tau, double t) {
  return a * lm::exp(-t / tau) * lm::sin(2 * core::kPi * f * t);
}

}  // namespace

CasingSize casing_size(Casing c) {
  switch (c) {
    case Casing::hull:
      return {3.2f, "hull", "case.shell"};
    case Casing::brass:
      return {2.4f, "brass", "case.rifle"};
    case Casing::heavy:
      return {5.0f, "heavy", "case.heavy"};
    case Casing::pistol:
      return {1.1f, "pistol", "case.pistol"};
  }
  return {3.2f, "hull", "case.shell"};
}

audio::Pcm casing_sound(Casing c, detail::SurfaceClass on, int variant) {
  using detail::SurfaceClass;
  audio::Pcm out;
  out.rate = kCasingRate;
  const double length_s = c == Casing::heavy ? 0.45 : 0.3;
  out.samples.assign(size_t(length_s * kCasingRate), 0.0f);
  core::Rng rng = core::make_rng(0x5eed0000u + uint32_t(c) * 977u + uint32_t(on) * 131u +
                                 uint32_t(std::abs(variant) % kCasingVariants) * 7919u);
  // How much of the case's ring the surface lets out, and the surface's own knock.
  double ring = 1, knock = 0.5, knock_f = 900, knock_tau = 0.006, thud = 0.2;
  bool metal = false;
  switch (on) {
    case SurfaceClass::metal:
      metal = true;
      knock = 0.4;
      knock_f = 1400;
      break;
    case SurfaceClass::wood:
      ring = 0.55;
      knock = 0.8;
      knock_f = 420;
      knock_tau = 0.012;
      thud = 0.35;
      break;
    case SurfaceClass::dirt:
    case SurfaceClass::grass:
    case SurfaceClass::sand:
    case SurfaceClass::liquid:
      ring = 0.12;
      knock = 0.5;
      knock_f = 260;
      knock_tau = 0.01;
      thud = 0.5;
      break;
    default:  // stone, tile and the rest: hard
      break;
  }
  // The case's own modes: a free tube's partials (brass rings; the plastic hull's head rings
  // briefly under its knock).
  const double f0 = (c == Casing::brass    ? 3300
                     : c == Casing::heavy  ? 1700
                     : c == Casing::pistol ? 4300
                                           : 2400) *
                    core::range(rng, 0.94, 1.06);
  const double partial[4] = {1, 2.76, 5.40, 8.93};
  const double tau0 = c == Casing::hull     ? 0.03
                      : c == Casing::heavy  ? 0.22
                      : c == Casing::pistol ? 0.1
                                            : 0.14;
  const double ring_gain = (c == Casing::hull ? 0.35 : 1.0) * ring;
  double amp[4];
  for (int k = 0; k < 4; ++k) amp[k] = ring_gain * core::range(rng, 0.5, 1.0) / (1 + k * 0.6);
  // A second strike a moment after the first (the other end coming down), quieter.
  const double second_s = core::range(rng, 0.008, 0.03);
  const double second = core::range(rng, 0.3, 0.6);
  for (size_t i = 0; i < out.samples.size(); ++i) {
    const double t = double(i) / kCasingRate;
    double v = 0;
    for (int strike = 0; strike < 2; ++strike) {
      const double ts = t - (strike == 0 ? 0 : second_s);
      if (ts < 0) continue;
      const double g = strike == 0 ? 1 : second;
      for (int k = 0; k < 4; ++k) v += g * mode(amp[k], f0 * partial[k], tau0 / (1 + k * 0.7), ts);
      v += g * mode(knock, knock_f, knock_tau, ts);
      v += g * mode(thud, 140, 0.015, ts);
      if (metal) v += g * mode(0.25, 760, 0.07, ts) + g * mode(0.15, 1930, 0.05, ts);
    }
    // The click of the touch: a short burst of noise.
    if (t < 0.002) v += core::range(rng, -0.6, 0.6) * (1 - t / 0.002);
    out.samples[i] = static_cast<float>(v);
  }
  float peak = 0;
  for (const float s : out.samples) peak = std::max(peak, std::abs(s));
  if (peak > 0)
    for (float& s : out.samples) s *= 0.6f / peak;
  // The last 5 ms faded out, so it ends in silence.
  const size_t fade = kCasingRate / 200;
  for (size_t i = 0; i < fade && i < out.samples.size(); ++i)
    out.samples[out.samples.size() - 1 - i] *= float(i) / float(fade);
  return out;
}

std::string casing_sound_name(Casing c, detail::SurfaceClass on, int variant) {
  return "ce/shell/" + std::string(casing_size(c).name) + "/" +
         std::string(detail::surface_name(on)) + "/" +
         std::to_string(std::abs(variant) % kCasingVariants);
}

bool parse_casing_sound(std::string_view name, Casing* c, detail::SurfaceClass* on, int* variant) {
  constexpr std::string_view kPrefix = "ce/shell/";
  if (!name.starts_with(kPrefix)) return false;
  name.remove_prefix(kPrefix.size());
  const size_t a = name.find('/');
  if (a == std::string_view::npos) return false;
  const size_t b = name.find('/', a + 1);
  if (b == std::string_view::npos) return false;
  const std::string_view kind = name.substr(0, a), surface = name.substr(a + 1, b - a - 1),
                         number = name.substr(b + 1);
  bool found = false;
  for (int k = 0; k < kCasings && !found; ++k)
    if (casing_size(static_cast<Casing>(k)).name == kind) {
      *c = static_cast<Casing>(k);
      found = true;
    }
  if (!found) return false;
  found = false;
  for (int k = 0; k < detail::kSurfaceClasses && !found; ++k)
    if (detail::surface_name(static_cast<detail::SurfaceClass>(k)) == surface) {
      *on = static_cast<detail::SurfaceClass>(k);
      found = true;
    }
  if (!found || number.size() != 1 || number[0] < '0' || number[0] >= char('0' + kCasingVariants))
    return false;
  *variant = number[0] - '0';
  return true;
}

}  // namespace ge::classic
