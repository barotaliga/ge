// The surfaces' and rounds' tables, the hit folded into its record, and a thrown piece's flight.
//
// ge:summary Strike definitions: how each surface breaks, each round, the record, a piece's flight
// ge:keywords render strike surfaces rounds table record flight hop crater nail pellet plasma
// ge:skill render
// ge:test tests/render_strike_test.cpp
#include "render/strike.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "render/explosion.hpp"
#include "render/lights.hpp"
#include "render/view.hpp"

namespace ge::render {

namespace {

using B = StrikeBreak;

constexpr std::array<StrikeSurface, 8> kSurfaces{{
    {.id = "stone"},
    {.id = "metal",
     .how = B::dent,
     .crater = 0.62f,
     .depth = 0.5f,
     .fresh = 1.15f,
     .chips = 2,
     .chip_m = 0.01f,
     .sparks = 9,
     .powder = 0.12f,
     .speed = 1.3f,
     .sticks = 0.55f},
    {.id = "wood",
     .how = B::splinter,
     .crater = 0.8f,
     .depth = 1.2f,
     .fresh = 1.6f,
     .chips = 11,
     .chip_m = 0.036f,
     .sparks = 0,
     .powder = 0.35f,
     .speed = 0.8f,
     .sticks = 1},
    {.id = "dirt",
     .how = B::crumble,
     .crater = 1.05f,
     .depth = 0.6f,
     .fresh = 0.84f,
     .chips = 13,
     .chip_m = 0.026f,
     .sparks = 0,
     .powder = 0.9f,
     .speed = 0.75f,
     .sticks = 1},
    {.id = "grass",
     .how = B::crumble,
     .crater = 1.0f,
     .depth = 0.6f,
     .fresh = 0.8f,
     .chips = 12,
     .chip_m = 0.024f,
     .sparks = 0,
     .powder = 0.5f,
     .speed = 0.75f,
     .sticks = 1},
    {.id = "sand",
     .how = B::crumble,
     .crater = 1.3f,
     .depth = 0.6f,
     .fresh = 0.92f,
     .chips = 6,
     .chip_m = 0.006f,
     .sparks = 0,
     .powder = 1.4f,
     .speed = 0.7f,
     .sticks = 1},
    {.id = "tile",
     .how = B::shatter,
     .crater = 1.1f,
     .depth = 0.6f,
     .fresh = 1.5f,
     .chips = 14,
     .chip_m = 0.03f,
     .sparks = 1,
     .powder = 0.7f,
     .speed = 1.1f,
     .sticks = 0.6f},
    {.id = "unknown"},
}};

constexpr std::array<StrikeRound, 10> kRounds{{
    {.id = "round.pellet",
     .crater_m = 0.046f,
     .depth_m = 0.016f,
     .throws = 0.7f,
     .speed = 4.2f,
     .hard = 0.3f},
    {.id = "round.bullet",
     .crater_m = 0.07f,
     .depth_m = 0.022f,
     .throws = 0.8f,
     .speed = 5.5f,
     .hard = 0.7f,
     .heat_k = 1100,
     .heat_s = 0.12f},
    {.id = "round.nail",
     .crater_m = 0.06f,
     .depth_m = 0.022f,
     .throws = 0.8f,
     .speed = 5,
     .hard = 1,
     .nail_m = 0.08f,
     .heat_k = 1350,
     .heat_s = 0.28f},
    {.id = "round.spike",
     .crater_m = 0.092f,
     .depth_m = 0.03f,
     .throws = 1,
     .speed = 6,
     .hard = 1,
     .nail_m = 0.12f,
     .heat_k = 1450,
     .heat_s = 0.4f},
    {.id = "round.slug",
     .crater_m = 0.1f,
     .depth_m = 0.07f,
     .throws = 1,
     .speed = 8,
     .hard = 1,
     .heat_k = 2300,
     .heat_s = 1.6f},
    {.id = "round.plasma",
     .crater_m = 0.17f,
     .depth_m = 0.012f,
     .throws = 0.35f,
     .speed = 4,
     .hard = 0.4f,
     .heat_k = 1750,
     .heat_s = 1.5f,
     .melt = 1,
     .glow = {0.25f, 0.55f, 1.0f},
     .glow_keys = 4},
    {.id = "round.bolt",
     .crater_m = 0.11f,
     .depth_m = 0.01f,
     .throws = 0.45f,
     .speed = 4.5f,
     .hard = 0.6f,
     .heat_k = 2000,
     .heat_s = 1.2f,
     .melt = 1,
     .glow = {1.0f, 0.4f, 0.05f},
     .glow_keys = 3},
    {.id = "round.great",
     .crater_m = 0.6f,
     .depth_m = 0.05f,
     .throws = 0.8f,
     .speed = 6,
     .hard = 1,
     .heat_k = 2300,
     .heat_s = 2.2f,
     .melt = 1,
     .glow = {0.3f, 1.0f, 0.25f},
     .glow_keys = 5},
    {.id = "round.blast",
     .crater_m = 0.32f,
     .depth_m = 0.075f,
     .throws = 2.4f,
     .speed = 8,
     .hard = 1,
     .heat_k = 1250,
     .heat_s = 0.9f,
     .soot = 0.92f},
    {.id = "round.saw",
     .crater_m = 0.009f,
     .depth_m = 0.006f,
     .throws = 1,
     .speed = 6.5f,
     .hard = 1,
     .heat_k = 1900,
     .heat_s = 0.45f,
     .cut_m = 0.1f},
}};

float dot3(const double a[3], const double b[3]) {
  return static_cast<float>(a[0] * b[0] + a[1] * b[1] + a[2] * b[2]);
}

// A number in 0..1 off a seed and a salt.
float dealt(uint32_t seed, uint32_t salt) {
  uint32_t x = (seed ^ salt) * 747796405u + 2891336453u;
  x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
  return static_cast<float>(((x >> 22u) ^ x) & 0xffffu) / 65535.0f;
}

constexpr float kPieceLife = 2.6f;  // the shader's kChipLife's longest, s
// Below this cosine to the normal a round glances off: it leaves no nail standing.
constexpr float kGlances = 0.3f;
// The scorch_m a "round.blast" of scale 1 stands for (its soot's reach, across).
constexpr double kBlastMarkM = 1.5;
// How far off a cut's line, and how far along it in its half length, a blade is still in it.
constexpr float kCutAside = 0.025f, kCutAlong = 0.5f;

// What a blade makes of the record: a straight cut as wide as its teeth, and everything it throws
// fine, for it grinds.
void blade_record(const StrikeSurface& f, const StrikeRound& r, const Strike& s, GpuStrike& g) {
  const bool metal = f.how == StrikeBreak::dent;
  const float wide = metal ? 0.32f : f.how == StrikeBreak::splinter ? 0.65f : 1.0f;
  g.kind |= kStrikeCut;
  g.radius = r.crater_m * wide * s.scale;
  g.depth = r.depth_m * s.scale;
  g.furrow = r.cut_m * s.scale / g.radius;
  g.nail_m = 0;
  if (!metal) g.heat_k = 0;
  g.chips = metal ? 0.0f : std::min(f.chips, static_cast<float>(kStrikeChips));
  g.sparks = metal && !s.wet ? static_cast<float>(kStrikeSawSparks) : 0.0f;
  g.powder = metal ? 0.0f : std::max(f.powder, 0.6f);
  g.chip_m *= f.how == StrikeBreak::splinter ? 0.7f : 0.45f;
  g.glow[0] = g.born;
  g.glow[1] = 1;
}

}  // namespace

std::span<const StrikeSurface> strike_surfaces() { return kSurfaces; }

const StrikeSurface* strike_surface(std::string_view word) {
  if (word == "sky" || word == "liquid") return nullptr;
  for (const StrikeSurface& s : kSurfaces) {
    if (s.id == word) return &s;
  }
  return &kSurfaces[0];
}

std::span<const StrikeRound> strike_rounds() { return kRounds; }

const StrikeRound* strike_round(std::string_view id) {
  for (const StrikeRound& r : kRounds) {
    if (r.id == id) return &r;
  }
  return nullptr;
}

bool strike_blast(const Blast& blast, Strike& s) {
  Scorch mark;
  if (!scorch_of(blast, mark)) return false;
  for (int k = 0; k < 3; ++k) {
    s.at[k] = mark.at[k];
    s.normal[k] = mark.normal[k];
    s.dir[k] = -mark.normal[k];
  }
  s.round = strike_round("round.blast");
  s.scale = static_cast<float>(mark.size_m / kBlastMarkM);
  s.born_s = mark.born_s;
  s.seed = blast.seed;
  return true;
}

GpuStrike strike_record(const Strike& s, double epoch) {
  const StrikeSurface& f = s.surface ? *s.surface : kSurfaces[0];
  const StrikeRound& r = s.round ? *s.round : kRounds[2];
  GpuStrike g{};
  for (int k = 0; k < 3; ++k) {
    g.at[k] = static_cast<float>(s.at[k]);
    g.normal[k] = static_cast<float>(s.normal[k]);
    g.dir[k] = static_cast<float>(s.dir[k]);
    g.wall[k] = s.wall[k];
    g.light[k] = s.light[k];
    g.glow[k] = r.glow[k] * r.glow_keys;
  }
  g.born = static_cast<float>(s.born_s - epoch);
  g.seed = s.seed;
  const bool molten = r.melt > 0.5f;
  g.kind = static_cast<uint32_t>(f.how) | (s.wet ? kStrikeWet : 0u) | (molten ? kStrikeMolten : 0u);
  // A blast blackens less under water, which is there before its soot.
  const float soot = std::clamp(r.soot * (s.wet ? 0.35f : 1.0f), 0.0f, 1.0f);
  g.kind |= static_cast<uint32_t>(std::lround(soot * 255)) << kStrikeSootAt;
  // No two alike: a fifth either way.
  const float size = (0.82f + 0.36f * dealt(s.seed, 0x51u)) * s.scale;
  g.radius = r.crater_m *
             (molten       ? 1.0f
              : r.soot > 0 ? std::max(f.crater, 0.85f)
                           : f.crater) *
             size;
  g.depth = r.depth_m * (molten ? 1.0f : f.depth) * size;
  g.fresh = f.fresh;
  g.floor_y = static_cast<float>(std::max(s.floor_y, -1e6));
  const float square = std::clamp(-dot3(s.dir, s.normal), 0.05f, 1.0f);
  g.furrow = molten ? std::min(1.0f / square, 1.6f)
                    : std::min(1.0f / square, f.how == B::crumble ? 1.5f : 1.8f);
  if (f.how == B::splinter && !molten) g.furrow = 1;  // it tears along the grain, however it came
  const bool stays = r.nail_m > 0 && square > kGlances && dealt(s.seed, 0x9du) < f.sticks;
  g.nail_m = stays ? r.nail_m * (0.7f + 0.6f * dealt(s.seed, 0xa3u)) : 0.0f;
  // Loose ground stops a round softly: nothing there gets hot.
  // Nor does a blast's moment of fire heat anything but thin metal.
  const bool cold = s.wet || (!molten && f.how == B::crumble) || (r.soot > 0 && f.how != B::dent);
  g.heat_k = cold ? 0.0f : r.heat_k;
  g.heat_s = r.heat_s;
  g.chips = std::min(f.chips * r.throws, static_cast<float>(kStrikeChips));
  g.sparks = s.wet ? 0.0f : std::min(f.sparks * r.hard * r.throws, float{kStrikeSparks});
  g.powder = f.powder * std::min(r.throws, 1.0f);
  g.speed = r.speed * f.speed;
  g.chip_m = 1.5f * f.chip_m * std::sqrt(std::min(r.throws, 3.0f) * s.scale);
  g.over = kPieceLife;
  // The light's way: the one known, else from above and off the face.
  double to[3] = {s.toward[0], s.toward[1], s.toward[2]};
  double l = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
  g.share = static_cast<float>(std::clamp(l, 0.35, 0.85));
  if (l < 1e-3) {
    const double lies = std::abs(s.normal[1]);
    to[0] = 0.18 * (1 - lies) + 0.75 * lies + 0.45 * s.normal[0];
    to[1] = 1 - 0.75 * lies + 0.45 * s.normal[1];
    to[2] = 0.11 * (1 - lies) + 0.5 * lies + 0.45 * s.normal[2];
    l = std::sqrt(to[0] * to[0] + to[1] * to[1] + to[2] * to[2]);
    g.share = 0.5f;
  }
  for (int k = 0; k < 3; ++k) g.to[k] = static_cast<float>(to[k] / l);
  if (r.cut_m > 0) blade_record(f, r, s, g);
  g.reach = g.speed * 1.2f;
  return g;
}

namespace {

// Whether the ball of `r` m about the record's place can be on the screen; `at` from the eye.
bool ball_in_view(const CameraMatrices& m, const float at[3], float r) {
  for (const float(&p)[4] : m.planes)
    if (p[0] * at[0] + p[1] * at[1] + p[2] * at[2] + p[3] < -r) return false;
  return true;
}

void from_eye(const GpuStrike& g, const double eye[3], float at[3]) {
  for (int k = 0; k < 3; ++k) at[k] = static_cast<float>(g.at[k] - eye[k]);
}

}  // namespace

bool strike_same_cut(const GpuStrike& mark, const GpuStrike& now) {
  constexpr uint32_t kSame = kStrikeCut | 15u;
  if ((mark.kind & kStrikeCutHeld) != 0 || (mark.kind & kSame) != (now.kind & kSame)) return false;
  float d[3], up = 0, along = 0, far2 = 0, face = 0, way = 0;
  for (int k = 0; k < 3; ++k) {
    d[k] = now.at[k] - mark.at[k];
    up += d[k] * mark.normal[k];
    along += d[k] * mark.dir[k];
    far2 += d[k] * d[k];
    face += now.normal[k] * mark.normal[k];
    way += now.dir[k] * mark.dir[k];
  }
  const float aside2 = far2 - up * up - along * along;
  return face > 0.95f && way > 0.9f && std::abs(up) < kCutAside &&
         std::abs(along) < kCutAlong * mark.radius * mark.furrow && aside2 < kCutAside * kCutAside;
}

bool strike_in_view(const GpuStrike& g, const CameraMatrices& m, const double eye[3], float pixel) {
  if ((g.kind & kStrikeCutHeld) != 0) return false;
  float at[3];
  from_eye(g, eye, at);
  if (at[0] * g.normal[0] + at[1] * g.normal[1] + at[2] * g.normal[2] > 0) return false;
  const float dist = std::sqrt(at[0] * at[0] + at[1] * at[1] + at[2] * at[2]);
  if (g.radius * g.furrow < dist * pixel * 0.7f) return false;
  // vs_mark's box, by its half diagonal.
  const bool blast = ((g.kind >> kStrikeSootAt) & 255u) != 0;
  const float wide = g.radius * (blast ? kStrikeBlastApron : kStrikeApron);
  const float thick = std::max(g.radius * 0.6f, 0.012f + 0.002f * dist);
  return ball_in_view(m, at, std::sqrt(wide * wide * (g.furrow * g.furrow + 1) + thick * thick));
}

bool strike_nail_in_view(const GpuStrike& g, const CameraMatrices& m, const double eye[3]) {
  if (g.nail_m <= 0) return false;
  float at[3];
  from_eye(g, eye, at);
  return ball_in_view(m, at, 2 * g.nail_m);
}

void strike_lamps(Strike& s, std::span<const LocalLight> lamps, double white_lux, double t_s) {
  const double white = std::max(white_lux, 1e-6);
  double way[3] = {0, 0, 0}, all = 0;
  // What is on it already comes from above, or the way it says.
  for (const float c : s.light) all += c / 3;
  const double known = std::abs(s.toward[0]) + std::abs(s.toward[1]) + std::abs(s.toward[2]);
  for (int k = 0; k < 3; ++k) {
    way[k] = known > 0 ? s.toward[k] * all : (k == 1 ? 0.4 : 0.0) * all + 0.1 * all * s.normal[k];
  }
  for (const LocalLight& l : lamps) {
    double to[3], d2 = 0;
    for (int k = 0; k < 3; ++k) {
      to[k] = l.position[k] - s.at[k];
      d2 += to[k] * to[k];
    }
    if (d2 > double{l.range_m} * l.range_m) continue;
    const double d = std::sqrt(std::max(d2, 1e-8));
    double face = 0;
    for (int k = 0; k < 3; ++k) face += to[k] / d * s.normal[k];
    if (face <= 0) continue;
    const double w = std::max(1 - d2 * d2 / std::pow(double{l.range_m}, 4), 0.0);
    const double e = l.candela * flicker_level(l, t_s) * w * w * face /
                     (d2 + double{l.radius_m} * l.radius_m) / white;
    for (int k = 0; k < 3; ++k) {
      s.light[k] += static_cast<float>(e * l.colour[k]);
      way[k] += e * to[k] / d;
    }
    all += e;
  }
  for (int k = 0; k < 3; ++k) s.toward[k] = static_cast<float>(way[k] / std::max(all, 1e-9));
}

bool strike_flight(const float p0[3], const float v[3], float age, float gravity, float floor_y,
                   float bounce, float p[3]) {
  float at[3] = {p0[0], p0[1], p0[2]};
  float go[3] = {v[0], v[1], v[2]};
  float left = age;
  for (int hop = 0; hop < 3; ++hop) {
    const float h = std::max(at[1] - floor_y, 0.0f);
    const float land = (go[1] + std::sqrt(go[1] * go[1] + 2 * gravity * h)) / gravity;
    if (left < land) {
      for (int k = 0; k < 3; ++k) p[k] = at[k] + go[k] * left;
      p[1] -= 0.5f * gravity * left * left;
      return true;
    }
    at[0] += go[0] * land;
    at[2] += go[2] * land;
    at[1] = floor_y;
    go[1] = (gravity * land - go[1]) * bounce;
    go[0] *= 0.55f;
    go[2] *= 0.55f;
    left -= land;
  }
  for (int k = 0; k < 3; ++k) p[k] = at[k];
  return false;
}

}  // namespace ge::render
