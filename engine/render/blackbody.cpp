// Planck's law against the colour matching functions' fit, sRGB, and the table.
//
// ge:summary Blackbody definitions: the spectrum integrated to XYZ, sRGB, and the table's rows
// ge:keywords render blackbody planck cie xyz srgb blackbody_table blackbody_cd blackbody_rows
// ge:skill render
// ge:test tests/render_blackbody_test.cpp
#include "render/blackbody.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>

#include "core/libm/libm.hpp"

namespace ge::render {

namespace {

namespace lm = ge::core::libm;

// The CIE 1931 2-degree observer as sums of piecewise Gaussians, nm.
double lobe(double nm, double mu, double below, double above) {
  const double t = (nm - mu) / (nm < mu ? below : above);
  return lm::exp(-0.5 * t * t);
}
double cie_x(double nm) {
  return 1.056 * lobe(nm, 599.8, 37.9, 31.0) + 0.362 * lobe(nm, 442.0, 16.0, 26.7) -
         0.065 * lobe(nm, 501.1, 20.4, 26.2);
}
double cie_y(double nm) {
  return 0.821 * lobe(nm, 568.8, 46.9, 40.5) + 0.286 * lobe(nm, 530.9, 16.3, 31.1);
}
double cie_z(double nm) {
  return 1.217 * lobe(nm, 437.0, 11.8, 36.0) + 0.681 * lobe(nm, 459.0, 26.0, 13.8);
}

constexpr int kFromNm = 380, kToNm = 780;

// What a wavelength gives whatever the temperature. Planck's law, W / (sr m^2 m), is
// `scale` / expm1(kHc / (`lk` * T)).
struct Band {
  double scale, lk;
  double x, y, z;  // the observer's weights
};
constexpr double kH = 6.62607015e-34, kC = 2.99792458e8, kB = 1.380649e-23;
constexpr double kHc = kH * kC;

using Bands = std::array<Band, kToNm - kFromNm + 1>;
const Bands& bands() {
  static const Bands table = [] {
    Bands b{};
    for (int nm = kFromNm; nm <= kToNm; ++nm) {
      const double l = nm * 1e-9;
      b[static_cast<size_t>(nm - kFromNm)] = {2 * kH * kC * kC / (l * l * l * l * l), l * kB,
                                              cie_x(nm), cie_y(nm), cie_z(nm)};
    }
    return b;
  }();
  return table;
}

struct Xyz {
  double x, y, z;
};

Xyz integrate(double k) {
  Xyz s{0, 0, 0};
  for (const Band& w : bands()) {
    const double b = w.scale / lm::expm1(kHc / (w.lk * k)) * 1e-9;  // per nm
    s.x += b * w.x;
    s.y += b * w.y;
    s.z += b * w.z;
  }
  return s;
}

// The tristimulus values of a blackbody at `k`: W/(sr m^2) weighted by each function. The last few
// temperatures' are kept, since a fire asks for its own every frame and torches share one.
Xyz tristimulus(double k) {
  struct Kept {
    double k = 0;  // 0: none (the clamp's floor is above it)
    Xyz xyz{};
  };
  thread_local std::array<Kept, 8> kept;
  thread_local size_t next = 0;
  k = std::clamp(k, 200.0, 40000.0);
  for (const Kept& e : kept)
    if (e.k == k) return e.xyz;
  const Xyz s = integrate(k);
  kept[next] = {k, s};
  next = (next + 1) % kept.size();
  return s;
}

constexpr double kLuma[3] = {0.2126, 0.7152, 0.0722};

}  // namespace

Blackbody blackbody(double kelvin) {
  const Xyz c = tristimulus(kelvin);
  static const double y1000 = tristimulus(1000).y;
  double rgb[3] = {3.2406 * c.x - 1.5372 * c.y - 0.4986 * c.z,
                   -0.9689 * c.x + 1.8758 * c.y + 0.0415 * c.z,
                   0.0557 * c.x - 0.2040 * c.y + 1.0570 * c.z};
  double l = 0;
  for (int i = 0; i < 3; ++i) {
    rgb[i] = std::max(rgb[i], 0.0);
    l += kLuma[i] * rgb[i];
  }
  Blackbody out{};
  for (int i = 0; i < 3; ++i) out.rgb[i] = static_cast<float>(l > 0 ? rgb[i] / l : 0);
  out.luminance = c.y / y1000;
  return out;
}

double blackbody_cd(double kelvin) { return 683.0 * tristimulus(kelvin).y; }

HeatLight heat_light(double kelvin) {
  const auto exact = [](double k) {
    const Blackbody b = blackbody(k);
    return HeatLight{{b.rgb[0], b.rgb[1], b.rgb[2]}, blackbody_cd(k)};
  };
  if (!(kelvin >= kHeatLoK && kelvin < kHeatHiK)) return exact(kelvin);
  // `cd` kept as its logarithm, near straight over a step; 0: not worked out yet.
  constexpr size_t kRows = static_cast<size_t>((kHeatHiK - kHeatLoK) / kHeatStepK) + 1;
  thread_local std::array<HeatLight, kRows> rows{};
  const auto row = [&](size_t i) -> const HeatLight& {
    HeatLight& r = rows[i];
    if (r.cd == 0) {
      r = exact(kHeatLoK + kHeatStepK * static_cast<double>(i));
      r.cd = lm::log(r.cd);
    }
    return r;
  };
  const double at = (kelvin - kHeatLoK) / kHeatStepK;
  const size_t i = static_cast<size_t>(at);
  const double f = at - static_cast<double>(i);
  const HeatLight &a = row(i), &b = row(i + 1);
  HeatLight out{};
  for (int c = 0; c < 3; ++c)
    out.rgb[c] = static_cast<float>(a.rgb[c] + (static_cast<double>(b.rgb[c]) - a.rgb[c]) * f);
  out.cd = lm::exp(a.cd + (b.cd - a.cd) * f);
  return out;
}

const BlackbodyRows& blackbody_rows() {
  static const BlackbodyRows table = [] {
    BlackbodyRows t{};
    const double top = tristimulus(kBlackbodyHiK).y;
    for (uint32_t i = 0; i < kBlackbodyRows; ++i) {
      const double k = kBlackbodyLoK + (kBlackbodyHiK - kBlackbodyLoK) * i / (kBlackbodyRows - 1);
      const Blackbody b = blackbody(k);
      for (int c = 0; c < 3; ++c) t.rows[i][c] = b.rgb[c];
      t.rows[i][3] = static_cast<float>(tristimulus(k).y / top);
    }
    return t;
  }();
  return table;
}

void blackbody_table(float out[kBlackbodyRows][4]) {
  std::memcpy(out, blackbody_rows().rows, sizeof(BlackbodyRows::rows));
}

}  // namespace ge::render
