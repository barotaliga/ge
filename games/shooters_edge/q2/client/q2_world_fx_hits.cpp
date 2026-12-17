// QUAKE II'S OWN BRANCHES OF THE EFFECT LOOP (client/world_fx.hpp's FxModule::effect, FxStage):
// a round's puff off the face and the blood's puff when the enhanced hits are off, the blood
// cl_disable_particles leaves out, the blaster's and the BFG's landings, the monsters' cables and
// flashes, and the rail as cl_railtrail_type draws it, each thrown where the shared loop asks.
//
// ge:summary Quake II's own hits, blood, landings, cables and rail trail in the effect loop
// ge:keywords q2-effects q2_effect fx-stage fx-hit te_blaster te_blaster2 te_bfg_bigexplosion
// ge:keywords q2_blast_says blast-says te_railtrail cl_railtrail_type cl_disable_particles
// ge:keywords monster-cable monster-flash
// ge:skill render shooter
// ge:test tests/shooters_edge_q2_pack_fx_test.cpp
#include <algorithm>
#include <cmath>

#include "core/num.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/app/monster_fx.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/client/face_hit.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/q2/client/q2_world_fx.hpp"

namespace shooters_edge::client {

namespace fx = shooters_edge::effects;

namespace {

// A map direction as a unit one in the engine's axes (straight up when it has no length).
void unit_engine(const sh::Vec3f& d, double out[3]) {
  const ge::camera::Vec3 v = engine_point(d);
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
  const double n = ge::core::hypot3(out[0], out[1], out[2]);
  for (int k = 0; k < 3; ++k) out[k] = n > 0 ? out[k] / n : 0;
  if (n == 0) out[1] = 1;
}

// The rail trail as `cl_railtrail_type` asks (1 the core, 2 the core and its spiral), from
// `from` to `to` (engine metres), fading over `cl_railtrail_time`.
void rail_trail(FxState& s, int entity, const double from[3], const double to[3], double t) {
  const ge::classic::Q2FxSwitches& q = s.on.q2;
  HeldBeam b;
  b.entity = entity;
  b.q2_trail = true;
  b.shot.born_s = t;
  b.shot.end_s = t;  // let go at once: the whole of its life its fade
  b.shot.seed = s.seed++;
  for (int k = 0; k < 3; ++k) b.shot.from[k] = from[k], b.shot.to[k] = to[k];
  b.seen = t;
  b.trail_fade_s = static_cast<float>(q.rail_time);
  b.trail_m = static_cast<float>(q.core_width * ge::brush::kUnitM);
  ge::classic::q2_colour(q.core_colour, b.trail_rgb);  // an unknown name keeps red
  s.beams.push_back(b);
  if (q.rail_type < 2) return;
  b.trail_radius_m = static_cast<float>(q.spiral_radius * ge::brush::kUnitM);
  b.trail_rgb[0] = 0, b.trail_rgb[1] = 0, b.trail_rgb[2] = 1;
  ge::classic::q2_colour(q.spiral_colour, b.trail_rgb);  // an unknown name keeps blue
  if (b.trail_radius_m > 0) s.beams.push_back(b);
}

// A round's puff off the face (q2_temp_fx.hpp), its smoke and flash with our weapons.
bool puff(const FxHit& h, FxState& s, double t, FxFrame& out) {
  const Effect& e = h.e;
  if (e.q2_specks <= 0) return false;
  const double off_face[3] = {e.way.x, e.way.y, e.way.z};
  fx::q2_specks(h.p, off_face, e.q2_specks, e.colour, 32, true, s.seed++, s.palette, &out.births);
  if (h.l.q2_arms) q2_model_fx(s, e.code, e.at, e.way, t);
  return true;
}

// The puff of blood off the hit (q2_temp_fx.hpp); the gekk's green blood one colour, close to the
// face, as a laser's sparks are laid.
bool blood_puff(const FxHit& h, FxState& s, FxFrame& out) {
  const Effect& e = h.e;
  if (e.q2_specks <= 0) return false;
  const double off_face[3] = {e.way.x, e.way.y, e.way.z};
  const bool green = e.code == 26;
  fx::q2_specks(h.p, off_face, e.q2_specks, e.colour, green ? 8 : 32, !green, s.seed++, s.palette,
                &out.births);
  return true;
}

// The blaster's bolt and the BFG's burst where they land.
bool named(const FxHit& h, FxState& s, double t, FxFrame& out) {
  const Effect& e = h.e;
  const double* p = h.p;
  if (e.name == "te_blaster" && h.l.q2_arms && !s.on.hits) {  // the classic: specks, a flare
    const double off_face[3] = {e.way.x, e.way.y, e.way.z};
    fx::q2_blaster_specks(p, off_face, s.seed++, s.palette, &out.births);
    q2_model_fx(s, 2, e.at, e.way, t);
    return true;
  }
  if (e.name == "te_blaster" || e.name == "te_blaster2") {
    // The bolt landing: yellow sparks; Ground Zero's green bolt's are green.
    fx::blaster_hit(p, s.seed++, &out.births, e.name == "te_blaster2");
    // On a wall: a small glowing mark, the bolt's heat left in it.
    double normal[3], dir[3];
    const ge::detail::SurfaceClass sc = h.at_face(h.eye_map, normal, dir);
    if (*h.on_face && sc != ge::detail::SurfaceClass::sky && sc != ge::detail::SurfaceClass::liquid)
      glow_mark(s, p, normal, fx::kBoltMark, t);
    return true;
  }
  if (e.name == "te_bfg_bigexplosion") {  // the BFG's burst (its blast is an explosion's)
    if (s.on.explosions) fx::bfg_burst(p, s.seed++, &out.births);
    // On a wall (the face seen from the eye at the burst): a large glowing mark, slow to cool.
    double normal[3], dir[3];
    h.at_face(h.eye_map, normal, dir);
    if (*h.on_face) glow_mark(s, p, normal, fx::kEnergyBallMark, t);
    return true;
  }
  return false;
}

// The monsters' cables (a parasite's tongue, a medic's line), their shots leaving, and the rail.
bool trail(const FxHit& h, FxState& s, double t, FxFrame& out) {
  const Effect& e = h.e;
  const ge::camera::Vec3 a = engine_point(e.at), b = engine_point(e.end);
  const double from[3] = {a.x, a.y, a.z}, to[3] = {b.x, b.y, b.z};
  if (const fx::Cable c = fx::cable_of(e.name); c != fx::Cable::none) {
    if (s.on.monsters) {
      fx::monster_cable(c, from, to, s.seed++, t, &out.births);
      fx::Light light;
      if (fx::cable_light(c, to, t, &light)) out.lights.push_back(light);
    } else {
      fx::classic_cable(c, from, to, s.seed++, &out.births);
    }
    return true;
  }
  if (const fx::Flash f = fx::flash_of(e.name); f != fx::Flash::none) {
    FxState::MonsterFlash m;
    const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
    const double len = ge::core::hypot3(d[0], d[1], d[2]);
    for (int k = 0; k < 3; ++k) {
      m.at[k] = from[k];
      m.dir[k] = len > 1e-6 ? d[k] / len : 0;
    }
    m.t = t;
    m.entity = e.entity;
    m.seed = s.seed++;
    m.kind = f;
    m.sparked = false;
    s.monster_flashes.push_back(m);
    return true;
  }
  if (e.name != "te_railtrail") return false;
  SlugLine slug;  // its round's blow is a beam's (ragdolls.hpp's mark_slug_blows)
  for (int k = 0; k < 3; ++k) slug.from[k] = from[k], slug.to[k] = to[k];
  slug.t = t;
  s.slugs.push_back(slug);
  // The rail: a beam and a line circling it (r_beams), or cl_railtrail_type's own.
  if (s.on.q2.rail_type > 0) {
    rail_trail(s, e.entity, from, to, t);
  } else if (s.on.beams) {
    HeldBeam beam;
    beam.entity = e.entity;
    beam.rail = true;
    beam.shot.born_s = t;
    beam.shot.end_s = t + 0.05;
    beam.shot.seed = s.seed++;
    for (int k = 0; k < 3; ++k) {
      beam.shot.from[k] = from[k];
      beam.shot.to[k] = to[k];
    }
    double normal[3], dir[3];
    h.at_face(e.end, normal, dir);
    for (int k = 0; k < 3; ++k) beam.shot.normal[k] = normal[k];
    beam.seen = t;
    s.beams.push_back(beam);
    beam.coil = true;  // and the line circling it
    s.beams.push_back(beam);
    fx::ion_trail(from, to, s.seed++, &out.births);  // its vapour
  } else {
    fx::rail_spiral(from, to, s.seed++, &out.births);  // the classic coil of specks
  }
  // Where it struck a wall (the line run on a little past its end): a small glowing mark.
  const float dx = e.end.x - e.at.x, dy = e.end.y - e.at.y, dz = e.end.z - e.at.z;
  const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
  sh::Vec3f fn{};
  ge::detail::SurfaceClass sc = ge::detail::SurfaceClass::unknown;
  uint32_t texture = 0;
  float light[3] = {-1, -1, -1}, st[2] = {0, 0};
  if (h.map != nullptr && len > 1 &&
      face_hit(*h.map, e.at,
               {e.end.x + dx / len * 8, e.end.y + dy / len * 8, e.end.z + dz / len * 8}, &texture,
               &fn, &sc, light, st)) {
    double normal[3];
    unit_engine(fn, normal);
    glow_mark(s, to, normal, fx::kSlugMark, t);
  }
  return true;
}

}  // namespace

void q2_blast_says(const FxState& s, const FxScene& l, int code, BlastSays& out) {
  // cl_disable_particles and cl_disable_explosions by the kind it is.
  const uint8_t kind = ge::classic::q2_blast_kind(code);
  out.no_specks = ge::classic::q2_no_blast_specks(s.on.q2, kind);
  out.no_ball = ge::classic::q2_no_blast_ball(s.on.q2, kind);
  // With our weapons its code says what it was (a grenade's burns less than a rocket's).
  out.known = l.q2_arms;
  if (out.known) out.of = fx::q2_blast_of(code);
}

void q2_lights_say(const FxState& s, LightsSay& out) {
  const ge::classic::Q2FxSwitches& q = s.on.q2;
  out.blast_reach = (q.light_hacks & 2) != 0 ? 0.5 : 1;  // cl_dlight_hacks 2: half as far
  out.gun_light = (q.light_hacks & 4) == 0;              // 4: no machine gun's, no chain gun's
  out.muzzle_fire = q.muzzle_models;                     // cl_muzzleflashes
  out.stepped = !q.smooth_explosions;                    // cl_smooth_explosions 0: by tenths
}

double q2_blast_age_of(const FxState& s, double age) {
  return ge::classic::q2_blast_age(s.on.q2, age);
}

// cl_muzzlelight_time stretches a gun flash's light's fade.
double q2_muzzle_age_of(const FxState& s, double age) {
  return ge::classic::q2_muzzle_age(s.on.q2, age);
}

bool q2_flight(FlightStage stage, const FxScene& l, FxState& s, const Missile& m,
               const double from[3], const double to[3], double /*t*/, FxFrame& out) {
  switch (stage) {
    case FlightStage::cut: {
      // cl_disable_particles: a grenade's (2), a rocket's (8) or a blaster bolt's (32) trail.
      const int np = s.on.q2.no_particles;
      return (m.grenade && (np & 2) != 0) || (m.rocket && !m.grenade && (np & 8) != 0) ||
             (m.streak && (np & 32) != 0);
    }
    case FlightStage::bolt:  // with our weapons the blaster's orange specks
      if (!l.q2_arms || !m.streak) return false;
      fx::q2_bolt_trail(from, to, s.seed++, s.palette, &out.births);
      return true;
    case FlightStage::rocket: {  // with our weapons thinning smoke, a rocket's fire beside it
      if (!l.q2_arms) return false;
      auto [it, fresh] = s.q2_trails.try_emplace(m.entity, fx::kSqTrailStart);
      fx::q2_trail(from, to, fx::Q2Trail::smoke, it->second, s.seed++, s.palette, &out.births);
      if (!m.grenade) fx::q2_rocket_fire(from, to, s.seed++, s.palette, &out.births);
      return true;
    }
  }
  return false;
}

bool q2_piece_trail(FxState& s, const Placed& m, const double from[3], const double to[3],
                    int& count, FxFrame& out) {
  if (!m.bleeds) return false;
  fx::q2_trail(from, to, m.green_blood ? fx::Q2Trail::green_blood : fx::Q2Trail::blood, count,
               s.seed++, s.palette, &out.births);
  return true;
}

void q2_scene_fx(const FxScene& l, FxState& s, double t, double dt, FxFrame& out) {
  // The flies round a corpse, a cycle from when they are first seen; thrown every frame.
  for (const Placed& m : l.models) {
    if (!m.flies) continue;
    auto [it, fresh] = s.flies_from.try_emplace(m.entity, t);
    if (t >= it->second + fx::kSqFliesCycleS) it->second = t;  // a cycle ended: another starts
    const ge::camera::Vec3 v = engine_point(m.origin);
    const double at[3] = {v.x, v.y, v.z};
    fx::q2_flies(at, t, t - it->second, std::clamp(dt, 1.0 / 240, 0.1), s.palette, &out.births);
  }
}

bool q2_effect(FxStage stage, const FxHit& h, FxState& s, double t, FxFrame& out) {
  switch (stage) {
    case FxStage::puff:
      return puff(h, s, t, out);
    // cl_disable_particles 16 (the gekk's green blood is not its to leave out).
    case FxStage::blood_skip:
      return (s.on.q2.no_particles & 16) != 0 && h.e.code != 26;
    case FxStage::blood_puff:
      return blood_puff(h, s, out);
    case FxStage::named:
      return named(h, s, t, out);
    case FxStage::trail:
      return trail(h, s, t, out);
    case FxStage::blast:  // its blasts come as explosions, drawn by the shared loop
      return false;
  }
  return false;
}

}  // namespace shooters_edge::client
