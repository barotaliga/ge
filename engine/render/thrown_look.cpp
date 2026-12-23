// The film of burning gas, thrown fire's sprites, seeking bolts' beam segments and both's lights.
//
// ge:summary Thrown fire's film and sprites, seeking bolts' beam segments, their lights
// ge:keywords render flamethrower thrown-fire film blackbody lightning seeking-bolt beam lights
// ge:skill render
// ge:test tests/render_thrown_look_test.cpp
#include "render/thrown_look.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/noise.hpp"
#include "render/blackbody.hpp"

namespace ge::render {

namespace pt = ge::particles;
namespace libm = core::libm;

namespace {

constexpr double kDiscStep = 0.22;  // a strip's discs this far apart, a share of its width
constexpr int kDiscsMost = 160;     // a strip
constexpr double kFireKelvin = 1750;

uint8_t byte(double v) { return static_cast<uint8_t>(std::lround(std::clamp(v, 0.0, 1.0) * 255)); }
double encoded(double linear) {
  const double v = std::clamp(linear, 0.0, 1.0);
  return v <= 0.0031308 ? v * 12.92 : 1.055 * libm::pow(v, 1 / 2.4) - 0.055;
}

// Four octaves of value noise, each turned off the last so no lattice shows, about 0..1.
double billows(double x, double y, double seed) {
  double sum = 0, share = 0.5, scale = 0.5;
  for (int octave = 0; octave < 4; ++octave) {
    sum += share * core::value_noise(x, y, scale, seed + octave * 17);
    const double turned = 0.8 * x - 0.6 * y;
    y = 0.6 * x + 0.8 * y;
    x = turned;
    share *= 0.5;
    scale *= 0.5;
  }
  return sum / 0.9375;
}

// The noise with its middle pulled apart, so tongues have edges.
double torn(double n) { return std::clamp((n - 0.5) * 2.6 + 0.5, 0.0, 1.0); }

// How hot the gas is at (u, v), -1..1 across the frame, `s` of the way through the film: a ball
// swelling to fill the frame, torn at its rim, eaten away by cool gas from outside in.
double gas_heat(double u, double v, double s) {
  const double r = std::sqrt(u * u + v * v);
  if (r >= 1) return 0;
  const double open = 1 - (1 - s) * (1 - s);
  const double ball = 0.55 + 0.5 * open;
  // The gas is read where it came from, so its folds are carried out as it swells.
  const double back = 1 / (0.55 + 0.6 * open), drift = 0.6 * s;
  const double fold = billows(u * back + 7, v * back + 11 - drift, 3);
  const double tear = billows(u * back * 1.6 + 23 + 0.9 * fold, v * back * 1.6 + 5 - drift, 9);
  const double gas = 0.35 * torn(fold) + 0.65 * torn(tear);
  const double heat = 1.1 * (1 - r / ball) + 1.25 * gas - (0.35 + 0.75 * s);
  const double rim = std::clamp((0.95 - r) / 0.15, 0.0, 1.0);
  return std::clamp(heat, 0.0, 1.0) * rim;
}

LocalLight lamp(const double at[3], const float rgb[3], double candela, double radius_m) {
  LocalLight l;
  std::copy_n(at, 3, l.position);
  std::copy_n(rgb, 3, l.colour);
  l.candela = static_cast<float>(candela);
  l.radius_m = static_cast<float>(radius_m);
  // To half a lux.
  l.range_m = static_cast<float>(std::clamp(std::sqrt(candela / 0.5), 2.0, 40.0));
  return l;
}

struct Disc {
  double at[3];
  double width_m;
  double strength;
};

void add_disc(const Disc& d, const FireSprites& look, pt::FireStripKind kind, double share,
              std::vector<SpriteDraw>& out) {
  const bool jet = kind == pt::FireStripKind::jet;
  const float* rgb = jet ? look.jet_rgb : look.pilot_rgb;
  SpriteDraw s;
  s.frame = look.disc;
  std::copy_n(d.at, 3, s.position);
  std::copy_n(d.at, 3, s.last);
  // A disc is faint at its rim: half as wide again reads as the strip's width.
  s.scale = static_cast<float>(1.5 * d.width_m / look.disc_px);
  s.blend = SpriteBlend::add;
  std::copy_n(rgb, 3, s.colour);
  s.colour[3] = static_cast<float>(d.strength * share);
  s.glow = jet ? look.jet_glow : look.pilot_glow;
  s.outdoor = 0;
  out.push_back(s);
}

void add_strip(std::span<const pt::FireStripPoint> line, pt::FireStripKind kind,
               const FireSprites& look, double metres, std::vector<SpriteDraw>& out) {
  double gap = 0;  // still to go before the next disc, m
  int laid = 0;
  const double least = line.back().along * metres / kDiscsMost;
  for (size_t i = 0; i + 1 < line.size(); ++i) {
    const pt::FireStripPoint &a = line[i], &b = line[i + 1];
    const double run = (b.along - a.along) * metres;
    while (gap < run && laid < kDiscsMost) {
      const double t = gap / run;
      Disc d{};
      for (int k = 0; k < 3; ++k) d.at[k] = a.at[k] + (b.at[k] - a.at[k]) * t;
      d.width_m = (a.width + (b.width - a.width) * t) * metres;
      d.strength = a.strength + (b.strength - a.strength) * t;
      const double step = std::max({d.width_m * kDiscStep, least, 1e-3});
      if (d.strength > 0.004) add_disc(d, look, kind, std::min(1.0, 1.4 * kDiscStep), out);
      ++laid;
      gap += step;
    }
    gap -= run;
  }
}

}  // namespace

std::vector<SpriteFrame> fire_film(uint32_t frames, uint32_t px) {
  frames = std::max(2u, frames);
  px = std::max(8u, px);
  std::vector<SpriteFrame> film(frames);
  for (uint32_t i = 0; i < frames; ++i) {
    SpriteFrame& f = film[i];
    f.width = f.height = px;
    f.origin[0] = f.origin[1] = static_cast<float>(px) / 2;
    f.rgba.assign(size_t{px} * px * 4, 0);
    const double s = static_cast<double>(i) / (frames - 1);
    const double left = std::clamp((1 - s) / 0.3, 0.0, 1.0);  // the last of it goes out
    for (uint32_t y = 0; y < px; ++y) {
      for (uint32_t x = 0; x < px; ++x) {
        const double u = 2 * (x + 0.5) / px - 1, v = 1 - 2 * (y + 0.5) / px;
        const double heat = gas_heat(u, v, s);
        if (heat <= 0) continue;
        const Blackbody b = blackbody((1200 + 1700 * heat) * (1 - 0.2 * s));
        const double most = std::max({b.rgb[0], b.rgb[1], b.rgb[2]});
        uint8_t* p = &f.rgba[(size_t{y} * px + x) * 4];
        for (int c = 0; c < 3; ++c) p[c] = byte(encoded(b.rgb[c] / most));
        p[3] = byte(left * libm::pow(heat, 1.4));
      }
    }
  }
  return film;
}

void fire_sprites(const pt::FireDrawn& fire, const FireSprites& look, const double eye[3],
                  double metres, std::vector<SpriteDraw>& out) {
  for (const pt::FireStrip& s : fire.strips)
    add_strip(std::span(fire.points).subspan(s.first, s.count), s.kind, look, metres, out);
  for (const pt::FireBillow& b : fire.billows) {
    double to[3], far = 0;
    for (int k = 0; k < 3; ++k) {
      to[k] = eye[k] - b.at[k];
      far += to[k] * to[k];
    }
    far = std::sqrt(far);
    // Toward the eye, never more than half the way, and smaller by as much: the same on the screen.
    const double lift = far > 0 ? std::min(0.5, look.lift * b.tall * metres / far) : 0;
    SpriteDraw s;
    for (int k = 0; k < 3; ++k) s.position[k] = s.last[k] = b.at[k] + to[k] * lift;
    s.facing = SpriteFacing::parallel_oriented;
    s.roll = b.roll;
    s.scale = static_cast<float>(b.tall * metres * (1 - lift) / look.film_px);
    s.blend = SpriteBlend::add;
    s.glow = look.glow;
    s.outdoor = 0;
    const float place = b.film * static_cast<float>(look.film_frames - 1);
    const auto frame = std::min(static_cast<uint32_t>(place), look.film_frames - 1);
    const float past = place - static_cast<float>(frame);
    for (uint32_t k = 0; k < 2; ++k) {
      s.colour[3] = b.strength * (k == 0 ? 1 - past : past);
      s.frame = look.film + frame + k;
      if (s.colour[3] > 0.004f) out.push_back(s);
    }
  }
}

int fire_lights(std::span<const pt::FirePart> parts, double metres, double candela, uint32_t seed,
                std::span<LocalLight> out) {
  constexpr size_t kMost = 8;
  pt::FireHeart hearts[kMost];
  const int n = pt::fire_hearts(parts, std::span(hearts, std::min(kMost, out.size())));
  const HeatLight fire = heat_light(kFireKelvin);
  int lit = 0;
  for (int i = 0; i < n; ++i) {
    const pt::FireHeart& h = hearts[i];
    const double cd = candela * h.sizes * h.heat * metres;
    if (cd < 0.5) continue;
    LocalLight l = lamp(h.at, fire.rgb, cd, 0.4);
    l.flicker = Flicker::flame;
    l.rate_hz = 14;
    l.seed = seed + static_cast<uint32_t>(i);
    out[static_cast<size_t>(lit++)] = l;
  }
  return lit;
}

void bolt_beam(const pt::BoltDrawn& bolts, const double origin[3], float width, float level,
               BeamShape& out) {
  std::copy_n(origin, 3, out.origin);
  out.level = level;
  out.strike = 0;
  out.count = 0;
  for (const pt::BoltStrand& strand : bolts.strands) {
    const auto line = std::span(bolts.points).subspan(strand.first, strand.count);
    float s_m = 0;
    for (size_t i = 0; i + 1 < line.size() && out.count < kMaxBeamSegments; ++i) {
      BeamSegment& g = out.seg[out.count++];
      double length = 0;
      for (int k = 0; k < 3; ++k) {
        g.a[k] = static_cast<float>(line[i].at[k] - origin[k]);
        g.b[k] = static_cast<float>(line[i + 1].at[k] - origin[k]);
        length += static_cast<double>(g.b[k] - g.a[k]) * (g.b[k] - g.a[k]);
      }
      const float share = strand.fork ? 0.6f : 1.0f;
      g.width_a = share * line[i].width / width;
      g.width_b = share * line[i + 1].width / width;
      // The faint end still shows: the light falls to a quarter, the width with it.
      g.glow = share * (0.25f + 0.375f * (line[i].strength + line[i + 1].strength));
      g.s_a = s_m;
      s_m += static_cast<float>(std::sqrt(length));
      g.s_b = s_m;
    }
  }
}

int bolt_lights(const BeamLook& look, const double from[3], std::span<const pt::BoltMark> marks,
                std::span<LocalLight> out) {
  size_t n = 0;
  if (look.root_cd > 0 && n < out.size()) out[n++] = lamp(from, look.light_rgb, look.root_cd, 0.05);
  for (const pt::BoltMark& m : marks) {
    if (m.kind == pt::MarkKind::none || m.kind == pt::MarkKind::air || n >= out.size()) continue;
    double at[3];
    // Off a wall, so it lights what stands round the hit too.
    const double off = m.kind == pt::MarkKind::wall ? 0.3 : 0;
    for (int k = 0; k < 3; ++k) at[k] = m.at[k] + m.normal[k] * off;
    out[n++] = lamp(at, look.light_rgb, look.hit_cd, 0.15);
  }
  return static_cast<int>(n);
}

}  // namespace ge::render
