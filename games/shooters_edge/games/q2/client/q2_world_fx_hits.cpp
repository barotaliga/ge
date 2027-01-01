// QUAKE II'S OWN BRANCHES OF THE EFFECT LOOP (client/effects/world_fx.hpp's FxModule::effect,
// FxStage): a round's puff off the face and the blood's puff when the enhanced hits are off, the
// blaster's and the BFG's landings, the monsters' cables and flashes, each thrown where the shared
// loop asks.
//
// ge:summary Quake II's own hits, blood, landings and cables in the effect loop
// ge:keywords q2-effects q2_effect fx-stage fx-hit te_blaster te_blaster2
// ge:keywords te_bfg_bigexplosion wall_ahead
// ge:keywords q2_blast_says blast-says te_railtrail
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
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/face_hit.hpp"
#include "shooters_edge/games/q2/client/q2_world_fx.hpp"

namespace shooters_edge::client {

namespace fx = shooters_edge::effects;

namespace {

constexpr float kGreenBolt[3] = {0.35f, 1.0f, 0.3f};  // Ground Zero's bolt, what it leaves molten

// A round's puff off the face (q2_temp_fx.hpp), its smoke and flash with our weapons.
bool puff(const FxHit& h, FxState& s, double t, FxFrame& out) {
  const Effect& e = h.e;
  if (e.q2_specks <= 0) return false;
  const double off_face[3] = {e.way.x, e.way.y, e.way.z};
  fx::q2_specks(h.p, off_face, e.q2_specks, e.colour, 32, true, s.seed++, second_shades(s),
                &out.births);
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
  fx::q2_specks(h.p, off_face, e.q2_specks, e.colour, green ? 8 : 32, !green, s.seed++,
                second_shades(s), &out.births);
  return true;
}

// What an energy shot's `round` burns into the wall it landed on.
void burn_wall(const FxHit& h, FxState& s, const ge::render::StrikeRound& round, double t,
               FxFrame& out) {
  Effect hit = h.e;
  hit.kind = EffectKind::impact;
  hit.round = round.id;
  strike_effect(h.l, s, hit, h.eye_map, t, out, &round);
}

// The BFG's ball stops a tenth of a second's flight short of the wall it met (40 units) and bursts
// there: the wall itself, on along the way the ball was flying. False with none in reach.
bool wall_ahead(const FxHit& h, const FxState& s, sh::Vec3f* at) {
  constexpr float kMissU = 24, kLagU = 200;  // off its line, and as far on as it is drawn behind
  constexpr float kStepU = 8;
  constexpr int kSteps = 7;
  if (h.l.map == nullptr) return false;
  for (const auto* flights : {&s.flights, &s.flights_was})
    for (const auto& [id, f] : *flights) {
      const sh::Vec3f d = h.e.at - f.at;
      const float way = f.dir.x * f.dir.x + f.dir.y * f.dir.y + f.dir.z * f.dir.z;
      const float along = d.x * f.dir.x + d.y * f.dir.y + d.z * f.dir.z;
      const sh::Vec3f off = sh::mad(d, -along, f.dir);
      if (way < 0.5f || along < -kMissU || along > kLagU ||
          off.x * off.x + off.y * off.y + off.z * off.z > kMissU * kMissU)
        continue;
      const sh::Vec3f from = sh::mad(h.e.at, -kStepU, f.dir);
      for (int k = 0; k <= kSteps; ++k) {
        const float on = float(k) * kStepU;
        uint32_t texture = 0;
        sh::Vec3f n;
        ge::detail::SurfaceClass surface{};
        float light[3], st[2];
        if (face_hit(h.l.map->bsp.map, from, sh::mad(h.e.at, on, f.dir), &texture, &n, &surface,
                     light, st, at))
          return true;
      }
    }
  return false;
}

// Whether a ball of plasma (our plasma rifle's) is what landed here: one was in flight toward it.
bool plasma_landed(const FxHit& h, const FxState& s) {
  constexpr float kMissU = 24, kLagU = 400;  // off its line, and as far on as it was last drawn
  for (const auto* flights : {&s.flights, &s.flights_was})
    for (const auto& [id, f] : *flights) {
      if (!f.plasma) continue;
      const sh::Vec3f d = h.e.at - f.at;
      const float along = sh::dot(d, f.dir);
      if (along > -kMissU && along < kLagU && sh::length(sh::mad(d, -along, f.dir)) < kMissU)
        return true;
    }
  return false;
}

// The blaster's bolt, our plasma's ball and the BFG's burst where they land.
bool named(const FxHit& h, FxState& s, double t, FxFrame& out) {
  const Effect& e = h.e;
  const double* p = h.p;
  if (e.name == "te_blaster" && h.l.q2_arms && !s.on.hits) {  // the classic: specks, a flare
    const double off_face[3] = {e.way.x, e.way.y, e.way.z};
    fx::q2_blaster_specks(p, off_face, s.seed++, second_shades(s), &out.births);
    q2_model_fx(s, 2, e.at, e.way, t);
    return true;
  }
  if (e.name == "te_blaster" || e.name == "te_blaster2") {
    // On a wall: its scald, glowing as it cools; the green bolt's in its own colour.
    static const ge::render::StrikeRound* const kBolt = ge::render::strike_round("round.bolt");
    static const ge::render::StrikeRound* const kBall = ge::render::strike_round("round.plasma");
    ge::render::StrikeRound round = plasma_landed(h, s) ? *kBall : *kBolt;
    if (e.name == "te_blaster2")
      for (int k = 0; k < 3; ++k) round.glow[k] = kGreenBolt[k];
    burn_wall(h, s, round, t, out);
    return true;
  }
  if (e.name == "te_bfg_bigexplosion") {  // the BFG's burst (its blast is an explosion's)
    // On a wall: a great dish burnt into it, glowing and slow to cool.
    static const ge::render::StrikeRound* const kGreat = ge::render::strike_round("round.great");
    Effect on = e;
    if (!wall_ahead(h, s, &on.at)) return true;  // in the air: its burst alone
    on.kind = EffectKind::impact;
    on.round = kGreat->id;
    strike_effect(h.l, s, on, h.eye_map, t, out, kGreat);
    return true;
  }
  return false;
}

constexpr double kBiteBlood = 0.25;  // a server frame's drink against a round's hit

// The monsters' cables (a parasite's tongue, a medic's line), their shots leaving, and the rail.
bool trail(const FxHit& h, FxState& s, double t, FxFrame& out) {
  const Effect& e = h.e;
  const ge::camera::Vec3 a = engine_point(e.at), b = engine_point(e.end);
  const double from[3] = {a.x, a.y, a.z}, to[3] = {b.x, b.y, b.z};
  if (const fx::Cable c = fx::cable_of(e.name); c != fx::Cable::none) {
    if (s.on.monsters) {
      hold_tether(s, e.entity, c == fx::Cable::drain ? "tether.tongue" : "tether.cable", from, to,
                  t);
      if (c == fx::Cable::drain && s.on.blood && s.on.blood_amount > 0) {  // what it drinks
        fx::BloodHit bite;
        double back[3] = {from[0] - to[0], from[1] - to[1], from[2] - to[2]};
        const double len = std::max(ge::core::hypot3(back[0], back[1], back[2]), 1e-6);
        for (int k = 0; k < 3; ++k) bite.at[k] = to[k], bite.dir[k] = back[k] / len;
        bite.amount = kBiteBlood * s.on.blood_amount;
        bite.floor_y = h.l.map ? map_floor_under(*h.l.map, e.end, e.end) : -1e9;
        fx::blood_spray(bite, s.seed++, &out.births);
      }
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
  SlugLine slug;  // its round's blow is a beam's (fallen_blows.hpp's mark_slug_blows)
  for (int k = 0; k < 3; ++k) slug.from[k] = from[k], slug.to[k] = to[k];
  slug.t = t;
  s.slugs.push_back(slug);
  // The rail: one thread of light and vapour with a bright line wound round it (r_beams).
  static const ge::render::StrandLook* const kRail = ge::render::strand_look("strand.rail");
  if (s.on.beams) {
    const sh::Vec3f root = fired_root(s, e.at, t);
    trail_line(h.l, *kRail, root, e.end, s.seed++, out);
    rail_light(s, root, e.end, t);
  } else {
    fx::rail_spiral(from, to, s.seed++, &out.births);  // the classic coil of specks
  }
  // Where it struck a wall: the slug's hole, white-hot and cooling.
  static const ge::render::StrikeRound* const kSlug = ge::render::strike_round("round.slug");
  strike_map(h.l, s, e.at, e.end, *kSlug, t, out);
  return true;
}

}  // namespace

void q2_blast_says(const FxState& /*s*/, const FxScene& l, int code, BlastSays& out) {
  // Its code says what it was, on any server and in a recording too: a grenade's burns less than a
  // rocket's, the BFG's is plasma, the tracker's is black. A plain one is as the shot that flew
  // nearest it says, unless our weapons fired it.
  const fx::BlastOf of = fx::q2_blast_of(code);
  out.known = l.q2_arms || of != fx::BlastOf::common;
  if (out.known) out.of = of;
  out.felt = of;
}

void q2_lights_say(const FxState& s, LightsSay& out) {
  const ge::classic::Q2FxSwitches& q = s.on.q2;
  out.muzzle_fire = q.muzzle_models;  // cl_muzzleflashes
}

double q2_blast_age_of(const FxState& /*s*/, double age) { return age; }

double q2_muzzle_age_of(const FxState& /*s*/, double age) { return age; }

bool q2_flight(FlightStage stage, const FxScene& l, FxState& s, const Missile& m,
               const double from[3], const double to[3], double /*t*/, FxFrame& out) {
  switch (stage) {
    case FlightStage::cut:  // every trail drawn
      return false;
    case FlightStage::bolt:  // with our weapons the blaster's orange specks
      if (!l.q2_arms || !m.streak) return false;
      fx::q2_bolt_trail(from, to, s.seed++, second_shades(s), &out.births);
      return true;
    case FlightStage::rocket: {  // with our weapons thinning smoke, a rocket's fire beside it
      if (!l.q2_arms) return false;
      auto [it, fresh] = s.q2_trails.try_emplace(m.entity, fx::kSqTrailStart);
      fx::q2_trail(from, to, fx::Q2Trail::smoke, it->second, s.seed++, second_shades(s),
                   &out.births);
      if (!m.grenade) fx::q2_rocket_fire(from, to, s.seed++, second_shades(s), &out.births);
      return true;
    }
  }
  return false;
}

bool q2_piece_trail(FxState& s, const Placed& m, const double from[3], const double to[3],
                    int& count, FxFrame& out) {
  if (!m.bleeds) return false;
  fx::q2_trail(from, to, m.green_blood ? fx::Q2Trail::green_blood : fx::Q2Trail::blood, count,
               s.seed++, second_shades(s), &out.births);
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
    fx::q2_flies(at, t, t - it->second, std::clamp(dt, 1.0 / 240, 0.1), second_shades(s),
                 &out.births);
  }
}

bool q2_effect(FxStage stage, const FxHit& h, FxState& s, double t, FxFrame& out) {
  switch (stage) {
    case FxStage::puff:
      return puff(h, s, t, out);
    case FxStage::blood_skip:  // all blood drawn
      return false;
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
