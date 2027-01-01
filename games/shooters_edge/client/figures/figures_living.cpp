// The guests' seats and the figures' kept light (figures_living.hpp).
//
// ge:summary Defines the figures in the living light: seat_guests, living_figure, living_at
// ge:keywords r_living living-light figures body-light guests seat_guests living_figure pose_box
// ge:keywords living_at point-light smoke-light
// ge:skill shooter bsp
// ge:test tests/shooters_edge_living_test.cpp
#include "shooters_edge/client/figures/figures_living.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "core/quat.hpp"
#include "prof/zones.hpp"
#include "relight/lattice.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;
namespace ba = ge::bsp::app;
namespace rl = ge::relight;

namespace {

// bsp.wgsl's kDlightCoreM and kDlightMatchM.
constexpr double kCoreM = 0.6;
constexpr double kMatchM = 3;
// A light given as a share of what a wall holds (DynamicLight::of_wall, how Quake III Arena's own
// lights are told) is light of its own here: that share of an ordinarily lit wall's, 1.
// It is a wider glow than a flame's, so a wall beside the gun is not burnt out before the floor is
// lit.
constexpr double kPaintedWall = 1, kPaintedCoreM = 1.2;
// A game's light is told in the display's values and was multiplied into the picture there, where
// a weak channel counts for less than it does as light: its colour's power as light (2.4 on a black
// wall, less on one that is lit; a pure orange turned a brown floor pink).
constexpr double kShownPower = 2;
// No flame is pure: its weakest channel is at least this share of its middle one squared (a yellow
// one's a third of its red, a deep orange one's little), and a yellow one's green at most this
// share of its red (an even yellow turned a violet wall olive).
constexpr double kLeastOfMiddle = 0.5, kFlameGreen = 0.8;
// The most a coloured light is raised to look as bright as a grey of its brightest channel
// (bsp.wgsl's kColourLift).
constexpr double kColourLift = 1.8;
// A moving light's own size, m: a rocket's flame, a muzzle's.
constexpr double kGuestRadiusM = 0.08;
// An aimed lamp's: its glass, and how near it stops growing brighter (a wall at his chest is not
// burnt out).
constexpr double kAimedRadiusM = 0.03, kAimedCoreM = 3.5;
// Two frames' lights this near each other are one light moving, m.
constexpr double kSameLightM = 2.5;
// A light that had a seat the frame before keeps it against one up to this many times its worth:
// in a fight with more lights than seats none blinks in and out as they trade places.
constexpr double kSeatHeld = 1.35;
// Moved this far since (m), it was carried there (a teleporter, a new life): the new place's light
// at once, for the lamps of the old one fading out would leave no room for those it stands by.
constexpr double kCarriedOffM = 3;
// Out of sight this long (s), what a figure knows of its light is looked at again, a part a frame.
constexpr double kLongUnseenS = 1;
constexpr double kOffFaceM = 0.06;   // how far off a face its light is asked for, m
constexpr double kPieceHalfM = 0.2;  // half the height of what is lit at a place of its own, m
constexpr double kHeldHalfM = 0.15;  // half a held weapon's height, m
constexpr double kSunM = 1000;       // how far off a held weapon has the sun stand, m
// A thing this small this near a guest carries it (a rocket, a fireball): not lit by it, no shadow.
constexpr float kCarrierM = 0.45f, kCarriedM = 0.25f;
constexpr size_t kMostKept = 1024;
constexpr uint32_t kLongAgo = 1u << 16;  // turns: any part of a BodyMemory this old is due

// relight.wgsl's kRelightDusk, and the share of a lamp's light a round thing takes over the side it
// lights.
constexpr double kDusk = 0.06, kRoundShare = 0.5;

// The most a figure's own lamps are raised by to reach its least light; past it the light would be
// that of a lamp that hardly reaches it.
constexpr double kMostLift = 4;

// What a frame's vertices take up round the model's own origin.
struct Extent {
  std::array<float, 3> middle = {0, 0, 0}, half = {0, 0, 0};
};

Extent extent_of(std::span<const float> xyz) {
  Extent e;
  if (xyz.size() < 3) return e;
  std::array<float, 3> least = {xyz[0], xyz[1], xyz[2]}, most = least;
  for (; xyz.size() >= 3; xyz = xyz.subspan(3)) {
    for (size_t k = 0; k < 3; ++k) {
      least[k] = std::min(least[k], xyz[k]);
      most[k] = std::max(most[k], xyz[k]);
    }
  }
  for (size_t k = 0; k < 3; ++k) {
    e.middle[k] = 0.5f * (least[k] + most[k]);
    e.half[k] = 0.5f * (most[k] - least[k]);
  }
  return e;
}

double brightest(const ge::bake::Light& l) {
  return std::max({l.colour[0], l.colour[1], l.colour[2]});
}

double far2(const double a[3], const double b[3]) {
  double sum = 0;
  for (int k = 0; k < 3; ++k) sum += (a[k] - b[k]) * (a[k] - b[k]);
  return sum;
}

// The share of an aimed lamp that goes the way of `at`, `far` from it; 1 for one that is not.
double cone_share(const ge::bake::Light& l, const double at[3], double far) {
  if (l.kind != ge::bake::LightKind::spot) return 1;
  double c = 0;
  for (int k = 0; k < 3; ++k) c += (at[k] - l.pos[k]) * l.dir[k] / far;
  const double in =
      std::clamp((c - l.cone_cos[1]) / std::max(l.cone_cos[0] - l.cone_cos[1], 1e-6), 0.0, 1.0);
  return in * in * (3 - 2 * in);
}

double luminance(const std::array<double, 3>& c) {
  return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
}

// The colour a game's light has as light (its brightest channel's level kept): a pure one eased
// at the same luminance, and with `as_grey` raised to be seen as bright as its brightest channel.
std::array<double, 3> as_light(const double told[3], bool as_grey) {
  std::array<double, 3> c = {told[0], told[1], told[2]};
  const double top = std::max({c[0], c[1], c[2]});
  if (top <= 0) return {0, 0, 0};
  for (double& v : c) v = std::pow(std::max(v, 0.0) / top, kShownPower);
  const double was = luminance(c);
  if (c[2] < c[1] && c[1] <= c[0]) c[1] = std::min(c[1], kFlameGreen * c[0]);
  const double least = std::min({c[0], c[1], c[2]});
  const double middle = c[0] + c[1] + c[2] - 1 - least;
  for (double& v : c) v = std::max(v, kLeastOfMiddle * middle * middle);
  const double now = luminance(c);
  const double raised = as_grey ? std::clamp(1 / now, 1.0, kColourLift) : was / now;
  for (double& v : c) v *= top * raised;
  return c;
}

// Whether `now` names a light of the moment (`still` and on) that `shown` has no place for. A flash
// is over before a lamp that lit the figure has faded out of its way, so it can't wait for one.
bool meets_moment(const rl::BodyLight& shown, const rl::BodyLight& now, size_t still) {
  return std::any_of(std::begin(now.lamp), std::end(now.lamp), [&](uint16_t l) {
    return l != rl::kNoLamp && l >= still &&
           std::find(std::begin(shown.lamp), std::end(shown.lamp), l) == std::end(shown.lamp);
  });
}

// How a body is looked round: under the sky as it is drawn now.
rl::BodySpec sky_seen(const ba::BspLiving& world) {
  return {.sky = world.sky ? &*world.sky : nullptr};
}

}  // namespace

ge::bake::Light guest_of(const ba::DynamicLight& light, double strength, bool as_grey) {
  ge::bake::Light out;
  const double reach = std::max(light.radius, 1e-3);
  if (light.aimed) {  // a lamp, told as light already
    const double gain = (kMatchM * kMatchM + kAimedCoreM * kAimedCoreM) * light.boost;
    out.kind = ge::bake::LightKind::spot;
    for (size_t k = 0; k < 3; ++k) {
      out.pos[k] = light.pos[k];
      out.dir[k] = light.dir[k];
      out.colour[k] = light.colour[k] * gain;
    }
    std::copy_n(light.cone_cos, 2, out.cone_cos);
    out.radius = kAimedRadiusM;
    out.core = kAimedCoreM;
    out.reach = reach;
    return out;
  }
  const double core = std::max(light.of_wall ? kPaintedCoreM : kCoreM, light.wide_m);
  // As bright as it was painted kMatchM off, or halfway out where it reaches no further than that
  // (matched past its own reach, a power's glow or a bolt's was no light at all).
  const auto matched = [&](double off) {
    return std::max(1 - off / reach, 0.0) * (off * off + core * core);
  };
  const double gain = std::max(matched(kMatchM), matched(std::min(kMatchM, reach / 2))) * strength *
                      light.boost * (light.of_wall ? kPaintedWall : 1);
  const std::array<double, 3> colour = as_light(light.colour, as_grey);
  for (size_t k = 0; k < 3; ++k) {
    out.pos[k] = light.pos[k];
    out.colour[k] = colour[k] * gain;
  }
  out.radius = kGuestRadiusM;
  out.core = core;
  out.reach = reach;
  return out;
}

void seat_guests(GuestSeats& seats, std::span<const ba::DynamicLight> lights, double strength,
                 bool as_grey, const double eye[3]) {
  struct Asked {
    ge::bake::Light light;
    int entity;
    double worth;
  };
  // The seat `a` had the frame before, the nearest of its entity's not `taken`; none:
  // kRelightGuests.
  const auto seat_before = [](const GuestSeats& had, const Asked& a,
                              const std::vector<uint8_t>& taken) {
    size_t at = gr::kRelightGuests;
    double nearest = kSameLightM * kSameLightM;
    for (size_t s = 0; s < had.lights.size(); ++s) {
      if (taken[s] != 0 || brightest(had.lights[s]) <= 0) continue;
      if (a.entity != had.entity[s]) continue;
      if (a.light.kind != had.lights[s].kind) continue;  // his lamp is not his flash
      const double d2 = far2(a.light.pos, had.lights[s].pos);
      if (d2 >= nearest) continue;
      nearest = d2;
      at = s;
    }
    return at;
  };
  std::vector<uint8_t> taken(gr::kRelightGuests, 0);
  const bool crowded = lights.size() > gr::kRelightGuests;
  std::vector<Asked> asked;
  for (const ba::DynamicLight& l : lights) {
    if (l.accent) continue;  // a wall's own glow
    Asked a{guest_of(l, strength, as_grey), l.entity, 0};
    const double off = std::max(std::sqrt(far2(a.light.pos, eye)) - a.light.reach, 0.0);
    a.worth = brightest(a.light) / (1 + off * off);
    if (crowded && seat_before(seats, a, taken) < gr::kRelightGuests) a.worth *= kSeatHeld;
    if (a.worth > 0) asked.push_back(a);
  }
  std::stable_sort(asked.begin(), asked.end(),
                   [](const Asked& a, const Asked& b) { return a.worth > b.worth; });
  if (asked.size() > gr::kRelightGuests) asked.resize(gr::kRelightGuests);

  const GuestSeats before = std::exchange(seats, {});
  ge::bake::Light none;
  none.colour[0] = none.colour[1] = none.colour[2] = 0;
  none.reach = 1e-3;
  std::vector<size_t> seat(asked.size(), gr::kRelightGuests);
  for (size_t i = 0; i < asked.size(); ++i) {
    seat[i] = seat_before(before, asked[i], taken);
    if (seat[i] < gr::kRelightGuests) taken[seat[i]] = 1;
  }
  size_t last = 0;
  for (size_t i = 0; i < asked.size(); ++i) {
    if (seat[i] == gr::kRelightGuests)
      seat[i] = size_t(std::find(taken.begin(), taken.end(), 0) - taken.begin());
    taken[seat[i]] = 1;
    last = std::max(last, seat[i] + 1);
  }
  seats.lights.assign(last, none);
  seats.entity.assign(last, 0);
  for (size_t i = 0; i < asked.size(); ++i) {
    seats.lights[seat[i]] = asked[i].light;
    seats.entity[seat[i]] = asked[i].entity;
  }
}

void begin_living_figures(FiguresLiving& f, const ba::BspLiving* world, double time_s,
                          bool shadows) {
  f.shadows = shadows;
  if (world != f.world) f.kept.clear();  // another map's lamps, or a look that had none
  f.world = world;
  f.time_s = time_s;
  f.figures.clear();
  f.feet.clear();
  ++f.frame;
  if (world == nullptr) {
    f.guests = {};
    return;
  }
  if (f.kept.size() > kMostKept)
    std::erase_if(f.kept, [&](const auto& k) { return k.second.frame + 1 != f.frame; });
}

namespace {

// Whether guest `s` is carried by `entity`, or by the thing of `radius` at `at` (it lights the room
// and not what it is part of).
bool carries(const GuestSeats& guests, size_t s, int entity, double radius, const double at[3]) {
  const double near = kCarriedM + radius;
  return (guests.entity[s] != 0 && guests.entity[s] == entity) ||
         (radius < kCarrierM && far2(guests.lights[s].pos, at) < near * near);
}

// The moment's lights on `b` with nothing in their way (FiguresLiving::shadows off): into the
// light from its six sides, which no shadow falls on.
void add_moment(const FiguresLiving& f, int entity, double radius, const double at[3],
                rl::BodyLight& b) {
  const double bright = std::max(double{f.world->relight.settings.bright}, 1e-9);
  for (size_t s = 0; s < f.guests.lights.size(); ++s) {
    const ge::bake::Light& g = f.guests.lights[s];
    if (brightest(g) <= 0 || carries(f.guests, s, entity, radius, at)) continue;
    const double far = std::sqrt(std::max(far2(g.pos, at), 1e-6));
    if (g.reach > 0 && far > g.reach) continue;
    const double share = rl::lamp_fall(g, far) * cone_share(g, at, far) / bright;
    for (size_t side = 0; side < 6; ++side) {
      const size_t axis = side / 2;
      const double turned = (g.pos[axis] - at[axis]) / far * (side % 2 == 0 ? 1 : -1);
      if (turned <= 0) continue;
      for (size_t c = 0; c < 3; ++c)
        b.cube[side][c] += static_cast<float>(g.colour[c] * share * turned);
    }
  }
}

}  // namespace

int32_t living_figure(FiguresLiving& f, int entity, const float lo[3], const float hi[3],
                      const double* lit_at, float round_m, bool casts, bool shaded) {
  if (f.world == nullptr) return -1;
  FiguresLiving::Kept& k = f.kept[entity];
  if (k.frame == f.frame) return k.figure;
  const size_t first = f.world->figures.size();
  if (first + f.figures.size() >= gr::kRelightBodies) {
    k.frame = f.frame;
    k.figure = -1;
    k.asked_s = -1;
    return -1;
  }
  gr::RelightFigure g;
  double at[3];
  float size2 = 0;
  for (int c = 0; c < 3; ++c) {
    g.centre[c] = 0.5f * (lo[c] + hi[c]);
    at[c] = lit_at != nullptr ? lit_at[c] : g.centre[c];
    size2 += (hi[c] - lo[c]) * (hi[c] - lo[c]);
  }
  const float round = std::max(round_m > 0 ? round_m : 0.5f * std::sqrt(size2), 0.05f);
  g.radius = casts && f.shadows ? round : 0;
  const double half = lit_at != nullptr ? kPieceHalfM : std::max(0.5 * (hi[1] - lo[1]), 0.05);
  const ge::bsp::LivingLight& light = *f.world->light;
  const size_t still = light.world.scene.lights.size();
  // Back in sight where it stood, it still knows its light: a view that jumps to a full room does
  // not look for everybody's at once.
  const bool known = k.asked_s >= 0 && far2(k.at, at) <= kCarriedOffM * kCarriedOffM;
  const bool fresh = !known || k.frame + 1 != f.frame;
  if (!known) {
    k.memory = {};
  } else if (f.time_s - k.asked_s > kLongUnseenS || f.time_s < k.asked_s) {
    for (rl::BodyMemory::Part& part : k.memory.part) part.turn = k.memory.turn - kLongAgo;
  }
  // The guests but his own (a powerup's glow on him): put out before his lamps are chosen, or a
  // glow so near him outshone a blast or a torch and took its shadow of him with it.
  std::array<ge::bake::Light, gr::kRelightGuests> apart;
  const size_t guests = f.shadows ? std::min(f.guests.lights.size(), apart.size()) : 0;
  for (size_t s = 0; s < guests; ++s) {
    apart[s] = f.guests.lights[s];
    if (carries(f.guests, s, entity, g.radius, at)) std::fill_n(apart[s].colour, 3, 0.0);
  }
  {
    // Every frame: the memory has only what is due looked at.
    GE_ZONE("living.body");
    k.now = rl::light_body(light.field, light.world.scene, light.tree, at, half, f.world->levels,
                           std::span<const ge::bake::Light>(apart).first(guests),
                           sky_seen(*f.world), &k.memory);
  }
  std::copy_n(at, 3, k.at);
  k.asked_s = f.time_s;
  if (fresh || meets_moment(k.shown, k.now, still)) k.shown = k.now;
  rl::carry_body(k.shown, k.now, f.world->share);
  k.frame = f.frame;
  k.figure = int32_t(first + f.figures.size());
  g.light = &k.shown;
  k.radius = casts ? round : 0;
  if (!f.shadows) {
    k.lifted = k.shown;
    add_moment(f, entity, k.radius, at, k.lifted);
    g.light = &k.lifted;
  }
  g.shaded = shaded && f.shadows;
  f.figures.push_back(g);
  f.feet.push_back(lo[1]);
  return k.figure;
}

namespace {

// Lamp `s` of those `b`, standing at `at`, is lit by: the way to it and how far (m), and the share
// of its colour it gives a face turned to it there.
ge::bake::Light lamp_at(const ba::BspLiving& world, const rl::BodyLight& b, int s,
                        const double at[3], double way[3], double& far, double& share) {
  const ge::bsp::LivingLight& light = *world.light;
  const ge::bake::Light l = rl::field_lamp(light.field, light.world.scene.lights, b.lamp[s]);
  far = 0;
  for (int k = 0; k < 3; ++k) {
    way[k] = l.kind == ge::bake::LightKind::sun ? -l.dir[k] * kSunM : l.pos[k] - at[k];
    far += way[k] * way[k];
  }
  far = std::sqrt(std::max(far, 1e-6));
  share = (b.seen[s][0] + b.seen[s][1] + b.seen[s][2]) / 3.0 * double{b.gain} *
          double{world.relight.settings.bright};
  if (b.lamp[s] < world.levels.size()) share *= double{world.levels[b.lamp[s]]};
  if (l.kind != ge::bake::LightKind::sun) share *= rl::lamp_fall(l, far);
  share *= cone_share(l, at, far);
  return l;
}

// The eye opens in the dark for what is lit `level` as for the walls (relight.wgsl's relight_eye).
double eye_opens(const ba::BspLiving& world, double level) {
  return 1 + double{world.relight.settings.dark} * kDusk / (kDusk + level);
}

// The light that is shown as `level` once the eye has opened for it.
double before_eye(const ba::BspLiving& world, double level) {
  const double opens = kDusk * (1 + double{world.relight.settings.dark}) - level;
  return 0.5 * (std::sqrt(opens * opens + 4 * level * kDusk) - opens);
}

// What the map's light `b` at `at` gives a face turned to `normal`, or (null) a round thing over
// all its sides, before the eye opens for it: the room's and the lamps', without the moment's
// lights.
std::array<double, 3> light_taken(const ba::BspLiving& world, const rl::BodyLight& b,
                                  const double at[3], const double* normal) {
  std::array<double, 3> sum = {0, 0, 0};
  for (size_t side = 0; side < 6; ++side) {
    const double turned = normal == nullptr ? 0 : normal[side / 2] * (side % 2 == 0 ? 1 : -1);
    const double part = normal == nullptr ? 1.0 / 6 : turned > 0 ? turned * turned : 0;
    for (size_t k = 0; k < 3; ++k)
      sum[k] += part * double{b.cube[side][k]} * double{world.relight.settings.bright};
  }
  for (int s = 0; s < rl::kBodyLamps; ++s) {
    if (b.lamp[s] == rl::kNoLamp || b.lamp[s] >= world.light->world.scene.lights.size()) continue;
    double way[3], far = 0, share = 0;
    const ge::bake::Light l = lamp_at(world, b, s, at, way, far, share);
    double face = kRoundShare;
    if (normal != nullptr)
      face = std::max((way[0] * normal[0] + way[1] * normal[1] + way[2] * normal[2]) / far, 0.0);
    for (size_t k = 0; k < 3; ++k) sum[k] += double{l.colour[k]} * share * face;
  }
  return sum;
}

}  // namespace

void living_at(const ba::BspLiving& world, const double at[3], const double* normal,
               float light[3]) {
  GE_ZONE("living.at");
  const ge::bsp::LivingLight& map = *world.light;
  double from[3] = {at[0], at[1], at[2]};  // off the face, which would shade its own point
  if (normal != nullptr)
    for (int k = 0; k < 3; ++k) from[k] += normal[k] * kOffFaceM;
  // A puff or a mark is no figure: fewer rays round it, and the lamps too far to be told left out.
  rl::BodySpec speck = sky_seen(world);
  speck.rays = speck.sky_rays = 12;
  speck.faint = 0.03;
  const std::array<double, 3> sum =
      light_taken(world,
                  rl::light_body(map.field, map.world.scene, map.tree, from, kOffFaceM / 2,
                                 world.levels, {}, speck),
                  from, normal);
  const double more = eye_opens(world, luminance(sum));
  for (size_t k = 0; k < 3; ++k) light[k] = static_cast<float>(sum[k] * more);
}

double living_seen(const ba::BspLiving& world, const double eye[3], const double dir[3],
                   double far) {
  const ge::bsp::LivingLight& map = *world.light;
  const ge::bake::Scene& scene = map.world.scene;
  ge::bake::Ray ray;
  for (int k = 0; k < 3; ++k) {
    ray.o[k] = static_cast<float>(eye[k]);
    ray.d[k] = static_cast<float>(dir[k]);
  }
  ray.t_min = 0;
  ray.t_max = static_cast<float>(far);
  const ge::bake::Hit hit = ge::bake::closest_hit(map.tree, ray);
  if (!hit.hit()) return 0;
  const ge::bake::Material& m = scene.materials[scene.tri_material[hit.tri]];
  if (m.sky) return luminance({double{scene.sky[0]}, double{scene.sky[1]}, double{scene.sky[2]}});
  std::array<double, 3> shown{};
  if (const uint32_t sheet = map.field.tri_sheet[hit.tri]; sheet != rl::kNone) {
    double p[3], on[2];
    for (int k = 0; k < 3; ++k) p[k] = eye[k] + dir[k] * double{hit.t};
    const uint32_t tile = rl::tile_under(map.field, sheet, p, on);
    float back[3] = {0, 0, 0};
    if (tile != rl::kNone) rl::given_back(map.field, scene, tile, world.levels, back);
    for (size_t k = 0; k < 3; ++k) shown[k] = double{back[k]};
  }
  for (size_t k = 0; k < 3; ++k)
    shown[k] = shown[k] * double{world.relight.settings.bright} + double{m.emit[k]};
  const double level = luminance(shown);
  return level * eye_opens(world, level);
}

void least_living_light(FiguresLiving& f, int entity, const float least[6][3]) {
  const auto it = f.kept.find(entity);
  if (f.world == nullptr || it == f.kept.end()) return;
  FiguresLiving::Kept& k = it->second;
  const size_t first = f.world->figures.size();
  if (k.frame != f.frame || k.figure < 0 || size_t(k.figure) - first >= f.figures.size()) return;
  k.lifted = k.shown;
  std::array<double, 6> shown{}, want{}, has{};
  double all_want = 0, all_has = 0;
  const auto taken = [&](size_t side) {
    double way[3] = {0, 0, 0};
    way[side / 2] = side % 2 == 0 ? 1 : -1;
    return luminance(light_taken(*f.world, k.lifted, k.at, way));
  };
  for (size_t s = 0; s < 6; ++s) {
    shown[s] = luminance({double{least[s][0]}, double{least[s][1]}, double{least[s][2]}});
    want[s] = before_eye(*f.world, shown[s]);
    has[s] = taken(s);
    all_want += want[s];
    all_has += has[s];
  }
  bool raised = all_want > all_has;
  if (raised) {
    const double more = std::min(all_want / std::max(all_has, 1e-9), kMostLift);
    k.lifted.gain = static_cast<float>(k.lifted.gain * more);
    for (size_t s = 0; s < 6; ++s) {
      for (float& c : k.lifted.cube[s]) c = static_cast<float>(c * more);
      has[s] = taken(s);
    }
  }
  // What a side still lacks comes from the room, in the colour the game gives that side.
  const double bright = std::max(double{f.world->relight.settings.bright}, 1e-9);
  for (size_t s = 0; s < 6; ++s) {
    if (want[s] <= has[s]) continue;
    raised = true;
    const double rest = (want[s] - has[s]) / std::max(shown[s], 1e-9) / bright;
    for (size_t c = 0; c < 3; ++c)
      k.lifted.cube[s][c] += static_cast<float>(rest * double{least[s][c]});
  }
  if (!f.shadows) add_moment(f, entity, k.radius, k.at, k.lifted);
  if (raised) f.figures[size_t(k.figure) - first].light = &k.lifted;
}

void guests_on_smoke(const ba::BspLiving& world, std::span<const ge::bake::Light> guests,
                     const double at[3], double ball_m, double own_m, double own_share,
                     float light[3]) {
  const double ball = 0.5 * ball_m;
  for (ge::bake::Light g : guests) {
    if (brightest(g) <= 0) continue;
    const double far = std::sqrt(std::max(far2(g.pos, at), 1e-6));
    const double counts = far < own_m ? own_share : 1;
    if (counts <= 0 || (g.reach > 0 && far > g.reach)) continue;
    if (far > ball) {  // up to its near side: its middle may hang against a wall
      ge::bake::Ray ray;
      for (int k = 0; k < 3; ++k) {
        ray.o[k] = static_cast<float>(g.pos[k]);
        ray.d[k] = static_cast<float>((at[k] - g.pos[k]) / far);
      }
      ray.t_max = static_cast<float>(far - ball);
      if (ge::bake::occluded(world.light->tree, ray)) continue;
    }
    g.core = std::max(g.core, ball);  // a light in it lights all of it, no point of it to white
    const double share = rl::lamp_fall(g, far) * kRoundShare * counts * cone_share(g, at, far);
    for (int k = 0; k < 3; ++k) light[k] += static_cast<float>(g.colour[k] * share);
  }
}

void living_held(FiguresLiving::Kept& kept, const ba::BspLiving& world, const double gun[3],
                 double time_s, ge::viewmodel::Probe& probe,
                 std::vector<ge::viewmodel::PointLight>& lamps) {
  const ge::bsp::LivingLight& light = *world.light;
  const std::span<const ge::bake::Light> all = light.world.scene.lights;
  const double since = time_s - kept.asked_s;
  const bool fresh = kept.asked_s < 0 || since < 0 || since > 1 ||
                     far2(kept.at, gun) > kCarriedOffM * kCarriedOffM;
  if (fresh) kept.memory = {};
  {
    GE_ZONE("living.held");
    kept.now = rl::light_body(light.field, light.world.scene, light.tree, gun, kHeldHalfM,
                              world.levels, {}, sky_seen(world), &kept.memory);
  }
  std::copy_n(gun, 3, kept.at);
  kept.asked_s = time_s;
  if (fresh) kept.shown = kept.now;
  rl::carry_body(kept.shown, kept.now, world.share);
  const rl::BodyLight& b = kept.shown;
  const double bright = double{world.relight.settings.bright};
  double level = 0;  // the light on it, its luminance
  constexpr double kSeen[3] = {0.2126, 0.7152, 0.0722};
  const size_t before = lamps.size();
  for (int k = 0; k < 3; ++k) {
    float sum = 0;
    for (const auto& side : b.cube) sum += side[k];
    probe.ambient[k] = static_cast<float>(sum / 6 * bright);
    level += kSeen[k] * double{probe.ambient[k]};
    probe.direct[k] = 0;
  }
  for (int s = 0; s < rl::kBodyLamps; ++s) {
    if (b.lamp[s] == rl::kNoLamp || b.lamp[s] >= all.size()) continue;
    double way[3], far = 0, share = 0;
    const ge::bake::Light l = lamp_at(world, b, s, gun, way, far, share);
    ge::viewmodel::PointLight at;
    for (int k = 0; k < 3; ++k) {
      at.position[k] = gun[k] + way[k];
      at.colour[k] = static_cast<float>(l.colour[k] * share);
      level += kSeen[k] * kRoundShare * double{at.colour[k]};
    }
    // As strong at the gun as worked out, whatever the held weapon's own fall-off.
    at.range_m = static_cast<float>(far * 4);
    at.radius_m = static_cast<float>(std::max(l.radius, 0.05));
    at.intensity =
        1 / std::max(ge::viewmodel::light_falloff(static_cast<float>(far), at.range_m, at.radius_m),
                     1e-9f);
    lamps.push_back(at);
  }
  const float more = static_cast<float>(eye_opens(world, level));
  for (float& c : probe.ambient) c *= more;
  for (ge::viewmodel::PointLight& at : std::span(lamps).subspan(before))
    for (float& c : at.colour) c *= more;
}

void pose_box(const gr::MorphModel& shape, const gr::MorphPose& pose, float lo[3], float hi[3]) {
  const uint32_t shown = pose.blend < 0.5f ? pose.frame_a : pose.frame_b;
  const Extent e = shape.positions.empty() ? Extent{} : extent_of(shape.positions[shown]);
  std::array<float, 3> middle = {0, 0, 0}, half = {0, 0, 0};
  // Each side of its box turned: together they are the box round the turned one.
  const float* q = pose.rotation;
  const ge::core::Quat turn = {double{q[0]}, double{q[1]}, double{q[2]}, double{q[3]}};
  for (size_t side = 0; side < 3; ++side) {
    const ge::core::Vec3 way = ge::core::rotate(
        turn, {side == 0 ? 1.0 : 0.0, side == 1 ? 1.0 : 0.0, side == 2 ? 1.0 : 0.0});
    const std::array<double, 3> to = {way.x, way.y, way.z};
    for (size_t k = 0; k < 3; ++k) {
      middle[k] += float(to[k]) * e.middle[side];
      half[k] += float(std::fabs(to[k])) * e.half[side];
    }
  }
  for (size_t k = 0; k < 3; ++k) {
    const float at = float(pose.position[k]) + middle[k] * pose.scale;
    lo[k] = at - half[k] * pose.scale;
    hi[k] = at + half[k] * pose.scale;
  }
}

}  // namespace shooters_edge::client
