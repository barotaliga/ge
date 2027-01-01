// A figure's light: shadow rays from three heights to each lamp that could matter, a round of rays
// for the rest, each reading the wall it meets.
//
// ge:summary Defines light_body (lamps by shadow rays, the room by a round of rays) and carry_body
// ge:keywords relight light_body carry_body shadow-ray fibonacci-sphere ambient-cube gain
// ge:skill render
// ge:test tests/relight_field_test.cpp
#include "relight/body.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "relight/lattice.hpp"
#include "relight/sky_seen.hpp"

namespace ge::relight {

namespace {

struct Reach {
  uint16_t lamp;
  double worth;
  double beside;  // what it gives a place beside the figure: no more than `worth`
};

// A golden angle on, 2.39996323 rad: each ray of a round from the one before.
constexpr double kGoldenCos = -0.7373688780783197, kGoldenSin = 0.6754902942615238;

constexpr double kLittle = 0.08;    // of a figure's light: too little to look for
constexpr double kBeside = 2.5;     // half heights from a lamp: no nearer than this is beside it
constexpr int kMovers = 2;          // guests that are named before a still lamp is
constexpr double kSeen = 0.1;       // of its strongest lamp: a guest as strong as this is one
constexpr double kFar = 0.5;        // m: gone farther than this since the last time, all is new
constexpr double kStep = 0.05;      // m: gone less than this, a part of what it knows still holds
constexpr uint32_t kLong = 96;      // times asked: a part older than this is looked at again
constexpr size_t kRoomGuests = 15;  // guests a figure can see at once

double most(const double c[3]) { return std::max(c[0], std::max(c[1], c[2])); }

// Whether the way from `p` to the lamp is clear of the world (a window of sky blocks nothing;
// `sky`: the world has one).
bool clear(const bake::Scene& scene, const bake::Bvh& tree, bool sky, const double p[3],
           const bake::Light& l) {
  bake::Ray ray;
  const bool sun = l.kind == bake::LightKind::sun;
  for (int k = 0; k < 3; k++) {
    ray.o[k] = static_cast<float>(p[k]);
    ray.d[k] = static_cast<float>(sun ? -l.dir[k] : l.pos[k] - p[k]);
  }
  ray.t_min = 0;
  ray.t_max = sun ? 1e6f : 0.98f;
  if (!sky) return !bake::occluded(tree, ray);
  const bake::Hit hit = bake::closest_hit(tree, ray);
  return !hit.hit() || scene.materials[scene.tri_material[hit.tri]].sky;
}

// Everything a figure's light is worked out from.
struct Asked {
  const Field& field;
  const bake::Scene& scene;
  const bake::Bvh& tree;
  const double* centre;
  double half;
  std::span<const float> levels;
  std::span<const bake::Light> guests;
  const BodySpec& spec;
  bool sky;  // the scene has faces of sky: with none, the open past it is sky
};

// Lamp `i` as it shines, or guest `i` past the still ones.
bake::Light lamp_of(const Asked& a, uint32_t i) {
  const size_t still = a.scene.lights.size();
  return i < still ? field_lamp(a.field, a.scene.lights, i) : a.guests[i - still];
}

double level_of(const Asked& a, uint32_t i) {
  return i < a.scene.lights.size() && i < a.levels.size() ? double{a.levels[i]} : 1.0;
}

double distance2(const Asked& a, const bake::Light& l) {
  double d2 = 0;
  for (int k = 0; k < 3; k++) d2 += (l.pos[k] - a.centre[k]) * (l.pos[k] - a.centre[k]);
  return d2;
}

// What it gives the figure's middle, or a place `least` from it when the figure is nearer.
double worth_of(const Asked& a, const bake::Light& l, double level, double least = 0) {
  const bool sun = l.kind == bake::LightKind::sun;
  const double fall = sun ? 1.0 : lamp_fall(l, std::max(std::sqrt(distance2(a, l)), least));
  return most(l.colour) * level * fall;
}

// The lamps first .. last - 1 it sees, the strongest first, as many as `seen` has room for.
size_t lamps_seen(const Asked& a, uint32_t first, uint32_t last, std::span<BodySeen> seen) {
  std::array<Reach, 24> near{};
  size_t count = 0;
  const auto still = static_cast<uint32_t>(a.scene.lights.size());
  const std::vector<LearntLamp>& learnt = a.field.learnt.lamps;
  for (uint32_t i = first; i < last; i++) {
    const bake::Light& made = i < still ? a.scene.lights[i] : a.guests[i - still];
    const double reach = i < still && i < learnt.size() ? learnt[i].reach : made.reach;
    if (made.kind != bake::LightKind::sun && reach > 0 && distance2(a, made) >= reach * reach)
      continue;
    const bake::Light l = lamp_of(a, i);
    const double worth = worth_of(a, l, level_of(a, i));
    if (worth < a.spec.faint) continue;
    // Kept in order, the strongest first.
    size_t at = count < near.size() ? count++ : near.size();
    if (at == near.size()) {
      if (near[at - 1].worth >= worth) continue;
      at--;
    }
    for (; at > 0 && near[at - 1].worth < worth; at--) near[at] = near[at - 1];
    near[at] = {static_cast<uint16_t>(i), worth, worth_of(a, l, level_of(a, i), kBeside * a.half)};
  }
  size_t found = 0;
  double got = 0;
  for (size_t i = 0; i < count && found < seen.size(); i++) {
    // All that is left together is too little to see beside what it has: on the floor round it, or
    // the flash at a gun's muzzle would put out every blast, and the shadow it throws.
    if (near[i].worth * static_cast<double>(count - i) < kLittle * got) break;
    const bake::Light l = lamp_of(a, near[i].lamp);
    BodySeen& s = seen[found];
    s = {near[i].lamp, {0, 0, 0}};
    // One of many is asked for at the middle alone.
    const bool named = found < size_t{kBodyLamps};
    int open = 0;
    for (int h = named ? -1 : 0; h <= (named ? 1 : 0); h++) {
      const double p[3] = {a.centre[0], a.centre[1] + a.half * 0.7 * h, a.centre[2]};
      if (!clear(a.scene, a.tree, a.sky, p, l)) continue;
      s.seen[h + 1] = 1;
      open++;
    }
    if (open == 0) continue;
    if (!named) s.seen[0] = s.seen[2] = 1;
    got += near[i].beside * (named ? open / 3.0 : 1.0);
    found++;
  }
  return found;
}

// What another sky than the field's own adds to the light tile `t` gives back: what its corners see
// of each piece, by how much that has changed.
void sky_change(const Asked& a, const bake::SkyDome& now, uint32_t t, float shown[3]) {
  if (!a.field.dome) return;
  const bake::SkyDome& built = *a.field.dome;
  const Tile& tile = a.field.tiles[t];
  double more[3] = {0, 0, 0};
  sky_seen(a.field, t, [&](size_t piece, double share) {
    for (size_t k = 0; k < 3; k++) more[k] += share * (now.light[piece][k] - built.light[piece][k]);
  });
  for (int k = 0; k < 3; k++)
    shown[k] = std::max(shown[k] + static_cast<float>(more[k] * double{tile.albedo[k]}), 0.0f);
}

// The room's light on the six ways by rays `part`, `part` + `parts`, ... of the round.
void room_light(const Asked& a, int part, int parts, float cube[6][3]) {
  std::fill_n(&cube[0][0], 18, 0.0f);
  const bake::SkyDome* dome =
      a.spec.sky != nullptr ? a.spec.sky : (a.scene.dome ? &*a.scene.dome : nullptr);
  const bool other_sky =
      dome != nullptr && a.field.dome.has_value() && dome->light != a.field.dome->light;
  const int rays = std::max(dome != nullptr ? a.spec.sky_rays : a.spec.rays, 1);
  const double each = 4.0 / rays;
  double cos_a = 1, sin_a = 0;
  for (int r = 0; r < rays; r++) {
    const double c = cos_a, s = sin_a;
    cos_a = c * kGoldenCos - s * kGoldenSin;
    sin_a = s * kGoldenCos + c * kGoldenSin;
    if (r % parts != part) continue;
    const double y = 1 - (2.0 * r + 1) / rays, ring = std::sqrt(1 - y * y);
    const double way[3] = {ring * c, y, ring * s};
    bake::Ray ray;
    for (int k = 0; k < 3; k++) {
      ray.o[k] = static_cast<float>(a.centre[k]);
      ray.d[k] = static_cast<float>(way[k]);
    }
    ray.t_min = 0;
    const bake::Hit hit = bake::closest_hit(a.tree, ray);
    if (!hit.hit() && (a.sky || dome == nullptr)) continue;
    float shown[3] = {0, 0, 0};
    const bake::Material open{{0, 0, 0}, {0, 0, 0}, true};
    const bake::Material& m = hit.hit() ? a.scene.materials[a.scene.tri_material[hit.tri]] : open;
    double p[3];
    for (int k = 0; k < 3; k++) p[k] = a.centre[k] + way[k] * double{hit.t};
    if (m.sky && dome != nullptr) {
      std::copy_n(dome->light[static_cast<size_t>(bake::dome_piece(way))].data(), 3, shown);
    } else if (m.sky) {
      for (size_t k = 0; k < 3; k++)
        shown[k] = a.field.learnt.lamps.empty() ? a.scene.sky[k]
                                                : static_cast<float>(a.field.learnt.sky[k]);
    } else if (a.field.tri_sheet[hit.tri] != kNone) {
      double on[2];
      const uint32_t t = tile_under(a.field, a.field.tri_sheet[hit.tri], p, on);
      if (t != kNone) given_back(a.field, a.scene, t, a.levels, shown);
      if (t != kNone && other_sky) sky_change(a, *dome, t, shown);
    }
    for (int k = 0; k < 3; k++) shown[k] += m.emit[k];
    for (int f = 0; f < 6; f++) {
      const double facing = way[f / 2] * ((f & 1) != 0 ? -1 : 1);
      if (facing <= 0) continue;
      for (int k = 0; k < 3; k++) cube[f][k] += static_cast<float>(shown[k] * facing * each);
    }
  }
}

// A lamp that is not one of the four, put in the six ways.
void add_to_ways(const Asked& a, const BodySeen& s, double gain, float cube[6][3]) {
  const bake::Light l = lamp_of(a, s.lamp);
  double to[3], dist = 0;
  for (int k = 0; k < 3; k++) {
    to[k] = l.kind == bake::LightKind::sun ? -l.dir[k] : l.pos[k] - a.centre[k];
    dist += to[k] * to[k];
  }
  dist = std::sqrt(std::max(dist, 1e-9));
  const double share = (double{s.seen[0]} + s.seen[1] + s.seen[2]) / 3;
  const double e = worth_of(a, l, level_of(a, s.lamp)) / std::max(most(l.colour), 1e-9) * share *
                   (s.lamp < a.scene.lights.size() ? gain : 1.0);
  for (int f = 0; f < 6; f++) {
    const double facing = lamp_turn(l, to[f / 2] * ((f & 1) != 0 ? -1 : 1), dist);
    if (facing <= 0) continue;
    for (int k = 0; k < 3; k++) cube[f][k] += static_cast<float>(l.colour[k] * e * facing);
  }
}

}  // namespace

double gain_under(const Field& field, const bake::Bvh& tree, const double p[3]) {
  bake::Ray ray;
  for (int k = 0; k < 3; k++) ray.o[k] = static_cast<float>(p[k]);
  ray.d[0] = ray.d[2] = 0;
  ray.d[1] = -1;
  ray.t_max = 64;
  const bake::Hit hit = bake::closest_hit(tree, ray);
  if (!hit.hit() || field.tri_sheet[hit.tri] == kNone) return 1;
  const double at[3] = {p[0], p[1] - double{hit.t}, p[2]};
  double on[2];
  const uint32_t t = tile_under(field, field.tri_sheet[hit.tri], at, on);
  if (t == kNone) return 1;
  const float* g = field.tiles[t].gain;
  const double x = on[0] / kCells, y = on[1] / kCells;
  return (g[0] * (1 - x) + g[1] * x) * (1 - y) + (g[2] * (1 - x) + g[3] * x) * y;
}

// A round of rays asks for no finer light than a tile's mean, and it is what the live bounce sends
// on.
void given_back(const Field& field, const bake::Scene& scene, uint32_t t,
                std::span<const float> levels, float out[3]) {
  const Tile& tile = field.tiles[t];
  constexpr size_t kPointsAll = size_t{kRestPoints} * kRestPoints;
  const float* rest = &field.rest[(t * kPointsAll + kPointsAll / 2) * 3];
  double sum[3] = {0, 0, 0};
  for (int s = 0; s < tile.named; s++) {
    const size_t lamp = tile.lamps[s];
    const bake::Light l = field_lamp(field, scene.lights, lamp);
    const double level = lamp < levels.size() ? double{levels[lamp]} : 1.0;
    for (int k = 0; k < 3; k++) sum[k] += l.colour[k] * level * double{tile.share[s]};
  }
  const double gain = 0.25 * (double{tile.gain[0]} + tile.gain[1] + tile.gain[2] + tile.gain[3]);
  for (int k = 0; k < 3; k++)
    out[k] = static_cast<float>(sum[k] * gain + double{rest[k]}) * tile.albedo[k];
}

BodyLight light_body(const Field& field, const bake::Scene& scene, const bake::Bvh& tree,
                     const double centre[3], double half, std::span<const float> levels,
                     std::span<const bake::Light> guests, const BodySpec& spec,
                     BodyMemory* memory) {
  BodyMemory none;
  BodyMemory& m = memory != nullptr ? *memory : none;
  const bool sky = std::any_of(scene.materials.begin(), scene.materials.end(),
                               [](const bake::Material& x) { return x.sky; });
  const Asked a{field, scene, tree, centre, half, levels, guests, spec, sky};
  const auto still = static_cast<uint32_t>(scene.lights.size());
  auto gone2 = [&](const double from[3]) {
    double sum = 0;
    for (int k = 0; k < 3; k++) sum += (centre[k] - from[k]) * (centre[k] - from[k]);
    return sum;
  };
  const bool afresh = m.turn == 0 || gone2(m.at) > kFar * kFar;
  // Figures that came at once don't all look for their lamps in the same frame.
  if (afresh) m.turn = static_cast<uint32_t>(std::fabs(centre[0] * 7 + centre[2] * 13)) % 1024 + 1;
  // One part of what it knows a call, and that only when it has moved since or has long not looked.
  for (uint32_t part = 0; part < uint32_t{BodyMemory::kParts}; part++) {
    BodyMemory::Part& of = m.part[part];
    const bool due = m.turn % uint32_t{BodyMemory::kParts} == part &&
                     (gone2(of.at) > kStep * kStep || m.turn - of.turn >= kLong);
    if (!afresh && !due) continue;
    of.turn = m.turn;
    std::copy_n(centre, 3, of.at);
    room_light(a, static_cast<int>(part), BodyMemory::kParts, of.room);
    if (part != 0) continue;
    m.lamps = static_cast<uint32_t>(lamps_seen(a, 0, still, m.lamp));
    m.gain = static_cast<float>(gain_under(field, tree, centre));
  }
  std::copy_n(centre, 3, m.at);
  m.turn = std::max(m.turn + 1, 1u);

  BodyLight out;
  out.middle = static_cast<float>(centre[1]);
  out.half = static_cast<float>(half);
  out.gain = m.gain;
  for (const BodyMemory::Part& part : m.part)
    for (int f = 0; f < 6; f++)
      for (int k = 0; k < 3; k++) out.cube[f][k] += part.room[f][k];
  // The guests are asked every time, and take their place among the lamps.
  std::array<BodySeen, kRoomGuests> moving{};
  const size_t movers =
      guests.empty() ? 0
                     : lamps_seen(a, still, still + static_cast<uint32_t>(guests.size()), moving);
  auto worth = [&](const BodySeen& s) {
    return worth_of(a, lamp_of(a, s.lamp), level_of(a, s.lamp));
  };
  // Only a lamp that is named throws the figure's shadow: a rocket that goes by has a place,
  // however many torches hang there.
  const double most_worth =
      std::max(m.lamps > 0 ? worth(m.lamp[0]) : 0.0, movers > 0 ? worth(moving[0]) : 0.0);
  size_t kept = 0;
  while (kept < std::min<size_t>(movers, kMovers) && worth(moving[kept]) >= kSeen * most_worth)
    kept++;
  for (size_t i = 0, j = 0, n = 0; i < m.lamps || j < movers;) {
    const bool guest = i >= m.lamps || (j < movers && worth(moving[j]) > worth(m.lamp[i]));
    const BodySeen& s = guest ? moving[j++] : m.lamp[i++];
    const size_t waiting = kept > j ? kept - j : 0;
    if (n + (guest ? 0 : waiting) < size_t{kBodyLamps}) {
      out.lamp[n] = s.lamp;
      std::copy_n(s.seen, 3, out.seen[n]);
      n++;
    } else {
      add_to_ways(a, s, double{m.gain}, out.cube);
    }
  }
  return out;
}

void carry_body(BodyLight& shown, const BodyLight& now, float share) {
  share = std::clamp(share, 0.0f, 1.0f);
  bool met[kBodyLamps] = {false, false, false, false};
  for (int s = 0; s < kBodyLamps; s++) {
    if (shown.lamp[s] == kNoLamp) continue;
    const float* to = nullptr;
    for (int n = 0; n < kBodyLamps; n++) {
      if (now.lamp[n] != shown.lamp[s]) continue;
      met[n] = true;
      to = now.seen[n];
    }
    float left = 0;
    for (int h = 0; h < 3; h++) {
      shown.seen[s][h] += ((to != nullptr ? to[h] : 0.0f) - shown.seen[s][h]) * share;
      left = std::max(left, shown.seen[s][h]);
    }
    if (to == nullptr && left < 0.02f) shown.lamp[s] = kNoLamp;
  }
  for (int n = 0; n < kBodyLamps; n++) {
    if (met[n] || now.lamp[n] == kNoLamp) continue;
    int at = -1;
    for (int s = 0; s < kBodyLamps && at < 0; s++)
      if (shown.lamp[s] == kNoLamp) at = s;
    if (at < 0) continue;  // room comes as an old one fades
    shown.lamp[at] = now.lamp[n];
    for (int h = 0; h < 3; h++) shown.seen[at][h] = now.seen[n][h] * share;
  }
  shown.middle = now.middle;
  shown.half = now.half;
  shown.gain += (now.gain - shown.gain) * share;
  for (int f = 0; f < 6; f++)
    for (int k = 0; k < 3; k++) shown.cube[f][k] += (now.cube[f][k] - shown.cube[f][k]) * share;
}

}  // namespace ge::relight
