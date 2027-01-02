// The world's effects (world_fx.hpp): each frame's step through its stages; the models eased and
// placed, the explosions, the players' warps; the held weapons' fire; the marks pressed.
//
// ge:summary The world's effects each frame: the stages in order, models, explosions, warps, held
// ge:summary fire
// ge:keywords world-fx step_fx explosions warps lerp-models holograms held-fire fire_held
// ge:keywords player_dust fx_switches
// ge:skill render shooter
#include "shooters_edge/client/effects/world_fx.hpp"
#include "bsp/srgb.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "bsp/light_probe.hpp"
#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "camera/pose.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"
#include "detail/receivers.hpp"
#include "detail/surfaces.hpp"
#include "detail/vec.hpp"
#include "prof/zones.hpp"
#include "render/assemble.hpp"
#include "shooter/hull.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/app/monster_fx.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/classic/enhance/weapons.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/face_hit.hpp"
#include "viewmodel/light.hpp"

namespace shooters_edge::client {

namespace fx = shooters_edge::effects;

using namespace detail::world_fx;

namespace detail::world_fx {

void put(const ge::camera::Vec3& v, double out[3]) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}

void engine_dir(const sh::Vec3f& d, double out[3]) {
  put(engine_point(d), out);
  const double n = ge::core::hypot3(out[0], out[1], out[2]);
  for (int k = 0; k < 3; ++k) out[k] = n > 0 ? out[k] / n : 0;
  if (n == 0) out[1] = 1;
}

constexpr float kShortU = 8;
constexpr float kStruckU = 96;  // how near a blast its missile flew a frame ago

bool brush_face_near(const LoadedMap& m, const sh::Vec3f& at, const sh::Vec3f& dir, float back,
                     double normal[3], double* off_m, bool* behind) {
  const sh::Vec3f from = {at.x - dir.x * back, at.y - dir.y * back, at.z - dir.z * back};
  uint32_t texture = 0;
  sh::Vec3f n{}, on{};
  ge::detail::SurfaceClass sc = ge::detail::SurfaceClass::unknown;
  float light[3], st[2];
  // A rocket goes off up to 13 units short of the face it met: looked for a step on as well.
  if (!face_hit(m.bsp.map, from, at, &texture, &n, &sc, light, st, &on, behind) &&
      !face_hit(m.bsp.map, from, sh::mad(at, kShortU, dir), &texture, &n, &sc, light, st, &on,
                behind))
    return false;
  engine_dir(n, normal);
  *off_m =
      std::abs((on.x - at.x) * n.x + (on.y - at.y) * n.y + (on.z - at.z) * n.z) * ge::bsp::kUnitM;
  return true;
}

bool surface_near(const LoadedMap& m, const sh::Vec3f& at, double normal[3], double* off_m) {
  if (m.bsp.world.models.empty()) {  // brushes: the nearest face a few units off along an axis
    // A curved wall is met from its back as well, by the line that comes out of it: a face met from
    // the front goes before every one met from behind, or a blast would stand inside the wall.
    bool found = false, found_behind = false;
    for (int axis = 0; axis < 3; ++axis)
      for (const float sign : {-1.0f, 1.0f}) {
        const sh::Vec3f dir = {axis == 0 ? sign : 0.0f, axis == 1 ? sign : 0.0f,
                               axis == 2 ? sign : 0.0f};
        double n[3], off = 0;
        bool behind = false;
        if (!brush_face_near(m, at, dir, kNearSurfaceU, n, &off, &behind)) continue;
        if (found && (behind != found_behind ? behind : off >= *off_m)) continue;
        found = true;
        found_behind = behind;
        *off_m = off;
        std::copy(n, n + 3, normal);
      }
    return found;
  }
  const sh::Hull& hull = m.bsp.world.models[0].hulls[0];
  float best = 1;
  for (int axis = 0; axis < 3; ++axis)
    for (const float sign : {-1.0f, 1.0f}) {
      sh::Vec3f to = at;
      (axis == 0 ? to.x : axis == 1 ? to.y : to.z) += sign * kNearSurfaceU;
      const sh::HullTrace tr = sh::trace_hull(hull, at, to);
      if (tr.startsolid || tr.fraction >= best) continue;
      best = tr.fraction;
      const sh::Vec3f& n = tr.plane.normal;
      engine_dir(n, normal);
      const float across = std::abs(axis == 0 ? n.x : axis == 1 ? n.y : n.z);
      *off_m = best * kNearSurfaceU * across * ge::bsp::kUnitM;
    }
  return best < 1;
}

// The surface a missile flying into `at` (map units) struck: the nearest missile of a frame ago
// within kStruckU, the line on along its flight from the blast for kNearSurfaceU; its normal
// (engine axes) and how far off it the blast is (m). False for none (a grenade at rest, an air
// burst).
bool struck_along(const LoadedMap& m, const std::unordered_map<int, FxState::Flight>& flights,
                  const sh::Vec3f& at, double normal[3], double* off_m) {
  const FxState::Flight* best = nullptr;
  float nearest = kStruckU * kStruckU;
  for (const auto& [e, f] : flights) {
    const float dx = f.at.x - at.x, dy = f.at.y - at.y, dz = f.at.z - at.z;
    const float d2 = dx * dx + dy * dy + dz * dz;
    if (d2 < nearest && (f.dir.x != 0 || f.dir.y != 0 || f.dir.z != 0)) {
      nearest = d2;
      best = &f;
    }
  }
  if (best == nullptr) return false;
  if (m.bsp.world.models.empty()) {  // brushes: the face its flight crossed there
    return brush_face_near(m, at, best->dir, kNearSurfaceU, normal, off_m);
  }
  const sh::Hull& hull = m.bsp.world.models[0].hulls[0];
  const sh::Vec3f to = {at.x + best->dir.x * kNearSurfaceU, at.y + best->dir.y * kNearSurfaceU,
                        at.z + best->dir.z * kNearSurfaceU};
  const sh::HullTrace tr = sh::trace_hull(hull, at, to);
  if (tr.startsolid || tr.fraction >= 1) return false;
  engine_dir(tr.plane.normal, normal);
  // How far off the surface it is, not how far along its path: a shallow shot flies on a long way.
  const sh::Vec3f &n = tr.plane.normal, &d = best->dir;
  *off_m =
      tr.fraction * kNearSurfaceU * std::abs(n.x * d.x + n.y * d.y + n.z * d.z) * ge::bsp::kUnitM;
  return true;
}

double floor_under(const LoadedMap& m, const sh::Vec3f& at, const sh::Vec3f& shooter) {
  if (m.bsp.world.models.empty()) return -1e9;
  const sh::Hull& hull = m.bsp.world.models[0].hulls[0];
  const float bx = shooter.x - at.x, by = shooter.y - at.y, bz = shooter.z - at.z;
  const float bl = std::max(std::sqrt(bx * bx + by * by + bz * bz), 1e-3f);
  const sh::Vec3f from = {at.x + bx / bl * 2, at.y + by / bl * 2, at.z + bz / bl * 2};
  const sh::HullTrace tr = sh::trace_hull(hull, from, {from.x, from.y, from.z - kFloorReachU});
  if (tr.startsolid || tr.fraction >= 1) return -1e9;
  return engine_point(tr.endpos).y;
}

int press(FxState& s, const ge::detail::DecalAt& placed) {
  if (!s.receivers) return -1;
  ge::detail::DecalAt d = placed;
  d.variant %= ge::render::kMarkVariants;
  const double at[3] = {d.at.x, d.at.y, d.at.z};
  const int slot = ge::detail::place_decal(s.marks, s.receivers->receivers, d);
  if (slot < 0 || s.marked == nullptr) return slot;
  // The light it lies in: the room's own where the map is lit by it, else the lightmap under it, a
  // luxel of 128 a surface as painted.
  if (s.mark_light.size() < s.marks.capacity) s.mark_light.assign(s.marks.capacity, {1, 1, 1});
  const float p[3] = {static_cast<float>(at[0] / ge::bsp::kUnitM),
                      static_cast<float>(at[2] / ge::bsp::kUnitM),
                      static_cast<float>(at[1] / ge::bsp::kUnitM)};
  float rgb[3];
  std::array<float, 3>& lit = s.mark_light[static_cast<size_t>(slot)];
  const double off[3] = {d.normal.x, d.normal.y, d.normal.z};
  if (s.models != nullptr && s.models->room_light && s.models->room_light(at, off, lit.data()))
    return slot;
  if (ge::bsp::light_below(s.receivers->probe, *s.marked, p, rgb))
    lit = {2 * rgb[0], 2 * rgb[1], 2 * rgb[2]};
  else
    lit = {0.5f, 0.5f, 0.5f};
  return slot;
}

bool turned_own(const FxScene& l, const FxState& s, const HeldBeam& b) {
  return s.on.fake_shaft > 0 && l.own > 0 && b.entity == l.me.entity && l.map != nullptr &&
         !b.grapple && !b.q2_trail && !b.laser && !b.across;
}

void cross_edge(const FxScene& l, HeldBeam& b, const sh::Vec3f& from, const sh::Vec3f& dir) {
  b.edges = 0;
  sh::Vec3f at[2], n[2];
  if (b.was && l.map != nullptr &&
      beam_edge(l.map, from, b.was_dir, dir, l.bodies, b.entity, at, n) == 2) {
    for (int i = 0; i < 2; ++i) {
      put(engine_point(at[i]), b.edge_at[i]);
      engine_dir(n[i], b.edge_n[i]);
    }
    b.edges = 2;
  }
  b.was_dir = dir;
  b.was = true;
}

}  // namespace detail::world_fx

namespace {

constexpr int kArcEntity = -(1 << 22);  // the arc across the player's gun's prongs

// A departing figure's entity in the models drawn: its own, moved out of every real one's way.
constexpr int kLeavingBase = -1000000;

// Whether the shot that flew nearest `at` (map units), within kStruckU, was a grenade.
bool grenade_near(const std::unordered_map<int, FxState::Flight>& flights, const sh::Vec3f& at) {
  const FxState::Flight* best = nullptr;
  float nearest = kStruckU * kStruckU;
  for (const auto& [e, f] : flights) {
    const float dx = f.at.x - at.x, dy = f.at.y - at.y, dz = f.at.z - at.z;
    const float d2 = dx * dx + dy * dy + dz * dz;
    if (d2 < nearest) {
      nearest = d2;
      best = &f;
    }
  }
  return best != nullptr && best->grenade;
}

constexpr float kOverBlastU = 16;  // a blast's floor is looked for from this far over it

// The map's world faces (no sky, no liquid) as the marks' receivers, in engine metres, each
// triangle wound to face the way its face's normal does.
std::shared_ptr<const MarkFaces> receivers_of(const ge::bsp::Map& m) {
  namespace gd = ge::detail;
  if (m.models.empty()) return nullptr;
  auto faces = std::make_shared<MarkFaces>();
  gd::TriMesh& mesh = faces->mesh;
  const ge::bsp::Model& world = m.models[0];
  const uint32_t end = std::min<uint32_t>(world.first_surface + world.surface_count,
                                          static_cast<uint32_t>(m.surfaces.size()));
  for (uint32_t si = world.first_surface; si < end; ++si) {
    const ge::bsp::Surface& sf = m.surfaces[si];
    if (sf.kind == ge::bsp::SurfaceKind::sky || sf.kind == ge::bsp::SurfaceKind::liquid) continue;
    if (sf.texture < m.textures.size() &&
        (m.textures[sf.texture].sky || m.textures[sf.texture].liquid != ge::bsp::Liquid::none))
      continue;
    for (uint32_t t = 0; t + 2 < sf.count; t += 3) {
      gd::Vec3 c[3];
      for (int k = 0; k < 3; ++k) {
        double e[3];
        ge::bsp::to_engine(m.vertices[m.indices[sf.first + t + k]].pos, e);
        c[k] = {e[0], e[1], e[2]};
      }
      double n[3];
      ge::bsp::to_engine(m.vertices[m.indices[sf.first + t]].nrm, n);
      const gd::Vec3 front = gd::cross(gd::sub(c[1], c[0]), gd::sub(c[2], c[0]));
      if (front.x * n[0] + front.y * n[1] + front.z * n[2] < 0) std::swap(c[1], c[2]);
      for (const gd::Vec3& v : c) {
        mesh.idx.push_back(static_cast<uint32_t>(mesh.pos.size()));
        mesh.pos.push_back(v);
      }
      mesh.tag.push_back(
          static_cast<uint16_t>(std::min<uint32_t>(sf.texture, 0xffff)));  // its texture
    }
  }
  faces->receivers = gd::bin_receivers(mesh, 1);  // points into faces->mesh, kept beside it
  faces->probe = ge::bsp::make_light_probe(m);
  return faces;
}

}  // namespace

void warp_dust(const Warp& w, const fx::Dust& d, double was, double age, uint32_t seed,
               fx::Particles* out) {
  if (w.arriving) {
    static const fx::Landing kLanding(arrival_time);
    fx::dust_in(d, was, age, kLanding, seed, out);
    return;
  }
  fx::dust_off(d, warp_shown(w, std::max(was, 0.0)), warp_shown(w, age), seed, out);
}

fx::Dust player_dust(const sh::Vec3f& origin, const sh::Vec3f& angles, int entity, bool pitch_up) {
  fx::Dust d;
  const ge::camera::Vec3 at = engine_point(origin);
  put(at, d.at);
  const float ang[3] = {angles.x, angles.y, angles.z};
  models::rotation_of(ang, pitch_up, d.rotation);
  const double yaw = double(angles.y) * 3.14159265358979323846 / 180;
  const ge::camera::Vec3 ahead = engine_point(
      {origin.x + float(64 * std::cos(yaw)), origin.y + float(64 * std::sin(yaw)), origin.z});
  double f[3] = {ahead.x - at.x, 0, ahead.z - at.z};
  const double fl = std::sqrt(f[0] * f[0] + f[2] * f[2]);
  for (double& c : f) c = fl > 0 ? c / fl : 0;
  if (fl == 0) f[2] = 1;
  for (int k = 0; k < 3; ++k) {
    d.facing[k] = f[k];
    d.wind[k] = -f[k];
  }
  d.low = kBoxLowUnits * ge::bsp::kUnitM;
  d.high = (kBoxHighUnits - 4) * ge::bsp::kUnitM;  // the head's top, under the box's
  // The sweep: ahead and up, so the face and the head lead.
  constexpr double kAhead = 0.894427191, kUp = 0.447213595;
  for (int k = 0; k < 3; ++k) d.warp.axis[k] = float(f[k] * kAhead + (k == 1 ? kUp : 0));
  d.warp.low = float(-d.half_depth * kAhead + d.low * kUp);
  d.warp.high = float(d.half_depth * kAhead + d.high * kUp);
  d.warp.seed = float(uint32_t(entity) % 16u) * 1.37f;
  return d;
}

ge::render::MorphWarp built_warp(double age_s, const fx::Dust& d, float flakes) {
  ge::render::AssembleLook look;
  look.body_s = kBuiltS;
  look.flakes = flakes;
  return ge::render::assemble_body(look, age_s, float(d.low), float(d.high), d.warp.seed);
}

void building_light(double age_s, const Placed& m, FxFrame& out) {
  constexpr double kBright = 3, kReachM = 3.5;
  const ge::render::AssembleLook look;
  const double glow = double(ge::render::assemble_glow(look, age_s));
  if (glow <= 0) return;
  effects::Light l;
  put(engine_point(m.origin), l.pos);
  l.radius = kReachM;
  l.entity = m.entity;  // he glows of himself
  for (int k = 0; k < 3; ++k) l.colour[k] = kBright * glow * double(look.glow[k]);
  out.lights.push_back(l);
}

FxSwitches fx_switches(const look::Picture& picture) {
  FxSwitches s;
  s.lerp.frames = picture.lerp_models;
  s.lerp.moves = picture.lerp_move != 0;
  s.gibs_hidden = picture.gib_filter;  // cl_gibfilter (Quake II's cl_gibs 0)
  s.muzzle_flash = picture.muzzle_flash;
  s.signs = picture.overhead;
  s.q2 = picture.q2fx;  // Quake II's cl_disable_particles, cl_dlight_hacks ...
  s.fake_shaft = std::clamp(picture.fake_shaft, 0.0, 1.0);
  if (look::look_of(picture) == look::Look::classic) return s;
  s.muzzles = picture.ce.muzzles;
  const ge::classic::Replacement* blast =
      ge::classic::replacement_of(kEffectModels[size_t(EffectModel::explosion)]);
  s.explosions = picture.ce.explosions && blast != nullptr && blast->effect == "explosion";
  s.explosions_bend = picture.explosions_bend;
  s.smoke_speed = picture.smoke_speed;
  s.trails = picture.ce.trails;
  s.beams = picture.ce.beams;
  s.hits = picture.ce.hits;
  s.decals = picture.ce.decals;
  s.warps = picture.ce.warps;
  s.flakes = picture.particles ? 1.0f : 0.0f;
  s.arrival = picture.ce.warps ? std::clamp(picture.arrival, 0.0, 1.0) : 0;
  s.flares = picture.ce.flares;
  s.bubbles = picture.ce.bubbles;
  s.monsters = picture.ce.monsters;
  s.powerups = picture.ce.powerups;
  s.blood = picture.ce.blood;
  s.blood_life_s = picture.blood_time > 0 ? picture.blood_time : -1;
  s.blood_amount = std::clamp(picture.blood_amount, 0.0, 3.0);
  s.blood_gibs = std::clamp(picture.blood_gibs, 0.0, 2.0);
  s.ragdolls = picture.ce.ragdolls;
  s.respawns = picture.ce.respawns;
  s.shells = picture.ce.shells;
  s.own_things = picture.own_things;
  return s;
}

void step_fx(const Listen& l, const ViewState& v, FxState& s, double t, double dt, FxFrame& out) {
  GE_ZONE("fx");
  thread_local FxScene scene;
  fx_scene(l, v, scene);
  step_fx(scene, s, t, dt, out);
}

// The models a frame draws: each eased between the server's frames (r_lerp_models), a carried
// model riding its holder, the items coming back as holograms, the missiles where theirs are
// drawn; the frame's lists emptied and the marks' receivers made once a map.
void step_fx_models(const FxScene& l, FxState& s, double t, FxFrame& out, Placed& self,
                    bool has_self, std::vector<Missile>& missiles) {
  {
    thread_local std::vector<LerpModel> items;
    const auto item_of = [](const Placed& p) {
      return LerpModel{.entity = p.entity,
                       .modelindex = p.modelindex,
                       .frame = p.frame,
                       .warping = p.warp.shown < 1,
                       .origin = p.origin,
                       .angles = p.angles};
    };
    const auto drawn_as = [](Placed& p, const LerpModel& m) {
      p.origin = m.origin;
      p.angles = m.angles;
      p.frame_from = m.frame_from;
      p.frame_f = m.frame_f;
      p.lerp = m.lerp;
    };
    items.resize(out.models.size());
    for (size_t i = 0; i < out.models.size(); i++) items[i] = item_of(out.models[i]);
    // His own entity among the models already (a recording's player seen from behind): that one's
    // track is his, never two of one entity.
    size_t own_item = items.size();
    if (has_self) {
      for (size_t i = 0; i < items.size(); i++)
        if (items[i].entity == self.entity) own_item = i;
      if (own_item == items.size()) items.push_back(item_of(self));
    }
    lerp_models(s.lerp, items, t, l.clock, s.on.lerp);
    for (size_t i = 0; i < out.models.size(); i++) drawn_as(out.models[i], items[i]);
    if (has_self) drawn_as(self, items[own_item]);
    // A carried model rides its holder: the holder's drawn place and frames (it follows it).
    for (size_t i = 1; i < out.models.size(); i++) {
      Placed& c = out.models[i];
      const Placed& h = out.models[i - 1];
      if (c.entity < kCarriedEntity || h.entity != c.entity - kCarriedEntity) continue;
      c.origin = h.origin;
      c.angles = h.angles;
      c.frame_from = h.frame_from;
      c.frame_f = h.frame_f;
      c.lerp = h.lerp;
    }
  }
  // r_respawns: each item about to come back, a blue hologram filling in where it will lie.
  if (s.on.respawns)
    for (const Returning& r : l.returning) {
      const ge::classic::HologramLook h = ge::classic::hologram_look(r.in_s, t);
      if (h.shown) out.models.push_back(hologram_of(r.item, h));
    }
  // The missiles where their models are drawn, so a trail and a glow ride the drawn rocket; the
  // player's own from the gun he holds (own_shots.hpp), model and trail alike.
  begin_own_shots(l, s);
  missiles.assign(l.missiles.begin(), l.missiles.end());
  if (l.game_fx->shots_enhanced_only && !s.on.trails)  // its own trails
    std::erase_if(missiles, [](const Missile& m) { return !m.worn; });
  const bool ride = l.clock.moves && s.on.lerp.moves;
  for (Missile& m : missiles) {
    Placed* model = nullptr;
    for (Placed& p : out.models)
      if (p.entity == m.entity) {
        model = &p;
        break;
      }
    if (ride && model != nullptr) m.origin = model->origin;
    const sh::Vec3f drawn = own_shot_at(s.own_shots, m.entity, m.origin, &m.yaw);
    if (model != nullptr)
      model->origin = ride ? drawn : own_shot_at(s.own_shots, m.entity, model->origin);
    m.origin = drawn;
  }
  out.births.clear();
  out.liquid_hits.clear();
  out.strikes.clear();
  out.portals.clear();
  out.trails.clear();
  out.trail_lines.clear();
  out.orbs.clear();
  out.creatures.clear();
  out.cases.clear();
  out.globes.clear();
  out.gusts.clear();
  out.launches.clear();
  out.areas = l.areas;
  for (size_t k = 0; k < out.light_styles.size();
       k++)  // assigned in place: no allocation once warm
    out.light_styles[k] = k < l.light_styles.size() ? std::string_view(l.light_styles[k]) : "";
  out.lights.clear();
  out.puffs.clear();
  out.flames.clear();
  out.beams.clear();
  out.sounds.clear();
  // The marks' receivers, made once a map (r_decals).
  const ge::bsp::Map* faces = l.map ? &l.map->bsp.map : nullptr;
  if ((s.on.decals || s.on.blood || s.on.shells) && faces != s.marked) {
    s.marked = faces;
    s.receivers = faces != nullptr ? receivers_of(*faces) : nullptr;
    s.marks = ge::detail::make_pool(kMarks);
    s.gib_pieces.clear();  // a burst's blood waiting on the old map's faces
    s.gib_landing.clear();
    s.gib_drips.clear();
    s.gib_held.clear();
    s.mark_light.assign(kMarks, {1, 1, 1});
  }
  if (!s.on.decals && !s.on.blood && !s.on.shells) {
    s.marked = nullptr;
    s.receivers.reset();
  }
  ge::detail::expire(s.marks, t);  // blood past r_blood_time gives its slot back
}

// What goes off about `p` (world m): the ball a monster threw that ended there this frame, or
// `else_` where none did.
fx::BlastOf thrown_there(const FxState& s, const double p[3], fx::BlastOf else_) {
  constexpr double kNearM = 1.5;
  if (!s.on.monsters) return else_;
  for (const FxState::MonsterFlight& f : s.monster_gone) {
    if (ge::core::hypot3(f.at.x - p[0], f.at.y - p[1], f.at.z - p[2]) >= kNearM) continue;
    if (f.kind == fx::MonsterShot::void_ball) return fx::BlastOf::void_ball;
    if (f.kind == fx::MonsterShot::lava) return fx::BlastOf::lava_ball;
  }
  return else_;
}

void burn_blast(const FxScene& l, FxState& s, const sh::Vec3f& boom, const BlastSays& says,
                double t, FxFrame& out, std::span<const sh::Vec3f> before) {
  double p[3];
  put(engine_point(boom), p);
  // The surface it went off against, if one is within a ball's reach of it: the nearest hit
  // of six lines out of it.
  double normal[3] = {0, 1, 0}, off = 0;
  bool against = l.map && struck_along(*l.map, s.flights, boom, normal, &off);
  if (!against) against = l.map && surface_near(*l.map, boom, normal, &off);
  const size_t first = s.blasts.size();
  const size_t thrown = out.births.size();
  // A grenade's (by the game's word, else by the grenade that flew nearest it) burns less
  // than a rocket's.
  const fx::BlastOf of =
      says.known
          ? says.of
          : thrown_there(
                s, p, grenade_near(s.flights, boom) ? fx::BlastOf::grenade : fx::BlastOf::common);
  fx::blast(p, against ? normal : nullptr, sent_seed(before, boom), t, &s.blasts, &out.births, of,
            room_feeler(l, s, p));
  const bool wet =
      !says.no_ball && blast_under_water(l, s, s.blasts[first], against ? normal : nullptr, t, out);
  if (says.no_specks || wet) out.births.resize(thrown);
  // What it throws that falls meets what the frame draws (the pool collides); one flung out of
  // the view has the floor under the blast to come down on, and hops there.
  if (l.map) {
    // From a little over the blast (it goes off just inside what it struck, a floor's top),
    // down through the world and its brush entities (a lift's floor is one).
    const sh::Vec3f over = {boom.x, boom.y, boom.z + kOverBlastU};
    double floor_y = floor_under(*l.map, over, {over.x, over.y, over.z + kNearSurfaceU});
    if (l.server) {
      const sh::HullTrace tr =
          sh::trace_move(*l.server, over, {0, 0, 0}, {0, 0, 0},
                         {over.x, over.y, over.z - kFloorReachU}, sh::kTraceNoMonsters, -1);
      if (!tr.startsolid && tr.fraction < 1) floor_y = std::max(floor_y, engine_point(tr.endpos).y);
    }
    for (size_t i = thrown; i < out.births.size(); ++i) {
      ge::render::Particle& q = out.births[i];
      if (q.fall <= 0.5f || q.floor_y > -1e8f) continue;
      q.floor_y = static_cast<float>(floor_y);
      if (q.bounce <= 0) q.bounce = ge::render::kSurfaceBounce;
    }
  }
  // The crater it tears out of the surface it went off against, burnt black round it.
  if (against) {
    const ge::camera::Vec3 on = {p[0] - normal[0] * off, p[1] - normal[1] * off,
                                 p[2] - normal[2] * off};
    strike_blast_mark(l, s, s.blasts[first], boom, map_point(on), out);
  }
  if (!wet) s.mains.push_back(s.blasts[first]);     // its light
  if (says.no_ball || wet) s.blasts.resize(first);  // and no ball of fire
}

// How hard a blast of kind `of` is felt by the eyes near it (v_jolt).
BlastFeel blast_feel(fx::BlastOf of) {
  switch (of) {
    case fx::BlastOf::plasma:
      return BlastFeel::none;
    case fx::BlastOf::big:
    case fx::BlastOf::huge:
    case fx::BlastOf::great_plasma:
      return BlastFeel::great;
    default:
      return BlastFeel::common;
  }
}

// The explosions: a burst once, then a light while it fades.
void step_fx_blasts(const FxScene& l, FxState& s, double t, FxFrame& out) {
  if (l.explosions.size() < s.explosions_seen) {  // a new map
    s.explosions_seen = 0;
    s.lit.clear();
    s.sparked.clear();
    s.last.clear();
    s.blasts.clear();
    s.mains.clear();
    s.wet_flashes.clear();
    s.flights.clear();
    s.launched.clear();
    s.haze.clear();
    s.wall_colours.clear();
    s.wounds.clear();
    s.wound_health.clear();
    s.dropping.clear();
    s.treads.clear();
    s.marked = nullptr;
    s.beams.clear();
    s.lent_shots.clear();
    s.lent_bolts.clear();
    s.lent_told = false;
    s.game_fx.reset();
  }
  for (; s.explosions_seen < l.explosions.size(); s.explosions_seen++) {
    const uint8_t said =
        s.explosions_seen < l.explosion_codes.size() ? l.explosion_codes[s.explosions_seen] : 0;
    const bool worn = l.game_fx->shots_enhanced_only && (said & kWornBlast) != 0;
    const ge::camera::Vec3 at = engine_point(l.explosions[s.explosions_seen]);
    // The game's word on it by its kind: its specks or its ball left out, what it burns as.
    const uint8_t code = worn ? said & ~kWornBlast : said;
    const FxModule& own = l.game_fx->shots_enhanced_only && !worn ? *l.game_fx : *l.arms_fx;
    BlastSays says;
    own.blast_says(s, l, code, says);
    if (s.jolt != nullptr) {
      std::optional<BlastFeel> feel;
      if (s.explosions_seen < l.explosion_told.size())
        feel = l.explosion_told[s.explosions_seen].feel;
      blast_on(*s.jolt, at, feel ? *feel : blast_feel(says.known ? says.of : says.felt));
    }
    if (l.game_fx->shots_enhanced_only && !worn && !s.on.explosions) continue;  // its own blasts
    double p[3];
    put(at, p);
    s.blows.push_back(blast_blow(p, t));  // what pushes a dead body (v_ragdoll)
    if (s.on.trails) out.gusts.push_back({p[0], p[1], p[2]});
    out.portals.blasts.push_back({p[0], p[1], p[2]});
    const bool no_specks = says.no_specks;
    const bool no_ball = says.no_ball;
    if (s.on.explosions) {
      burn_blast(l, s, l.explosions[s.explosions_seen], says, t, out,
                 l.explosions.first(s.explosions_seen));
    } else if (take_lent_blast(l, s, l.explosions[s.explosions_seen],
                               s.explosions_seen < l.explosion_told.size()
                                   ? l.explosion_told[s.explosions_seen]
                                   : ToldWord{},
                               out) ||
               own.classic_blast(s, code, l.explosions[s.explosions_seen], p, no_specks, t, out)) {
      // the lending game's, or the game's own: its specks, its ball or burst and its light
    } else if (no_specks || !throw_scripted(s, "explosion", p, kUpWay, 1, -1e9, t, out)) {
      if (!no_specks) fx::explosion(p, s.seed++, first_shades(s), &out.births);
      s.lit.push_back({at, t, l.explosions[s.explosions_seen], no_ball});  // its light, its sprite
    }
    if (s.on.blood) blast_blood(l, s, l.explosions[s.explosions_seen], t, out);
  }
}

void fx_begin_within(const FxScene& l, FxState& s) {
  s.explosions_seen = l.explosions.size();
  s.effects_seen = l.effects.size();
  s.blows_seen = l.blows.size();
  s.bonuses_seen = l.bonuses;
  s.warps = WarpWatch{};
  for (const Body& b : l.bodies) s.warps.last[b.entity] = b;
}

// How `m`, arriving by `w`, is drawn at `t`: swept in with the dust, or built of its own flakes.
ge::render::MorphWarp arriving_warp(const FxState& s, const Warp& w, const Placed& m, double t,
                                    bool pitch_up) {
  const fx::Dust d = player_dust(m.origin, m.angles, m.entity, pitch_up);
  if (w.way == WarpWay::built) {
    return built_warp(t - w.t0, d, s.on.flakes);
  }
  ge::render::MorphWarp warp = d.warp;
  warp.shown = float(warp_shown(w, t));
  return warp;
}

// The players' warps: who arrived and who left, the local player placed as the world would,
// the teleport's fog or the warp's dust.
void step_fx_warps(const FxScene& l, FxState& s, double t, double dt, FxFrame& out,
                   const Placed& self, bool has_self) {
  // The players' warps: who arrived and who left, from where each entity is now.
  s.bodies.assign(l.bodies.begin(), l.bodies.end());
  s.began.clear();
  watch_warps(s.warps, s.bodies, t, dt, s.began);
  for (const Warp& w : l.game_warps) start_warp(s.warps, w.entity, w.at, w.arriving, t, s.began);
  portal_warps(l, s, out);
  const int own = l.own;  // the local player's entity (0: none)
  out.has_self = false;
  // A player as the window places him (the local player's own too, never drawn).
  const auto placed_of = [&](int e) { return l.placed_of ? l.placed_of(e) : Placed{}; };
  const bool pitch_up = s.models == nullptr || s.models->alias_pitch_up;
  // The local player, as the world would place him: unseen in his own eyes, his shadow still his.
  if (has_self) {
    out.self = self;
    out.has_self = true;
  }
  // r_warps off (or the classic look): the original. The figure is there or gone at once, and
  // each end of the warp flashes the teleport's fog, the campaign's program throwing its own.
  if (!s.on.warps) {
    if (!l.campaign && !l.game_fx->own_arrivals) {  // a game that throws its own (Quake II's)
      for (const Warp& w : s.began) {
        double p[3];
        put(engine_point(w.at), p);
        fx::teleport_splash(p, s.seed++, first_shades(s), &out.births);
      }
    }
    s.leaving.clear();
    s.seen.clear();
    out.held_shown = 1;
    out.arrival_s = -1;
    out.held_built_s = -1;
  } else {
    for (const Warp& w : s.began) {
      if (w.arriving) continue;
      // Leaving: the figure as it was drawn last frame, where it stood (the local player's own is
      // not drawn: his ash alone).
      const auto was = s.seen.find(w.entity);
      FxState::Leaving& g = s.leaving[w.entity];
      g.drawn = was != s.seen.end();
      g.figure = g.drawn ? was->second : placed_of(w.entity);
      g.figure.origin = w.at;
      if (s.models == nullptr || !body_triangles(*s.models, g.figure, t, g.skin)) g.skin.clear();
      g.dust = player_dust(w.at, g.figure.angles, w.entity, pitch_up);
    }
    s.seen.clear();
    for (Placed& m : out.models) {
      if (m.entity < 1 || m.entity > int(sh::kMaxClients)) continue;
      s.seen[m.entity] = m;
      if (const Warp* w = arrival_of(s.warps, m.entity); w != nullptr && warp_shown(*w, t) < 1)
        m.warp = arriving_warp(s, *w, m, t, pitch_up);
    }
    // A game's own figures (Quake III Arena's) come into being the same way, drawn by the game.
    for (Placed& m : out.game_bodies) {
      if (const Warp* w = arrival_of(s.warps, m.entity); w != nullptr && warp_shown(*w, t) < 1)
        m.warp = arriving_warp(s, *w, m, t, pitch_up);
    }
    out.held_shown = 1;  // his own weapon is never warped: he fights on at once
    // His own arrival's warp of the whole view, in the colour of the pack's teleport fog (its
    // specks' brightest, 7..14), made as bright as a colour goes.
    out.arrival_s = -1;
    out.held_built_s = -1;
    for (const Warp& w : s.warps.live)
      if (w.arriving && own > 0 && w.entity == own) {
        if (t - w.t0 < kArriveS) out.arrival_s = t - w.t0;
        if (w.way == WarpWay::built) out.held_built_s = t - w.t0;
      }
    if (out.arrival_s >= 0) {
      if (const std::vector<uint8_t>& fog = first_shades(s); fog.size() >= 768) {
        const size_t i = size_t{14} * 3;
        const double hi = std::max({fog[i], fog[i + 1], fog[i + 2], uint8_t{1}});
        for (int k = 0; k < 3; ++k) out.arrival_tint[k] = fog[i + size_t(k)] / hi;
      } else {
        for (double& c : out.arrival_tint) c = 1;
      }
    }
    for (const Warp& w : s.warps.live) {
      const double age = t - w.t0, was = w.t0 >= t ? -1 : std::max(t - dt - w.t0, 0.0);
      if (w.way == WarpWay::water) continue;  // the splash hides him
      if (w.arriving && w.way == WarpWay::built) {
        building_light(t - w.t0, placed_of(w.entity), out);
        continue;  // his flakes are his figure's own
      }
      if (w.arriving) {
        // His own arrival throws no ash: it would gather before his eyes as he must aim.
        if (w.entity == own) continue;
        // Onto his body as it stands now.
        const Placed m = placed_of(w.entity);
        fx::Dust d = player_dust(m.origin, m.angles, w.entity, pitch_up);
        if (s.models != nullptr && body_triangles(*s.models, m, t, s.skin)) d.skin = s.skin;
        warp_dust(w, d, was, age, s.seed++, &out.births);
        continue;
      }
      const auto leaving = s.leaving.find(w.entity);
      if (leaving == s.leaving.end()) continue;
      const FxState::Leaving& g = leaving->second;
      fx::Dust d = g.dust;
      d.skin = g.skin;
      warp_dust(w, d, was, age, s.seed++, &out.births);
      if (!g.drawn) continue;
      Placed m = g.figure;
      m.entity = kLeavingBase - w.entity;
      m.warp = g.dust.warp;
      m.warp.shown = float(warp_shown(w, t));
      out.models.push_back(m);
    }
    std::erase_if(s.leaving, [&](const auto& kv) {
      return std::none_of(s.warps.live.begin(), s.warps.live.end(),
                          [&](const Warp& w) { return w.entity == kv.first && !w.arriving; });
    });
  }
}

void step_fx(const FxScene& l, FxState& s, double t, double dt, FxFrame& out) {
  if (std::exchange(s.begin_within, false)) fx_begin_within(l, s);
  out.models = l.models;
  out.game_bodies = l.game_bodies;
  out.own_entity = l.own;
  out.own_steps = l.own_steps;
  out.hand_tip_drawn = false;  // until the hand is drawn (hand_fx)
  out.lent_hand = {};          // until it is lent (lent_hand.hpp)
  out.own_powers = 0;          // and told with it
  out.lent_hits.clear();
  out.whole = l.server != nullptr;
  // The local player as the world would place him: unseen in his own eyes, his shadow still his
  // (and his figure from behind). Drawn between frames with the rest, so his shadow lies under
  // the eye the picture is drawn from (present.cpp's, one server frame behind) and his limbs flow.
  Placed self;
  const bool has_self =
      l.own > 0 && !l.me.dead && l.placed_of && (self = l.placed_of(l.own)).modelindex > 0;
  out.has_own = l.own > 0 && l.placed_of && (out.own = l.placed_of(l.own)).modelindex > 0;
  out.own_dead = l.own > 0 && l.me.dead;
  thread_local std::vector<Missile> missiles;
  out.held = s.held;
  step_fx_models(l, s, t, out, self, has_self, missiles);
  claim_server_gibs(l, s, t, out);
  step_fx_flights(l, s, t, dt, out, missiles);
  step_fx_blasts(l, s, t, out);
  step_fx_warps(l, s, t, dt, out, self, has_self);
  // His own body seen from his eyes (v_body): the self cut at the neck, facing the look.
  out.body = l.body;
  if (l.body.on && out.has_self) out.models.push_back(own_body_figure(out.self, l.body));
  step_fx_effects(l, s, t, out);
  step_lent_shots(l, s, t, out);
  step_fx_creatures(l, s, t, out);
  step_fx_fire(l, s, t, dt, out);
  step_fx_lights(l, s, t, dt, out);
  step_fx_portals(s, t, missiles, out);
  thread_local std::vector<SignedPlayer> signed_players;
  signed_players = l.signed_players;
  if (!l.prints.empty()) hear_calls(s.calls, l.prints, l.print_levels, l.sign_s, signed_players);
  place_signs(signed_players, out.models, l.own, l.sign_s, l.carriers, s.on.signs, out.signs);
  own_shots_end(s.own_shots);
}

sh::Vec3f moved_with_eye(const sh::Vec3f& p, const ge::camera::Pose& from,
                         const ge::camera::Pose& to) {
  const float map[3] = {p.x, p.y, p.z};
  double at[3];
  ge::bsp::to_engine(map, at);
  float held[3];
  ge::viewmodel::world_to_view(from, at, held);
  ge::viewmodel::view_to_world(to, held, at);
  const double u = 1 / ge::bsp::kUnitM;
  return {float(at[0] * u), float(at[2] * u), float(at[1] * u)};
}

void carry_own_muzzle(FxState& s, const ge::camera::Pose& eye) {
  if (s.muzzle_eye_known) {
    if (s.own_shots.has_muzzle) {
      s.own_shots.muzzle = moved_with_eye(s.own_shots.muzzle, s.muzzle_eye, eye);
      for (sh::Vec3f& tip : s.own_shots.tips) tip = moved_with_eye(tip, s.muzzle_eye, eye);
    }
    if (s.gun_end.drawn) s.gun_end.at = moved_with_eye(s.gun_end.at, s.muzzle_eye, eye);
  }
  s.muzzle_eye_was = s.muzzle_eye_known ? s.muzzle_eye : eye;
  s.muzzle_eye = eye;
  s.muzzle_eye_known = true;
}

void begin_own_shots(const FxScene& l, FxState& s) {
  const double u = 1 / ge::bsp::kUnitM;
  carry_own_muzzle(s, l.pose);
  const ge::camera::Vec3 f = ge::camera::look_forward(l.pose.yaw, l.pose.pitch);
  const sh::Vec3f eye = {float(l.pose.eye.x * u), float(l.pose.eye.z * u), float(l.pose.eye.y * u)};
  const sh::Vec3f forward = {float(f.x), float(f.z), float(f.y)};
  // The modern look with r_viewmodel_shots: from the muzzle the hand drew (hand_fx gives it).
  if (s.held != nullptr && l.own > 0 && !s.held->classic && s.held->shots) {
    own_shots_toward(s.own_shots, eye, forward);
    return;
  }
  sh::Vec3f shift{0, 0, 0};  // r_viewmodel_shots 0 in the modern look: where the game has them
  if (s.held != nullptr && l.own > 0 && (s.held->classic || s.held->shots)) {
    double units[3];
    view::gun_shift_units(*s.held, view::gun_lens_k(*s.held, l.pose.fov_y), units);
    const float v[3] = {float(units[0]), float(units[1]), float(units[2])};
    const float none[3] = {0, 0, 0};
    double at[3], eye_m[3];
    ge::viewmodel::view_to_world(l.pose, v, at);  // the view's axes, here in units
    ge::viewmodel::view_to_world(l.pose, none, eye_m);
    shift = {float(at[0] - eye_m[0]), float(at[2] - eye_m[2]), float(at[1] - eye_m[1])};
  }
  own_shots_begin(s.own_shots, shift, eye, forward);
}

bool load_held_fire(HeldFire& f, std::string* error, std::span<const std::string_view> at_eye) {
  if (at_eye.empty()) {
    std::vector<const view::WeaponLook*> eight;
    for (const view::WeaponLook& look : view::weapon_looks()) eight.push_back(&look);
    return load_held_fire(f, error, eight);
  }
  std::vector<fx::FireRow> rows;
  f.ejects.clear();
  for (const std::string_view name : at_eye) {
    f.ejects.push_back(held_ejection(name));
    const ge::classic::ClassicFire* c = ge::classic::classic_fire_of(name);
    rows.push_back(c != nullptr ? fx::FireRow{c->muzzle, c->knobs} : fx::FireRow{});
  }
  return fx::fire_looks(rows, 1.0, f.looks, error);
}

bool load_held_fire(HeldFire& f, std::string* error,
                    std::span<const view::WeaponLook* const> looks) {
  std::vector<fx::FireRow> rows;
  f.ejects.clear();
  for (const view::WeaponLook* look : looks) {
    f.ejects.push_back(look != nullptr ? own_ejection(look->name) : nullptr);
    rows.push_back(look != nullptr ? fx::FireRow{look->muzzle, look->muzzle_knobs} : fx::FireRow{});
  }
  return fx::fire_looks(rows, view::kBuiltScale, f.looks, error);
}

void fire_held(HeldFire& f, const view::HandFrame& hand, bool on, double now_s, FxFrame& out) {
  const auto w = static_cast<size_t>(hand.weapon);
  const ge::render::MuzzleLook* look = on && w < f.looks.size() ? &f.looks[w] : nullptr;
  ge::render::MuzzlePose pose;
  for (int k = 0; k < 3; ++k) {
    pose.at[k] = hand.muzzle_at[k];
    pose.dir[k] = hand.muzzle_dir[k];
    pose.up[k] = hand.muzzle_up[k];
  }
  fx::step_muzzle(f.shots, look, hand.fired && hand.drawn, pose, now_s, &out.births, &out.puffs,
                  &out.flames);
  for (HeldFire::Left& l : f.left) l.drawn = false;
  for (HeldBeam& b : out.beams) {
    if (b.entity != out.own_entity) continue;
    if (!b.q2_trail) {  // held: it follows the muzzle
      if (hand.drawn)
        for (int k = 0; k < 3; ++k) b.shot.from[k] = hand.muzzle_at[k];
      continue;
    }
    auto it = std::find_if(f.left.begin(), f.left.end(),
                           [&b](const HeldFire::Left& l) { return l.seed == b.shot.seed; });
    if (it == f.left.end()) {
      if (!hand.drawn) continue;  // no gun to leave: the line as the server sent it
      f.left.push_back({b.shot.seed, {hand.muzzle_at[0], hand.muzzle_at[1], hand.muzzle_at[2]}});
      it = f.left.end() - 1;
    }
    it->drawn = true;
    for (int k = 0; k < 3; ++k) b.shot.from[k] = it->from[k];
  }
  std::erase_if(f.left, [](const HeldFire::Left& l) { return !l.drawn; });
  if (!hand.drawn) return;
  // While the player's own bolt is held, an arc crackles across the gun's prongs too, as the
  // classic gun's own flash does: the same bolt from one prong to the other, struck on its own
  // seed; drawn only (the bolt's lights already light the gun).
  if (!hand.arc) return;
  for (size_t i = 0, n = out.beams.size(); i < n; ++i) {
    if (out.beams[i].entity != out.own_entity) continue;
    HeldBeam across = out.beams[i];
    across.entity = kArcEntity;
    across.across = true;
    across.shot.seed ^= 0x5bd1e995u;
    across.shot.lands = false;
    for (int k = 0; k < 3; ++k) {
      across.shot.from[k] = hand.arc_from[k];
      across.shot.to[k] = hand.arc_to[k];
      across.shot.normal[k] = -hand.muzzle_dir[k];
    }
    out.beams.push_back(across);
    return;
  }
}

void place_chain(const sh::Vec3f& from, const sh::Vec3f& to, const Chain& c, ge::core::Rng& roll,
                 int& entity, std::vector<Placed>& out) {
  const sh::Vec3f d = {to.x - from.x, to.y - from.y, to.z - from.z};
  const double len = ge::core::hypot3(d.x, d.y, d.z);
  if (len < (c.fit ? 1e-6 : 1)) return;
  const float yaw = static_cast<float>(std::atan2(d.y, d.x) * 180 / ge::core::kPi);
  const double rise = std::atan2(d.z, std::sqrt(d.x * d.x + d.y * d.y)) * 180 / ge::core::kPi;
  const auto pitch = static_cast<float>(c.pitch_up ? rise : -rise);
  const int n = chain_links(len);
  for (int i = 0; i < n; ++i) {
    Placed seg;
    seg.entity = entity--;
    seg.modelindex = c.modelindex;
    const auto k = static_cast<float>(chain_share(i, n, len, c.fit, c.still));
    seg.origin = {from.x + d.x * k, from.y + d.y * k, from.z + d.z * k};
    seg.angles = {pitch, yaw, c.still ? 0 : static_cast<float>(ge::core::range(roll, 0, 360))};
    seg.no_shadow = c.no_shadow;
    out.push_back(seg);
  }
}

int press_mark(FxState& s, const ge::detail::DecalAt& d) { return press(s, d); }

double map_floor_under(const LoadedMap& m, const sh::Vec3f& at, const sh::Vec3f& from) {
  return floor_under(m, at, from);
}

}  // namespace shooters_edge::client
