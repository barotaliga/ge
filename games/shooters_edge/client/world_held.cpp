// The held weapon's draw in the world's frame (world_draw_internal.hpp's `held_draw`): its model
// and placement, and the light on it from the place the player stands in.
//
// THE LIGHT ON THE GUN, as the room's light on its walls:
// - **The floor's light** under the eye (the lightmap, the light as baked), all round and from
//   above (kHeldAmbient, kHeldDirect); with r_viewmodel_light off, the classic's flat light, the
//   floor's all round alone.
// - **The room's lamps and flames** (r_viewmodel_light), each its classic light at half its reach
//   matched by an inverse square as the walls' are, at kHeldRoomShare of it (the floor's light
//   already holds them as baked), wavering as the walls' do (r_flicker: a flame's puffs, a light
//   style's steps), inside its cone when it is aimed. A light is SEEN from the gun or not: from
//   the gun's grip, kSightRays lines through the map's tree to its middle and to points round it
//   as far as its source is big (`held_sight`), each clear or blocked, so a lamp behind a wall
//   never lights the gun, and walking past a pillar the gun goes into its shadow and out again,
//   softly over the edge, eased over kSightEaseS so a shadow slides rather than snaps.
// - **The moment's lights** (a rocket going by, a blast, another's flash), each lit only when the
//   line from the grip to it is clear; the player's own flash is the hand's (`HandFrame::flash`).
// - **The roll-off**: the whole rolled off past the floor's light (kHeldMostShare), so no lamp
//   washes the gun out to white. A weapon that says what it is made of is held lower
//   (world_models.hpp's kMaterialKnee), set by the caller.
// - **As the walls show it** (held_light.hpp): where the walls' light is multiplied in the
//   display's values, the gun's is brought down with them, so it is as dark as a dark room.
//
// ge:summary The held weapon's draw: its placement and its light, lamps seen from the gun only
// ge:keywords held_draw view-model-light r_viewmodel_light held-weapon gun-shadow lamp-sight
// ge:keywords held_sight flicker spot-cone room-lights
// ge:skill render shooter
// ge:test tests/brush_survey_test.cpp
#include <algorithm>
#include <cmath>
#include <span>
#include <utility>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_flames.hpp"
#include "brush/app/bsp_living.hpp"
#include "brush/app/draw_data.hpp"
#include "brush/light_probe.hpp"
#include "brush/map.hpp"
#include "brush/survey.hpp"
#include "camera/pose.hpp"
#include "render/assemble.hpp"
#include "shooters_edge/client/figures_living.hpp"
#include "shooters_edge/client/glass_edges.hpp"
#include "shooters_edge/client/held_light.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"
#include "viewmodel/light.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace {

namespace ba = ge::brush::app;
namespace gr = ge::render;
namespace vm = ge::viewmodel;

// The weapon's light off the floor's: the share that is all round and the share from above, and
// the brightest the floor's light is taken as (twice the light as baked).
constexpr float kHeldAmbient = 0.55f, kHeldDirect = 0.45f, kHeldMost = 1.6f;

// THE GUN'S ROLL-OFF (viewmodel::tone_held), measured against the floor's light under the eye (the
// light the walls around the player show, `level`, its brightest channel, at least kHeldLeast):
// the gun's light shows as it adds up to `level`, and past it eases toward kHeldMostShare times
// it. The room's lamps light the gun by an inverse square on top of the floor's light, which
// already holds them as baked, so a step from a torch they add several whites: with no roll-off
// the gun outshone the wall behind it and the frame's tone map paled it almost to white. The
// classic flat light never passes `level`, so the classic look is as it was. kHeldLeast lets a
// muzzle flash still light the gun in a dark corridor.
constexpr float kHeldMostShare = 2.0f, kHeldLeast = 0.5f;

// The least light on the gun in the modern look, a share of white: a tenth of its colour on the
// display, so in a black room it is a dark shape and not gone.
constexpr float kHeldFloor = 0.01f;

// A lamp's share of its light on the gun: the floor's light under the eye already holds the room's
// light as baked.
constexpr double kHeldRoomShare = 0.5;

// A lamp's light on the gun ends this many times its classic reach off; its own size, m.
constexpr double kLampRange = 1.5, kLampRadiusM = 0.2;

// The map's lights nearest the gun asked whether the gun sees them, a frame; the strongest of
// those seen are kept by `light_held`.
constexpr size_t kHeldCandidates = 12;

// A moment's light this near the eye is the player's own flash, the hand's.
constexpr double kOwnFlashM = 0.9;

// The share of it that a room's walls send back to the gun, on every side.
constexpr double kFlashBack = 0.2;

// THE SIGHT: lines from the grip to the light's middle and to four points round it across the line,
// its source's size out (at least kLeastSourceM: a bulb's glass); a line ends kSightShortU map
// units short of the light, so a lamp set into its wall still sees the room. The share seen eases
// toward the share clear with a time constant of kSightEaseS.
constexpr int kSightRays = 5;
constexpr double kLeastSourceM = 0.08;
constexpr double kSightShortU = 4;
constexpr double kSightEaseS = 0.06;

// Engine metres (y up) into map units (z up), and back.
void to_map(const double e[3], double m[3]) {
  m[0] = e[0] / ge::brush::kUnitM;
  m[1] = e[2] / ge::brush::kUnitM;
  m[2] = e[1] / ge::brush::kUnitM;
}

// The share of the lines from `gun` (map units) to `light` (map units) and round it, `size` units
// out across the line, that cross no wall of the map.
double share_seen(const ge::brush::Map& map, const double gun[3], const double light[3],
                  double size, int rays) {
  double d[3] = {light[0] - gun[0], light[1] - gun[1], light[2] - gun[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (len <= kSightShortU) return 1;
  for (double& x : d) x /= len;
  // Two directions across the line: one level (or along x when the line is upright), the other
  // across both.
  double a[3] = {-d[1], d[0], 0};
  double al = std::sqrt(a[0] * a[0] + a[1] * a[1]);
  if (al < 1e-6) {
    a[0] = 1;
    a[1] = 0;
    al = 1;
  }
  a[0] /= al;
  a[1] /= al;
  const double b[3] = {d[1] * a[2] - d[2] * a[1], d[2] * a[0] - d[0] * a[2],
                       d[0] * a[1] - d[1] * a[0]};
  const double reach = len - kSightShortU;
  const double around[kSightRays][2] = {{0, 0}, {1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  int clear = 0;
  for (int r = 0; r < rays && r < kSightRays; ++r) {
    double to[3];
    for (int k = 0; k < 3; ++k)
      to[k] = gun[k] + d[k] * reach + (a[k] * around[r][0] + b[k] * around[r][1]) * size;
    clear += ge::brush::line_clear(map, gun, to) ? 1 : 0;
  }
  return double(clear) / std::max(1, std::min(rays, kSightRays));
}

// The lamp on his chest a step from the gun: its strength a metre off, and how wide it shines from,
// m, so a barrel beside it is lit about as the wall ahead is and not burnt white.
constexpr double kChestLamp = 0.5, kChestLampM = 0.5;

// A light added to the gun's: at `p` (engine metres), `at1` its strength a metre off.
void add_light(std::vector<vm::PointLight>& out, const double p[3], const double rgb[3], double at1,
               double range, double radius) {
  vm::PointLight l;
  for (int k = 0; k < 3; ++k) {
    l.position[k] = p[k];
    l.colour[k] = static_cast<float>(rgb[k]);
  }
  l.intensity = static_cast<float>(at1 * kHeldRoomShare);
  l.range_m = static_cast<float>(range);
  l.radius_m = static_cast<float>(radius);
  out.push_back(l);
}

// How much of an aimed light's cone reaches `p` (engine metres): all inside the first cosine,
// none outside the second; 1 for a light that is not aimed.
double cone_share(const ba::PointLight& l, const double p[3]) {
  if (!l.spot) return 1;
  double d[3] = {p[0] - l.pos[0], p[1] - l.pos[1], p[2] - l.pos[2]};
  const double len = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
  if (len < 1e-6) return 1;
  const double c = (d[0] * l.dir[0] + d[1] * l.dir[1] + d[2] * l.dir[2]) / len;
  const double inner = l.cone_cos[0], outer = l.cone_cos[1];
  if (inner <= outer) return c >= inner ? 1 : 0;
  return std::clamp((c - outer) / (inner - outer), 0.0, 1.0);
}

// The room's lights on the gun at `gun` (engine metres): the moment's and with `lamps` the map's,
// each as far as the gun sees it. `painted`: the walls' light is the map's painted one, so a lamp
// throws on the gun what the map's light builder had it throw on a wall there (straight from its
// value to nothing at its reach) and no more, near it too. Returns where in `out` the map's lamps
// begin.
size_t room_lights(WorldDraw& f, std::span<const effects::Light> moment, const double eye[3],
                   const double gun[3], bool flashing, double t_s, bool lamps, bool painted,
                   std::vector<vm::PointLight>& out) {
  const auto dist2 = [](const double a[3], const double b[3]) {
    const double d[3] = {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
    return d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
  };
  double gun_u[3];
  to_map(gun, gun_u);
  for (const effects::Light& m : moment) {
    if (m.radius <= 0 || dist2(m.pos, gun) >= m.radius * m.radius) continue;
    if (m.aimed) {  // the lamp on his chest (r_flashlight): its edge, close behind the gun
      add_light(out, m.pos, m.colour, kChestLamp * m.boost, m.radius, kChestLampM);
      continue;
    }
    if (flashing && dist2(m.pos, eye) < kOwnFlashM * kOwnFlashM) continue;
    if (f.has_map) {
      double at[3];
      to_map(m.pos, at);
      if (share_seen(f.scene.map, gun_u, at, 0, 1) <= 0) continue;
    }
    // Its light at its middle in the lightmaps' units, straight to nothing at its radius: half of
    // it half way out, in whites (a lightmap's 1 is half a white).
    const double rgb[3] = {m.colour[0] * m.boost, m.colour[1] * m.boost, m.colour[2] * m.boost};
    const double half = m.radius / 2;
    add_light(out, m.pos, rgb, 0.5 * 2 * 0.5 * half * half, m.radius, 0.2);
  }
  const size_t first = out.size();
  if (!f.has_map || !lamps) return first;
  const ba::Options& o = f.bsp.options;
  ba::FireLook look;
  look.bonfires = o.bonfires;
  look.pace = o.fire_pace;
  // The sight remembered a light, -1 while unknown; a new map starts over.
  const std::vector<ba::PointLight>& lights = f.scene.lights;
  if (f.held_sight.size() != lights.size()) f.held_sight.assign(lights.size(), -1.0f);
  const double dt = f.held_sight_t >= 0 ? t_s - f.held_sight_t : -1;
  f.held_sight_t = t_s;
  const double ease = dt < 0 || dt > 0.5 ? 1 : 1 - std::exp(-dt / kSightEaseS);
  std::vector<std::pair<double, size_t>> near;
  for (size_t i = 0; i < lights.size(); ++i) {
    const ba::PointLight& l = lights[i];
    const double reach = l.physical ? l.reach : l.reach * kLampRange;
    if (dist2(l.pos, gun) >= reach * reach) {
      f.held_sight[i] = -1;
      continue;
    }
    near.push_back({dist2(l.pos, gun), i});
  }
  std::sort(near.begin(), near.end());
  for (size_t n = 0; n < near.size(); ++n) {
    const size_t i = near[n].second;
    if (n >= kHeldCandidates) {
      f.held_sight[i] = -1;
      continue;
    }
    const ba::PointLight& l = lights[i];
    double at[3];
    to_map(l.pos, at);
    const double size =
        std::max({ba::fire_light_size(l, o.bonfires), l.soft_m, kLeastSourceM}) / ge::brush::kUnitM;
    const double seen = share_seen(f.scene.map, gun_u, at, size, kSightRays);
    float& kept = f.held_sight[i];
    kept = kept < 0 ? float(seen) : float(kept + (seen - kept) * ease);
    const double share = kept * cone_share(l, gun);
    if (share <= 0.01) continue;
    if (l.physical) {  // a glowing pool's light, its candelas
      add_light(out, l.pos, l.colour, l.value * share, l.reach, 0.5);
      continue;
    }
    // The classic's light at half its reach: value / 2 of 128, in whites; a flame's swelling and
    // dimming with its puffs about its mean, a light style's steps as the walls show them.
    double wave = 1;
    if (o.flicker || l.flicker != ba::Flicker::candle)
      wave = l.fire != ba::Fire::none ? ba::fire_flicker(l, t_s, look) / ba::kFireFlickerMean
                                      : ba::flicker_at(l, t_s);
    const double half = l.value * ge::brush::kUnitM / 2;
    double at1 = l.value / 256.0 * l.gain * half * half;
    if (painted) {
      const double off = std::sqrt(near[n].first);
      const double fall =
          vm::light_falloff(float(off), float(l.reach * kLampRange), float(kLampRadiusM));
      at1 = fall > 0 ? l.value / 256.0 * l.gain * std::max(1 - off / l.reach, 0.0) /
                           (fall * kHeldRoomShare)
                     : 0;
      if (at1 <= 0) continue;
    }
    add_light(out, l.pos, l.colour, at1 * wave * share, l.reach * kLampRange, kLampRadiusM);
  }
  return first;
}

// THE ROOM'S ANSWER TO THE PLAYER'S OWN SHOT: the flash burns ahead of the gun, on the faces the
// eye does not see; what the eye sees of the gun is lit by the walls the flash lit. Added to the
// light from every side.
void own_flash_back(std::span<const effects::Light> moment, const double eye[3], vm::Probe& probe) {
  for (const effects::Light& m : moment) {
    if (m.group != effects::kLightMuzzle || m.radius <= 0) continue;
    const double d[3] = {m.pos[0] - eye[0], m.pos[1] - eye[1], m.pos[2] - eye[2]};
    if (d[0] * d[0] + d[1] * d[1] + d[2] * d[2] >= kOwnFlashM * kOwnFlashM) continue;
    for (int k = 0; k < 3; ++k)
      probe.ambient[k] += static_cast<float>(kFlashBack * m.colour[k] * m.boost);
  }
}

}  // namespace

gr::HeldDraw held_draw(WorldDraw& f, const shooters_edge::view::HandFrame& h,
                       const gr::FrameView& view, bool engine_fire, const FxFrame& fx,
                       std::span<const effects::Light> moment) {
  gr::HeldDraw g;
  g.model = h.lit >= 0 ? static_cast<uint32_t>(h.lit) : static_cast<uint32_t>(h.weapon);
  const float shown = fx.held_shown;
  // Built up from the grip while he is, whole at once when he fires it or puts it away.
  if (fx.held_built_s < 0)
    f.held_plain = false;
  else if (h.fired || h.switching)
    f.held_plain = true;
  if (fx.held_built_s >= 0 && !f.held_plain && g.model < f.weapons.size()) {
    constexpr float kBackM = -0.3f;  // the arms' far ends are out of the picture
    float lo[3], hi[3];
    vm::held_bounds(f.weapons[g.model], lo, hi);
    gr::AssembleLook look;
    look.flakes = fx_switches(*f.picture).flakes;
    g.warp = gr::assemble_held(look, fx.held_built_s, std::max(lo[2], kBackM), hi[2], 1.37f);
  }
  // A spawn assembles it muzzle first, along the held frame's forward.
  if (shown < 1 && g.model < f.weapons.size()) {
    float lo[3], hi[3];
    vm::held_bounds(f.weapons[g.model], lo, hi);
    g.warp.shown = shown;
    g.warp.axis[0] = g.warp.axis[1] = 0;
    g.warp.axis[2] = 1;
    g.warp.low = lo[2];
    g.warp.high = hi[2];
  }
  g.frame_a = h.frame_a;
  g.frame_b = h.frame_b;
  g.blend = static_cast<float>(h.frame_t);
  g.now = h.placement;
  g.last = f.held_fresh ? h.placement : f.last_place;
  f.last_place = h.placement;
  f.held_fresh = false;
  g.fov_y = h.placement.fov_y;
  g.lamps = false;
  // The engine's muzzle fire burns in place of the file's own; in the classic look the file's is
  // drawn on every frame that has it, as its game draws the whole model.
  const bool classic = f.picture != nullptr && look::look_of(*f.picture) == look::Look::classic;
  g.hide_flame = engine_fire || (!h.flashing && !classic);
  // A classic gun's strips along its edges, for the light glass catches (glass_edges.hpp).
  const bool edged = g.model < f.weapons.size() && ends_in_glass_edge(f.weapons[g.model]);
  g.hide_hands = edged ? h.cloak <= 0 : !h.hands;
  g.opacity = h.opacity;
  g.cloak = h.cloak;
  g.cloak_falter = h.cloak_falter;
  vm::Probe probe;
  float rgb[3];
  const float at[3] = {static_cast<float>(view.eye[0] / ge::brush::kUnitM),
                       static_cast<float>(view.eye[2] / ge::brush::kUnitM),
                       static_cast<float>(view.eye[1] / ge::brush::kUnitM)};
  const bool lit_by_room = f.picture == nullptr || f.picture->ce.weapons;
  const ba::Options& o = f.bsp.options;
  const bool living = f.has_map && ba::living_now(f.bsp, o);
  const bool modern = f.has_map && lit_by_room && o.mode == ba::Mode::v2;
  // The walls show the map's painted light in the display's values (the living light is light).
  const bool painted = modern && o.painted_light && !living;
  float level = 1;  // the floor's light, its brightest channel (1: the light as baked, no map)
  if (f.has_map && ge::brush::light_below(f.probe, f.scene.map, at, rgb)) {
    // Where the map's light is shown grey (r_colored_lights), the gun's is its brightest channel.
    if (f.picture != nullptr && !look::lights_coloured(*f.picture, f.scene.map.family))
      rgb[0] = rgb[1] = rgb[2] = std::max({rgb[0], rgb[1], rgb[2]});
    level = 0;
    for (int k = 0; k < 3; ++k) {
      const float lit = std::min(2 * rgb[k], kHeldMost);
      level = std::max(level, lit);
      probe.ambient[k] = lit_by_room ? kHeldAmbient * lit : lit;
      probe.direct[k] = lit_by_room ? kHeldDirect * lit : 0;
    }
  }
  ge::camera::Pose pose;
  pose.eye = {view.eye[0], view.eye[1], view.eye[2]};
  pose.yaw = view.heading;
  pose.pitch = view.pitch;
  pose.fov_y = view.fov_y;
  pose.near_m = view.near_m;
  // A gun drawn on the left is lit where it is seen (its flash is already beside it).
  const double right = h.placement.mirror ? -h.placement.m[3] : h.placement.m[3];
  const float grip[3] = {static_cast<float>(right), static_cast<float>(h.placement.m[7]),
                         static_cast<float>(h.placement.m[11])};
  f.held_lights.clear();
  if (lit_by_room) {
    if (h.flashing) f.held_lights.push_back(h.flash);
    // The grip in the world: where the gun looks out at the lamps from; pushed into a wall, the
    // eye.
    double gun[3];
    vm::view_to_world(pose, grip, gun);
    if (f.has_map) {
      double eye_u[3], gun_u[3];
      to_map(view.eye, eye_u);
      to_map(gun, gun_u);
      if (!ge::brush::line_clear(f.scene.map, eye_u, gun_u))
        for (int k = 0; k < 3; ++k) gun[k] = view.eye[k];
    }
    const size_t first = room_lights(f, moment, view.eye, gun, h.flashing, view.time_s, !living,
                                     painted, f.held_lights);
    // The floor's painted light already holds the lamps': what they throw on the gun themselves
    // comes out of its light from above, and from nothing else.
    if (painted) {
      double thrown = 0;
      for (const vm::PointLight& l : std::span(f.held_lights).subspan(first)) {
        const double d =
            std::hypot(l.position[0] - gun[0], l.position[1] - gun[1], l.position[2] - gun[2]);
        thrown += double{l.intensity * std::max({l.colour[0], l.colour[1], l.colour[2]})} *
                  vm::light_falloff(float(d), l.range_m, l.radius_m);
      }
      const double held = kHeldDirect * double{level};
      const float left = held > 0 ? float(std::max(1 - thrown / held, 0.0)) : 0;
      for (float& c : probe.direct) c *= left;
    }
    // r_living: the lamps it sees and the room round it, in place of the floor's painted light.
    if (living) {
      living_held(f.held_living, *f.bsp.living, gun, view.time_s, probe, f.held_lights);
      own_flash_back(moment, view.eye, probe);
      level = std::max({probe.ambient[0], probe.ambient[1], probe.ambient[2]});
      for (const vm::PointLight& l : f.held_lights) {
        const double d[3] = {l.position[0] - gun[0], l.position[1] - gun[1],
                             l.position[2] - gun[2]};
        const float fall = vm::light_falloff(
            float(std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2])), l.range_m, l.radius_m);
        level =
            std::max(level, l.intensity * fall * std::max({l.colour[0], l.colour[1], l.colour[2]}));
      }
      level = std::min(level, kHeldMost);
    }
  }
  g.light =
      vm::light_held(probe, f.held_lights, pose, grip, modern ? kHeldFloor : vm::Lighting{}.floor);
  if (painted)
    held_as_walls(g.light, grip, {.gain = o.painted_gain, .brightest = o.software_brightest});
  g.light.knee = std::max(level, kHeldLeast);
  g.light.most = kHeldMostShare * g.light.knee;
  if (h.placement.mirror) vm::mirror_lighting(g.light);
  return g;
}

}  // namespace shooters_edge::client::detail::world_draw
