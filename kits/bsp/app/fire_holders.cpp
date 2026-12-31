// ge:summary Defines the fires' holders: the map's faces round a flame, the cones they cast through
// ge:keywords fire-holder torch-stick bowl brazier shadow-cone holder_cones find_fire_holders
// ge:skill bsp render
// ge:test tests/bsp_fire_holders_test.cpp
#include "bsp/app/fire_holders.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

#include "bsp/app/bsp_flames.hpp"
#include "prof/zones.hpp"

namespace ge::bsp::app {

namespace {

using Way = std::array<double, 3>;

// The sine of half the widest cone: the shadow of a figure whose round comes nearer to the lamp
// fades (render/relight.cpp's clear_of).
constexpr double kWidest = 1 / 1.27;
// A cone is this much wider than what it holds, radians: the flame strays, a tile has an edge.
constexpr double kSlack = 0.05;
// A cone after the first is worth its tile where it holds this much of what the flame sees.
constexpr double kWorth = 0.01;
// What lies this near the flame is in it and throws nothing, m.
constexpr double kInFlame = 0.05;
// A triangle is looked at as points this near each other, m.
constexpr double kGrain = 0.08;
constexpr int kMostSplit = 12;
// Two faces lie on one plane: how even their ways are, and how far off, m.
constexpr double kEven = 0.999, kOffPlane = 0.02;
// How near its flame's lamp a model's own place is, m.
constexpr double kModelNear = 1.0;

double dot(const Way& a, const Way& b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

// `a` made a unit; false where it has no length.
bool unit(Way& a) {
  const double n = std::sqrt(dot(a, a));
  if (n < 1e-9) return false;
  for (double& c : a) c /= n;
  return true;
}

// A point of a holder as its flame sees it.
struct Seen {
  Way way;
  double far;
};

std::vector<Seen> seen_from(const double lamp[3], std::span<const float> corners) {
  std::vector<Seen> out;
  for (size_t t = 0; t + 8 < corners.size(); t += 9) {
    const float* c = &corners[t];
    double longest = 0;
    for (size_t e = 0; e < 3; ++e) {
      double d2 = 0;
      for (size_t k = 0; k < 3; ++k) {
        const double d = double{c[e * 3 + k]} - c[(e + 1) % 3 * 3 + k];
        d2 += d * d;
      }
      longest = std::max(longest, std::sqrt(d2));
    }
    const int split = std::clamp(static_cast<int>(std::ceil(longest / kGrain)), 1, kMostSplit);
    for (int i = 0; i <= split; ++i)
      for (int j = 0; i + j <= split; ++j) {
        const double a = double(i) / split, b = double(j) / split;
        Seen s{};
        for (size_t k = 0; k < 3; ++k)
          s.way[k] = c[k] + a * (double{c[3 + k]} - c[k]) + b * (double{c[6 + k]} - c[k]) - lamp[k];
        s.far = std::sqrt(dot(s.way, s.way));
        if (s.far > kInFlame && unit(s.way)) out.push_back(s);
      }
  }
  return out;
}

// The cone about `axis` that holds those of `points` no further off it than the widest does, each
// of them marked in `held`.
HolderCone cone_about(const double lamp[3], double stray, const Way& axis,
                      std::span<const Seen> points, std::vector<uint8_t>& held) {
  const double most = std::asin(kWidest);
  double wide = 0, near = std::numeric_limits<double>::max(), far = 0;
  for (size_t i = 0; i < points.size(); ++i) {
    const double off = std::acos(std::clamp(dot(axis, points[i].way), -1.0, 1.0));
    if (off + kSlack > most) continue;
    held[i] = 1;
    wide = std::max(wide, off + kSlack);
    near = std::min(near, points[i].far);
    far = std::max(far, points[i].far);
  }
  // The round's near and far side lie at 1 - s and 1 + s of the way to its middle.
  const double deep = (far - near) / (far + near);
  const double s = std::clamp(std::max(std::sin(wide), deep), 0.05, kWidest);
  // Its far side holds the furthest point still where the stray leaves the round less than `s`.
  const double middle = std::max(far / (1 + s), (far + stray * kWidest) / (1 + kWidest));
  HolderCone cone;
  for (size_t k = 0; k < 3; ++k) cone.centre[k] = static_cast<float>(lamp[k] + axis[k] * middle);
  cone.radius =
      static_cast<float>(std::min(std::max(s * middle, far - middle), (middle - stray) * kWidest));
  return cone;
}

// Of a map's faces, those a flame's holder may be made of.
bool solid_face(const Map& map, uint32_t surface) {
  if (surface >= map.surfaces.size() || model_of(map, surface) != 0) return false;
  const Surface& s = map.surfaces[surface];
  if (s.texture >= map.textures.size()) return false;
  const Texture& t = map.textures[s.texture];
  return !t.sky && !t.portal && !t.fire && !t.flowing && !t.clear && t.liquid == Liquid::none;
}

struct Face {
  uint32_t surface = 0, first = 0, count = 0;  // its indices in the light's scene
  std::array<float, 3> lo{}, hi{};
  Way normal{};
  double at = 0;  // its plane's, along `normal`
  bool flat = false;
};

std::vector<Face> faces_of(const LivingLight& light, const Map& map) {
  const MapScene& w = light.world;
  std::vector<Face> out;
  for (size_t t = 0; t < w.surface.size();) {
    const uint32_t surface = w.surface[t];
    size_t end = t;
    while (end < w.surface.size() && w.surface[end] == surface) ++end;
    if (solid_face(map, surface)) {
      Face f{surface, static_cast<uint32_t>(t * 3), static_cast<uint32_t>((end - t) * 3)};
      f.lo.fill(std::numeric_limits<float>::max());
      f.hi.fill(std::numeric_limits<float>::lowest());
      for (uint32_t i = f.first; i < f.first + f.count; ++i)
        for (size_t k = 0; k < 3; ++k) {
          const float c = w.scene.positions[size_t{w.scene.indices[i]} * 3 + k];
          f.lo[k] = std::min(f.lo[k], c);
          f.hi[k] = std::max(f.hi[k], c);
        }
      f.flat = surface < w.flat.size() && w.flat[surface] != 0;
      if (f.flat) {
        Way n{};  // its triangles' normals together: a sliver among them says little
        for (uint32_t i = f.first; i + 2 < f.first + f.count; i += 3) {
          const float* p[3];
          for (uint32_t c = 0; c < 3; ++c)
            p[c] = &w.scene.positions[size_t{w.scene.indices[i + c]} * 3];
          Way a{}, b{};
          for (size_t k = 0; k < 3; ++k) a[k] = p[1][k] - p[0][k], b[k] = p[2][k] - p[0][k];
          for (size_t k = 0; k < 3; ++k)
            n[k] += a[(k + 1) % 3] * b[(k + 2) % 3] - a[(k + 2) % 3] * b[(k + 1) % 3];
        }
        f.flat = unit(n);
        f.normal = n;
        const float* p = &w.scene.positions[size_t{w.scene.indices[f.first]} * 3];
        f.at = n[0] * p[0] + n[1] * p[1] + n[2] * p[2];
      }
      out.push_back(f);
    }
    t = end;
  }
  return out;
}

// Whether the whole of `f` lies round a flame at `lamp`.
bool round_flame(const Face& f, const double lamp[3]) {
  for (size_t k = 0; k < 3; ++k) {
    const double less = k == 1 ? kHolderBelow : kHolderSide, more = k != 1   ? kHolderSide
                                                                    : f.flat ? kHolderAbove
                                                                             : kCageAbove;
    if (f.lo[k] < lamp[k] - less || f.hi[k] > lamp[k] + more) return false;
  }
  return true;
}

bool beside(const Face& f, const double lamp[3], double reach) {
  for (size_t k = 0; k < 3; ++k)
    if (f.lo[k] > lamp[k] + reach || f.hi[k] < lamp[k] - reach) return false;
  return true;
}

// A piece of the wall or the floor: it goes on past the flame in another face of its plane.
bool of_a_wall(const Face& f, std::span<const Face* const> larger) {
  return f.flat && std::any_of(larger.begin(), larger.end(), [&](const Face* o) {
           return o->flat && dot(o->normal, f.normal) > kEven &&
                  std::fabs(o->at - f.at) < kOffPlane;
         });
}

// The middle of the gas lamp `lamp` burns in, m.
std::array<double, 3> gas_of(const BspLiving& living, size_t lamp) {
  const double* at = living.light->world.scene.lights[lamp].pos;
  std::array<double, 3> out = {at[0], at[1], at[2]};
  if (lamp < living.stand.size())
    for (size_t k = 0; k < 3; ++k) out[k] += double{living.stand[lamp][k]};
  return out;
}

double stray_of(const BspLiving& living, const Scene& scene, uint32_t lamp) {
  if (lamp >= living.fires.size() || living.fires[lamp] < 0) return 0;
  return kFireSway * fire_height(scene.lights[size_t(living.fires[lamp])]) * kUnitM;
}

void add_holder(FireHolders& h, const BspLiving& living, const Scene& scene, uint32_t lamp,
                std::span<const float> corners) {
  const auto first = static_cast<uint32_t>(h.corners.size() / 3);
  const size_t had = h.cones.size();
  holder_cones(lamp, gas_of(living, lamp).data(), stray_of(living, scene, lamp), corners, first,
               h.cones);
  if (h.cones.size() > had) h.corners.insert(h.corners.end(), corners.begin(), corners.end());
}

}  // namespace

void holder_cones(uint32_t number, const double lamp[3], double stray,
                  std::span<const float> corners, uint32_t first, std::vector<HolderCone>& out) {
  const std::vector<Seen> points = seen_from(lamp, corners);
  std::vector<uint8_t> held(points.size(), 0);
  const double most = std::asin(kWidest);
  for (size_t made = 0; made < kHolderCones; ++made) {
    // Down the middle of what is left; and where that is all round, about the one furthest under.
    Way axis{};
    const Seen* low = nullptr;
    for (size_t i = 0; i < points.size(); ++i) {
      if (held[i] != 0) continue;
      for (size_t k = 0; k < 3; ++k) axis[k] += points[i].way[k];
      if (low == nullptr || points[i].way[1] < low->way[1]) low = &points[i];
    }
    if (low == nullptr) return;
    double off = 4;
    const bool any = unit(axis);
    if (any)
      for (size_t i = 0; i < points.size(); ++i)
        if (held[i] == 0)
          off = std::min(off, std::acos(std::clamp(dot(axis, points[i].way), -1.0, 1.0)));
    if (!any || off > 0.5 * most) {
      axis = {};
      for (size_t i = 0; i < points.size(); ++i)
        if (held[i] == 0 && dot(points[i].way, low->way) > std::cos(0.8 * most))
          for (size_t k = 0; k < 3; ++k) axis[k] += points[i].way[k];
      if (!unit(axis)) axis = low->way;
    }
    const auto before = std::count(held.begin(), held.end(), uint8_t{1});
    HolderCone cone = cone_about(lamp, stray, axis, points, held);
    if (cone.radius <= 0) return;
    const auto more = std::count(held.begin(), held.end(), uint8_t{1}) - before;
    if (made > 0 && double(more) < kWorth * double(points.size())) continue;
    cone.lamp = number;
    cone.first = first;
    cone.count = static_cast<uint32_t>(corners.size() / 3);
    out.push_back(cone);
  }
}

void find_fire_holders(FireHolders& h, const BspLiving& living, const Scene& scene) {
  if (h.of == living.light && h.stand == living.stand) return;
  GE_ZONE("living.holders");
  h = {};
  h.of = living.light;
  h.stand = living.stand;
  if (!h.of) return;
  const MapScene& w = h.of->world;
  h.model.assign(living.fires.size(), 0);
  if (std::none_of(living.fires.begin(), living.fires.end(), [](int32_t f) { return f >= 0; }))
    return;
  const std::vector<Face> faces = faces_of(*h.of, scene.map);
  std::vector<const Face*> small, larger;
  std::vector<float> corners;
  for (uint32_t lamp = 0; lamp < living.fires.size() && lamp < w.scene.lights.size(); ++lamp) {
    if (living.fires[lamp] < 0) continue;
    const std::array<double, 3> gas = gas_of(living, lamp);
    const double* at = gas.data();
    small.clear();
    larger.clear();
    for (const Face& f : faces) {
      if (!beside(f, at, kHolderBelow + 0.5)) continue;
      (round_flame(f, at) ? small : larger).push_back(&f);
    }
    corners.clear();
    for (const Face* f : small) {
      if (of_a_wall(*f, larger)) continue;
      for (uint32_t i = f->first; i < f->first + f->count; ++i) {
        const float* p = &w.scene.positions[size_t{w.scene.indices[i]} * 3];
        corners.insert(corners.end(), p, p + 3);
      }
    }
    if (!corners.empty()) add_holder(h, living, scene, lamp, corners);
  }
}

int32_t fire_without_model(const FireHolders& h, const BspLiving& living, const double at[3]) {
  if (!living.light) return -1;
  const std::vector<bake::Light>& lamps = living.light->world.scene.lights;
  double best = kModelNear * kModelNear;
  int32_t out = -1;
  for (size_t i = 0; i < living.fires.size() && i < lamps.size(); ++i) {
    if (living.fires[i] < 0) continue;
    double d2 = 0;
    for (size_t k = 0; k < 3; ++k) d2 += (lamps[i].pos[k] - at[k]) * (lamps[i].pos[k] - at[k]);
    if (d2 < best) best = d2, out = static_cast<int32_t>(i);
  }
  return out >= 0 && size_t(out) < h.model.size() && h.model[size_t(out)] == 0 ? out : -1;
}

void hold_fire(FireHolders& h, const BspLiving& living, const Scene& scene, uint32_t lamp,
               std::span<const float> corners) {
  if (lamp >= h.model.size() || !living.light) return;
  h.model[lamp] = 1;
  add_holder(h, living, scene, lamp, corners);
}

void stand_fire_holders(FireHolders& h, const BspLiving& living, const double eye[3],
                        uint32_t number, std::vector<render::RelightFigure>& figures,
                        std::vector<ShadeBody>& bodies, std::vector<float>& casters) {
  if (h.cones.empty() || h.of != living.light) return;
  GE_ZONE("living.holders");
  const auto far2 = [&](uint32_t c) {
    double d2 = 0;
    for (size_t k = 0; k < 3; ++k)
      d2 += (h.cones[c].centre[k] - eye[k]) * (h.cones[c].centre[k] - eye[k]);
    return d2;
  };
  h.near.clear();
  for (uint32_t c = 0; c < h.cones.size(); ++c)
    if (far2(c) < kHolderFar * kHolderFar) h.near.push_back(c);
  const size_t n = std::min(h.near.size(), kHoldersCast);
  std::partial_sort(h.near.begin(), h.near.begin() + std::ptrdiff_t(n), h.near.end(),
                    [&](uint32_t a, uint32_t b) { return far2(a) < far2(b); });
  h.lights.assign(n, {});  // whole before a figure points into it
  // A holder's cones are drawn from the same triangles, sent once.
  std::vector<std::array<uint32_t, 2>> sent;
  for (size_t i = 0; i < n; ++i) {
    const HolderCone& c = h.cones[h.near[i]];
    relight::BodyLight& own = h.lights[i];
    own.lamp[0] = static_cast<uint16_t>(c.lamp);
    std::fill(std::begin(own.seen[0]), std::end(own.seen[0]), 1.0f);
    auto at = std::find_if(sent.begin(), sent.end(),
                           [&](const std::array<uint32_t, 2>& s) { return s[0] == c.first; });
    if (at == sent.end()) {
      sent.push_back({c.first, static_cast<uint32_t>(casters.size() / 3)});
      at = sent.end() - 1;
      const auto from = h.corners.begin() + std::ptrdiff_t(size_t{c.first} * 3);
      casters.insert(casters.end(), from, from + std::ptrdiff_t(size_t{c.count} * 3));
    }
    render::RelightFigure f;
    std::copy_n(c.centre, 3, f.centre);
    f.radius = c.radius;
    f.light = &own;
    f.shaded = false;
    bodies.push_back({static_cast<int32_t>(number + figures.size()), (*at)[1], c.count});
    figures.push_back(f);
  }
}

}  // namespace ge::bsp::app
