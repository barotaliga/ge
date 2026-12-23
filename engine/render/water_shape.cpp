// What a body's water is made of before a frame draws it, worked out once on the CPU: the detail
// band past the simulation's waves, a pool's chop, the foam a sea's folds make and a shore's mask.
//
// ge:summary A body's drawn water worked out once: detail waves, chop, the foam's law, shore mask
// ge:keywords render water detail-waves spectrum-tail chop whitecaps foam fold shore-mask chamfer
// ge:skill render water
// ge:test tests/render_water_test.cpp
#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "render/water.hpp"
#include "water/spectrum.hpp"

namespace ge::render {

namespace {

namespace lm = core::libm;
constexpr double kPi = 3.14159265358979323846;

// The deep-water wavenumber of an angular frequency.
double deep_k(double w) { return w * w / water::kGravity; }
double deep_w(double length) { return std::sqrt(water::kGravity * 2 * kPi / length); }

}  // namespace

WaterFoam foam_of(const water::Waves& waves, std::span<const water::Component> detail) {
  WaterFoam f;
  f.hs = 4 * std::sqrt(waves.m0);
  // A calm lake still laps its shore a few centimetres; a sea runs up most of its height.
  f.runup = 0.03 + 0.7 * f.hs;
  if (waves.count == 0 || waves.sea.hs <= 0) return f;
  // The waves that fold: every laid one, and the detail band's down to kFoamShortest m (faded in
  // from twice that, as water.wgsl's `fold_at` keeps them), so the whitecaps are the short steep
  // waves breaking where the long ones' crests carry them; and the folds' own size, the wavelength
  // their slopes weigh most (k weighted by (k a)^2).
  double var = 0, sk = 0;
  const auto fold = [&](const water::Component& c) {
    double keep = std::clamp((2 * kPi / c.k - kFoamShortest) / kFoamShortest, 0.0, 1.0);
    keep = keep * keep * (3 - 2 * keep);
    const double ka = keep * c.k * c.a;
    var += 0.5 * ka * ka;
    sk += 0.5 * ka * ka * c.k;
  };
  for (int i = 0; i < waves.count; ++i) fold(waves.c[i]);
  for (const water::Component& c : detail) fold(c);
  f.fold_length = sk > 0 ? 2 * kPi * var / sk : 0;
  f.wind = water::wind_of(waves.sea);
  f.cover = water::whitecap_cover(f.wind);
  // The foam drifts with the surface's water, about 3 % of the wind.
  f.drift = 0.03 * f.wind;
  // The Jacobian's trace is 1 - sum k a sin(phi), Gaussian of variance sum (k a)^2 / 2: the
  // fold under which `active` of the surface lies is 1 - sigma z, z the normal's quantile.
  const double active = kFoamActive * f.cover;
  if (active < 1e-6 || var <= 0) return f;
  double lo = 0, hi = 12;
  for (int i = 0; i < 60; ++i) {
    const double z = 0.5 * (lo + hi);
    (0.5 * std::erfc(z / std::sqrt(2.0)) > active ? lo : hi) = z;
  }
  f.sigma = std::sqrt(var);
  f.fold = 1 - f.sigma * 0.5 * (lo + hi);
  return f;
}

WaterDetail detail_waves(const water::Waves& laid, int count, uint32_t seed, double shortest,
                         double finest) {
  WaterDetail out;
  const water::Sea& sea = laid.sea;
  if (sea.hs <= 0 || sea.tp <= 0 || count <= 0) return out;
  const double norm = water::normaliser(sea);
  const double w0 = laid.w_hi > 0 ? laid.w_hi : 2 * kPi / sea.tp * 3;
  const double w1 = deep_w(shortest), w2 = deep_w(finest);
  if (w1 <= w0) return out;
  core::Rng rng = core::make_rng(seed);
  // Slices even in the log of the frequency; each its energy at its middle.
  const double step = lm::log(w1 / w0) / count;
  for (int i = 0; i < count; ++i) {
    const double lo = w0 * lm::exp(step * i), hi = w0 * lm::exp(step * (i + 1));
    double e = 0;
    constexpr int kTaps = 8;
    for (int j = 0; j < kTaps; ++j) {
      const double w = lo + (hi - lo) * (j + 0.5) / kTaps;
      e += water::jonswap_at(sea, w, norm) * (hi - lo) / kTaps;
    }
    const double w = std::sqrt(lo * hi), k = deep_k(w);
    // The short waves spread wider than the peak: up to a right angle either side.
    const double off = (core::next(rng) * 2 - 1) * kPi * 0.5;
    const double heading = sea.toward + off;
    water::Component c;
    c.w = w;
    c.k = k;
    c.kx = k * lm::sin(heading);
    c.kz = k * lm::cos(heading);
    c.a = std::sqrt(2 * e);
    c.phase = core::next(rng) * 2 * kPi;
    out.mss += 0.5 * (k * c.a) * (k * c.a);
    out.waves.push_back(c);
  }
  // The tail's slope variance, the integral of k^2 S over the band past the detail's.
  constexpr int kTail = 64;
  const double tail = lm::log(w2 / w1) / kTail;
  for (int i = 0; i < kTail; ++i) {
    const double lo = w1 * lm::exp(tail * i), hi = w1 * lm::exp(tail * (i + 1));
    const double w = std::sqrt(lo * hi), k = deep_k(w);
    out.tail_mss += k * k * water::jonswap_at(sea, w, norm) * (hi - lo);
  }
  return out;
}

std::vector<water::Component> chop_waves(double rms_slope, int count, uint32_t seed, double longest,
                                         double shortest) {
  std::vector<water::Component> out;
  if (rms_slope <= 0 || count <= 0 || shortest <= 0 || longest <= shortest) return out;
  // Surface tension over density (m^3/s^2): the ripples under a couple of centimetres run faster
  // than gravity alone would take them.
  constexpr double kTension = 7.28e-5;
  core::Rng rng = core::make_rng(seed);
  // Each component the same share of the slope's variance: ka = sqrt(2 s^2 / count).
  const double ka = std::sqrt(2 * rms_slope * rms_slope / count);
  // Coprime with any count it is given that is not a multiple of 7: the headings shuffled
  // against the lengths, so no length runs only one way.
  const int stride = count % 7 == 0 ? 5 : 7;
  for (int i = 0; i < count; ++i) {
    const double f = (i + 0.5) / count;
    const double length = longest * lm::exp(f * lm::log(shortest / longest));
    const double k = 2 * kPi / length;
    const double heading = 2 * kPi * (((i * stride) % count) + core::next(rng)) / count;
    water::Component c;
    c.k = k;
    c.w = std::sqrt(water::kGravity * k + kTension * k * k * k);
    c.kx = k * lm::sin(heading);
    c.kz = k * lm::cos(heading);
    c.a = ka / k;
    c.phase = core::next(rng) * 2 * kPi;
    out.push_back(c);
  }
  return out;
}

ShoreMask shore_mask(const water::Body& body) {
  ShoreMask m;
  const std::vector<water::Point>& s = body.shore;
  const double w = body.box[2] - body.box[0], h = body.box[3] - body.box[1];
  if (s.size() < 3 || !(w > 0) || !(h > 0)) return m;
  m.texel = std::max(kShoreTexel, std::max(w, h) / kShoreMask);
  m.cols = std::max(1, static_cast<int>(std::ceil(w / m.texel)));
  m.rows = std::max(1, static_cast<int>(std::ceil(h / m.texel)));
  m.texels.assign(static_cast<size_t>(m.cols) * static_cast<size_t>(m.rows), 0);
  const auto at = [&](int c, int r) -> uint8_t& {
    return m.texels[static_cast<size_t>(r) * static_cast<size_t>(m.cols) + static_cast<size_t>(c)];
  };
  // Filled even-odd at each texel's middle, a row at a time.
  std::vector<double> xs;
  for (int r = 0; r < m.rows; ++r) {
    const double z = body.box[1] + (r + 0.5) * m.texel;
    xs.clear();
    for (size_t i = 0, j = s.size() - 1; i < s.size(); j = i++) {
      if ((s[i].z > z) != (s[j].z > z))
        xs.push_back(s[i].x + (s[j].x - s[i].x) * (z - s[i].z) / (s[j].z - s[i].z));
    }
    std::sort(xs.begin(), xs.end());
    for (size_t k = 0; k + 1 < xs.size(); k += 2) {
      const int c0 =
          std::max(0, static_cast<int>(std::ceil((xs[k] - body.box[0]) / m.texel - 0.5)));
      const int c1 = std::min(
          m.cols - 1, static_cast<int>(std::floor((xs[k + 1] - body.box[0]) / m.texel - 0.5)));
      for (int c = c0; c <= c1; ++c) at(c, r) = 255;
    }
  }
  // Grown by a texel round the outline: every texel the shore passes through, and its neighbours.
  for (size_t i = 0, j = s.size() - 1; i < s.size(); j = i++) {
    const double ex = s[i].x - s[j].x, ez = s[i].z - s[j].z;
    const double len = std::sqrt(ex * ex + ez * ez);
    const int n = std::max(1, static_cast<int>(std::ceil(2 * len / m.texel)));
    for (int k = 0; k <= n; ++k) {
      const double t = static_cast<double>(k) / n;
      const int c =
          static_cast<int>(std::floor((s[j].x + t * (s[i].x - s[j].x) - body.box[0]) / m.texel));
      const int r =
          static_cast<int>(std::floor((s[j].z + t * (s[i].z - s[j].z) - body.box[1]) / m.texel));
      for (int dr = -1; dr <= 1; ++dr) {
        for (int dc = -1; dc <= 1; ++dc) {
          if (c + dc >= 0 && c + dc < m.cols && r + dr >= 0 && r + dr < m.rows)
            at(c + dc, r + dr) = 255;
        }
      }
    }
  }
  // Past the shore, how near the water: 127 at the grown outline falling to 0 at kShoreReach m,
  // by a chamfer distance (3 a side step, 4 a diagonal) in two sweeps.
  const int reach = std::max(2, static_cast<int>(std::ceil(kShoreReach / m.texel)));
  constexpr int kFar = 1 << 28;
  std::vector<int> d(m.texels.size(), kFar);
  for (size_t i = 0; i < d.size(); ++i)
    if (m.texels[i] == 255) d[i] = 0;
  const auto relax = [&](int c, int r, int dc, int dr, int step) {
    const int cc = c + dc, rr = r + dr;
    if (cc < 0 || cc >= m.cols || rr < 0 || rr >= m.rows) return;
    int& here = d[static_cast<size_t>(r) * static_cast<size_t>(m.cols) + static_cast<size_t>(c)];
    const int there =
        d[static_cast<size_t>(rr) * static_cast<size_t>(m.cols) + static_cast<size_t>(cc)];
    here = std::min(here, there + step);
  };
  for (int r = 0; r < m.rows; ++r) {
    for (int c = 0; c < m.cols; ++c) {
      relax(c, r, -1, 0, 3);
      relax(c, r, 0, -1, 3);
      relax(c, r, -1, -1, 4);
      relax(c, r, 1, -1, 4);
    }
  }
  for (int r = m.rows - 1; r >= 0; --r) {
    for (int c = m.cols - 1; c >= 0; --c) {
      relax(c, r, 1, 0, 3);
      relax(c, r, 0, 1, 3);
      relax(c, r, 1, 1, 4);
      relax(c, r, -1, 1, 4);
    }
  }
  for (size_t i = 0; i < d.size(); ++i) {
    if (m.texels[i] == 255) continue;
    const double near = 1 - d[i] / (3.0 * reach);
    m.texels[i] = near > 0 ? static_cast<uint8_t>(std::lround(127 * near)) : 0;
  }
  return m;
}

}  // namespace ge::render
