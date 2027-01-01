// THE POWERS ON THEIR ITEMS AND THEIR CARRIERS (r_powerups; world_draw_internal.hpp's Powers): who
// in the frame lies there as a power or wears one, each body's triangles posed as its own drawer
// posed them, handed to the shooter's drawing of powers (shooter/app/power_skins.hpp), and the
// light each throws on the room. Quake's and Quake II's are read off the models the frame places; a
// game that draws its own things (Quake III Arena, and what it lends) names theirs on its casters.
//
// A power put on comes up in a moment, and one that ends leaves as fast, on the body still there.
// The nearest are drawn when there are more than the pass holds.
//
// ge:summary The frame's powerups and carriers gathered, posed, lit from, handed to their pass
// ge:keywords powerup r_powerups gather_world_powers prepare_world_powers carrier aura item-power
// ge:keywords worn-powers power-light late-pass
// ge:skill shooter render
// ge:test tests/shooters_edge_power_looks_test.cpp
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <numbers>

#include "bsp/app/material_over.hpp"
#include "bsp/survey.hpp"
#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "render/viewmodel.hpp"
#include "shooters_edge/classic/power_looks.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace gr = ge::render;
namespace sa = ge::shooter::app;
namespace gc = ge::classic;

namespace {

constexpr double kReachM = 40;       // farther off a power is a speck of its own colour
constexpr double kLightReachM = 24;  // and its light on the room is not worth a lamp
constexpr float kOnS = 0.35f, kOffS = 0.5f;
constexpr double kForgetS = 1;        // a wearer out of the frame this long starts afresh
constexpr double kFloorReachU = 160;  // how far under a body its floor is looked for
constexpr double kMovedU = 2;         // a body moved this far has its floor looked for again
// A power's light on the room: seen on the floor and the walls round it beside the lamps', and what
// stands in its way throws a shadow.
constexpr double kItemLightM = 5, kWornLightM = 6, kPowerLight = 5, kPowerWideM = 2.5;
constexpr size_t kMostLights = 6;
constexpr double kWidestM = 3;  // no wing, needle or flame stands further off its body's middle
constexpr float kHeldRushMs = 1.2f;    // a weapon in hand's slipstream, m/s: ever back past the eye
constexpr int kItemKey = 1 << 8;       // an item's bodies' numbers beside a carrier's powers'
constexpr int64_t kHandKey = 1 << 23;  // the weapon in the player's own hands
constexpr int kThingKey = 1 << 21;     // the game's own things' numbers beside the models'

// The floor under a place, world y (m): the first solid thing straight under it, found by halves.
double floor_below(const ge::bsp::Map& map, const double at[3]) {
  const double from[3] = {at[0] / ge::bsp::kUnitM, at[2] / ge::bsp::kUnitM,
                          at[1] / ge::bsp::kUnitM};
  double near = 0, far = kFloorReachU;
  double to[3] = {from[0], from[1], from[2] - far};
  if (ge::bsp::line_clear(map, from, to)) return at[1] - far * ge::bsp::kUnitM;
  for (int i = 0; i < 9; ++i) {
    const double mid = 0.5 * (near + far);
    to[2] = from[2] - mid;
    (ge::bsp::line_clear(map, from, to) ? near : far) = mid;
  }
  return at[1] - near * ge::bsp::kUnitM;
}

// How hard a power shines at `t`: a strength's beats, a healing's heart, the others steady.
double shine(ge::shooter::PowerKind kind, double t, int key) {
  const double phase = t + (key % 17) * 0.37;
  if (kind == ge::shooter::PowerKind::strength) {
    const double turn = std::fmod(phase, 2.4) / 0.6, beat = std::floor(turn);
    return 0.45 + (0.25 + 0.28 * beat) * std::exp(-(turn - beat) * 3.2);
  }
  if (kind == ge::shooter::PowerKind::mend)
    return 0.5 + 0.6 * std::exp(-std::fmod(phase * 1.15, 1.0) * 5);
  if (kind == ge::shooter::PowerKind::pact)  // a fire's
    return 0.8 + 0.16 * std::sin(phase * 9.1) * std::sin(phase * 5.3) +
           0.1 * std::sin(phase * 17.0);
  return 0.75 + 0.12 * std::sin(phase * 2.1);
}

void take(WorldDraw& f, Powers::Found found, const double mid[3], const gr::FrameView& view) {
  double d2 = 0;
  for (int k = 0; k < 3; ++k) d2 += (mid[k] - view.eye[k]) * (mid[k] - view.eye[k]);
  if (d2 > kReachM * kReachM) return;
  found.near2 = d2;
  for (int k = 0; k < 3; ++k) found.mid[k] = mid[k];
  f.powers.found.push_back(found);
}

// The power `b` of someone this frame of `dt` s: how much of its look shows. It comes on when he
// wears it and leaves when he does not; one worn already when he comes into the frame (`known`
// false) is all there.
float step_share(Powers::Wearer& he, int b, bool on, bool known, double t, float dt) {
  float& share = he.share[size_t(b)];
  if (on && share <= 0) he.since_s[size_t(b)] = t;
  share = on && !known ? 1.0f : std::clamp(share + (on ? dt / kOnS : -dt / kOffS), 0.0f, 1.0f);
  return share;
}

void make_powers(ge::gpu::Device& d, WorldDraw& f) {
  Powers& w = f.powers;
  if (!w.later) return;
  GE_ZONE("load.powers");
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  sa::create_powers(d, f.pipelines, w.skins, f.layout);
  f.pipelines.finish(d);  // a pipeline that fails is said by the set
  if (!in_load) ge::gpu::end_load(d);
  w.later = false;
  sa::bind_power_targets(d, w.skins, f.targets);
}

// The weapon in hand's triangles as its own pass places them, in the world (m) and in its own
// frame (`f.powers.world`, `f.powers.local`), without the flash of its own that its file carries.
void held_triangles(WorldDraw& f, const gr::HeldDraw& draw, const gr::GpuHeldDraw& at,
                    const gr::FrameView& view) {
  Powers& w = f.powers;
  w.world.clear();
  w.local.clear();
  const ge::viewmodel::HeldModel& m = f.weapons[draw.model];
  if (m.frames.empty()) return;
  const int last = int(m.frames.size()) - 1;
  const std::vector<float>& a = m.frames[size_t(std::clamp(draw.frame_a, 0, last))].positions;
  const std::vector<float>& b = m.frames[size_t(std::clamp(draw.frame_b, 0, last))].positions;
  for (size_t i = 0; i < m.indices.size(); ++i) {
    const size_t tri = i / 3, v = m.indices[i];
    if (tri < m.flame.size() && m.flame[tri] != 0) continue;
    if (draw.hide_hands && tri < m.hand.size() && m.hand[tri] != 0) continue;
    const float stay = v < m.anchor.size() ? m.anchor[v] : 0.0f;
    float p[3], seen[3];
    for (size_t k = 0; k < 3; ++k) p[k] = a[v * 3 + k] + (b[v * 3 + k] - a[v * 3 + k]) * draw.blend;
    for (size_t r = 0; r < 3; ++r)
      seen[r] = at.now[r * 4] * p[0] + at.now[r * 4 + 1] * p[1] + at.now[r * 4 + 2] * p[2] +
                at.now[r * 4 + 3] - at.moved[r] * stay;
    for (size_t k = 0; k < 3; ++k) {
      w.local.push_back(p[k]);
      w.world.push_back(float(view.eye[k]) + at.right[k] * seen[0] * at.right[3] +
                        at.up[k] * seen[1] * at.right[3] + at.forward[k] * seen[2]);
    }
  }
}

// `who` as he is this frame (`mid` his middle), wearing `wears`: each of his powers comes on or
// leaves from where its look stood, and is taken as a body of its own.
void wear(WorldDraw& f, Powers::Found who, uint32_t wears, const double mid[3],
          const gr::FrameView& view) {
  Powers& w = f.powers;
  if (wears == 0 && !w.worn.contains(who.key)) return;
  const double t = view.time_s;
  Powers::Wearer& he = w.worn[who.key];
  const bool known = he.seen_s > 0;
  const auto dt = static_cast<float>(known ? std::clamp(t - he.seen_s, 0.0, 0.1) : 0.0);
  if (known && dt > 1e-4f) {
    const float ease = 1 - std::exp(-dt * 12);
    for (int c = 0; c < 3; ++c) {
      const double v = std::clamp((mid[c] - he.at[c]) / double(dt), -20.0, 20.0);
      he.going[c] += (float(v) - he.going[c]) * ease;
    }
  }
  for (int c = 0; c < 3; ++c) he.at[c] = mid[c];
  he.seen_s = t;
  who.wearer = &he;
  for (int b = 0; b < gc::kWornPowers; ++b) {
    const float share = step_share(he, b, (wears >> b & 1u) != 0, known, t, dt);
    if (share <= 0) continue;
    who.tint = &gc::worn_power(1u << b);
    who.slot = b;
    who.amount = share;
    who.age_s = float(t - he.since_s[size_t(b)]);
    take(f, who, mid, view);
  }
}

}  // namespace

// Whether the powers are drawn: `r_powerups` in the look the WORLD is drawn in, which stays until
// the world is made again (world_look), so they never leave a frame before the rest of its look
// does.
bool powers_shown(const WorldDraw& f) {
  return f.picture && f.picture->ce.powerups && world_look(f) != look::Look::classic;
}

std::span<const effects::Light> gather_world_powers(WorldDraw& f, std::span<const Placed> drawn,
                                                    const FxFrame& fx, const gr::FrameView& view) {
  Powers& w = f.powers;
  w.found.clear();
  w.lights.clear();
  if (!powers_shown(f) || !f.picture->draw_entities) return {};
  GE_ZONE("powers.gather");
  const double t = view.time_s;
  std::erase_if(w.worn, [&](const auto& kv) { return std::abs(t - kv.second.seen_s) > kForgetS; });
  for (const Placed& p : drawn) {
    if (p.modelindex <= 0 || size_t(p.modelindex) >= f.models.kinds.size()) continue;
    if (p.warp.shown < 1 || p.alpha < 0.5f || p.holo_blue > 0 || p.cut || p.hung || p.shell_only)
      continue;
    const ModelKind& k = f.models.kinds[size_t(p.modelindex)];
    if (k.is != ModelKind::Is::alias) continue;
    const ge::camera::Vec3 o = engine_point(p.origin);
    const double mid[3] = {o.x, o.y, o.z};
    if (const ge::shooter::PowerTint* item = gc::item_power(k.path)) {
      take(f, {.placed = &p, .tint = item, .key = p.entity, .slot = kItemKey}, mid, view);
      continue;
    }
    const int bearer = p.entity >= kCarriedEntity ? p.entity - kCarriedEntity : p.entity;
    const bool player = bearer > 0 && bearer <= ge::shooter::kMaxClients;
    uint32_t wears = p.powers | (player ? gc::q1_worn(static_cast<uint32_t>(p.effects)) : 0u);
    if (p.entity > 0 && p.entity == fx.own_entity) wears |= fx.own_powers;  // seen from behind
    wear(f, {.placed = &p, .key = p.entity}, wears, mid, view);
  }
  // A game that draws its own things: a figure, and an item where it turns.
  if (f.materials) {
    const std::span<const ThingsCaster> things = materials_things(*f.materials);
    for (size_t n = 0; n < things.size(); ++n) {
      const ThingsCaster& c = things[n];
      const int key = kThingKey + (c.entity >= 0 ? c.entity : c.thing);
      if (c.power == nullptr && c.powers == 0 && !w.worn.contains(key)) continue;
      materials_body(*f.materials, c, w.world, w.local);
      if (w.world.empty()) continue;
      double mid[3] = {0, 0, 0};
      for (size_t i = 0; i < w.world.size(); ++i) mid[i % 3] += double(w.world[i]);
      const size_t corners = w.world.size() / 3;
      for (double& at : mid) at /= double(corners);
      if (c.power != nullptr) {
        take(f, {.thing = int(n), .tint = c.power, .key = key, .slot = kItemKey}, mid, view);
      } else {
        wear(f, {.thing = int(n), .key = key}, c.powers, mid, view);
      }
    }
  }
  std::ranges::sort(w.found, {}, &Powers::Found::near2);
  if (w.found.size() > sa::kMaxPowerBodies) w.found.resize(sa::kMaxPowerBodies);
  for (const Powers::Found& a : w.found) {
    if (w.lights.size() >= kMostLights || a.near2 > kLightReachM * kLightReachM) break;
    if (a.key >= kCarriedEntity && a.key < kThingKey) continue;  // his gun's: he has one
    if (a.tint->kind == ge::shooter::PowerKind::veil) continue;  // the unseen light nothing
    effects::Light l;
    for (int c = 0; c < 3; ++c) {
      l.pos[c] = a.mid[c];
      l.colour[c] = double(a.tint->rgb[c] * 0.8f + a.tint->hot[c] * 0.2f) * kPowerLight *
                    double(a.amount) * shine(a.tint->kind, t, a.key);
    }
    l.pos[1] += 0.25;
    l.radius = a.wearer != nullptr ? kWornLightM : kItemLightM;
    l.wide_m = kPowerWideM;
    l.group = effects::kLightPower;
    l.entity = a.key;
    w.lights.push_back(l);
  }
  return w.lights;
}

void prepare_world_powers(WorldDraw& f, const gr::FrameView& view) {
  Powers& w = f.powers;
  sa::begin_powers(w.skins, view, f.h);
  if (w.found.empty()) return;
  GE_ZONE("powers.pose");
  const std::span<const ThingsCaster> things =
      f.materials ? materials_things(*f.materials) : std::span<const ThingsCaster>{};
  float face = 0;  // the way he looks
  const gr::CameraMatrices camera =
      gr::camera_matrices(view, double(f.w) / double(std::max(f.h, 1u)));
  int posed = 0;  // whose triangles `world` and `local` hold: his powers stand together
  for (const Powers::Found& a : w.found) {
    double lo[3], hi[3];
    for (int c = 0; c < 3; ++c) lo[c] = a.mid[c] - kWidestM, hi[c] = a.mid[c] + kWidestM;
    if (!gr::box_in_view(camera, view.eye, lo, hi)) continue;
    if (posed != a.key) {
      posed = 0;
      w.world.clear();
      if (a.placed != nullptr) {
        if (!body_triangles(f.models, *a.placed, view.time_s, w.local)) continue;
        Placed stood = *a.placed;
        float ang[3];
        Worn worn;
        drawn_angles(drawn_kind(f.models, stood, &worn), stood, view.time_s, ang);
        stood.angles = {ang[0], ang[1], ang[2]};
        placed_in_world(f.models, stood, true, w.local, w.world);
        // The map's y is the plan's z.
        face = float(double(ang[1]) * std::numbers::pi / 180);
      } else if (a.thing >= 0 && size_t(a.thing) < things.size()) {
        face = materials_body(*f.materials, things[size_t(a.thing)], w.world, w.local);
      }
      if (w.world.empty()) continue;
      posed = a.key;
    }
    Powers::Ground& ground = w.grounds[a.key];
    const double moved =
        std::hypot(a.mid[0] - ground.at[0], a.mid[1] - ground.at[1], a.mid[2] - ground.at[2]);
    if (ground.seen_s == 0 || moved > kMovedU * ge::bsp::kUnitM) {
      ground.y = f.has_map ? floor_below(f.scene.map, a.mid) : a.mid[1];
      for (int c = 0; c < 3; ++c) ground.at[c] = a.mid[c];
    }
    ground.seen_s = view.time_s;
    sa::PowerBody body{.id = int64_t(a.key) << 9 | a.slot,
                       .tint = *a.tint,
                       .worn = a.wearer != nullptr,
                       .amount = a.amount,
                       .age_s = a.age_s,
                       .face = face,
                       .feet = ground.y};
    if (a.wearer != nullptr)
      for (int c = 0; c < 3; ++c) body.going[c] = a.wearer->going[c];
    if (a.wearer != nullptr && (a.key < kCarriedEntity || a.key >= kThingKey)) {
      body.head = true;
      body.middle[0] = a.mid[0];
      body.middle[1] = a.mid[2];
    }
    sa::add_power(w.skins, body, w.world, w.local, view);
  }
  std::erase_if(w.grounds, [&](const auto& kv) { return kv.second.seen_s != view.time_s; });
}

void hold_world_powers(ge::gpu::Device& d, WorldDraw& f, const gr::HeldDraw* draw, uint32_t wears,
                       const gr::FrameView& view) {
  Powers& w = f.powers;
  const double t = view.time_s;
  Powers::Wearer& he = w.hand;
  const bool known = he.seen_s > 0 && std::abs(t - he.seen_s) < kForgetS;
  const auto dt = static_cast<float>(known ? std::clamp(t - he.seen_s, 0.0, 0.1) : 0.0);
  he.seen_s = t;
  const bool shown = powers_shown(f);
  if (!shown) wears = 0;
  // A game that draws its own gun draws it in the world, at the eye.
  const ThingsCaster own = f.materials ? materials_held(*f.materials) : ThingsCaster{};
  if (own.count > 0 && shown) wears |= own.powers;
  w.skins.held_late = draw != nullptr;
  const gr::Mat4 seen = gr::camera_matrices(view, double(f.w) / double(std::max(f.h, 1u))).view;
  bool placed = false;
  for (int b = 0; b < gc::kWornPowers; ++b) {
    const float share = step_share(he, b, (wears >> b & 1u) != 0, known, t, dt);
    const ge::shooter::PowerTint& tint = gc::worn_power(1u << b);
    // The unseen player's weapon is glass already (held_cloak.hpp).
    if (share <= 0 || (draw == nullptr && own.count == 0) ||
        tint.kind == ge::shooter::PowerKind::veil)
      continue;
    if (!placed) {
      GE_ZONE("powers.held");
      if (draw != nullptr) {
        const gr::GpuHeldDraw at =
            gr::pack_held_draw(*draw, view, f.w, f.h, f.held.settings.guard_m);
        held_triangles(f, *draw, at, view);
        w.skins.held_floor = f.held.depth_floor;
        w.skins.held_near = at.lens[2] / float(view.near_m);
      } else {
        materials_body(*f.materials, own, w.world, w.local);
        w.skins.held_floor = 1 - ge::bsp::app::kHeldDepth;
        w.skins.held_near = 1;
      }
      placed = true;
    }
    const sa::PowerBody body{
        .id = kHandKey << 9 | b,
        .tint = tint,
        .worn = true,
        .held = true,
        .amount = share,
        .age_s = float(t - he.since_s[size_t(b)]),
        .going = {-kHeldRushMs * seen.m[2], -kHeldRushMs * seen.m[6], -kHeldRushMs * seen.m[10]}};
    sa::add_power(w.skins, body, w.world, w.local, view);
  }
  if (w.skins.bodies.empty()) return;
  make_powers(d, f);
  sa::prepare_powers(d, w.skins, view);
}

void encode_world_powers(WorldDraw& f, wgpu::CommandEncoder& encoder, bool held) {
  if (!f.powers.later)
    sa::encode_powers(f.powers.skins, f.pipelines, f.rec, encoder, f.targets, f.frame, held);
}

}  // namespace shooters_edge::client::detail::world_draw
