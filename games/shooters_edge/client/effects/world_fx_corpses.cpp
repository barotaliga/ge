// THE DEAD'S BLOOD, AND THE GAME'S OWN PIECES HIDDEN (v_ragdoll in the modern look; world_fx.hpp's
// `step_corpses` and `claim_server_gibs`). A dead figure is a body (fallen.hpp) that tears into its
// own pieces when it is hit hard enough; here is what goes with it in the world's effects.
//
// - **Who says when.** A game whose rules leave their dead whole has our own count: the blows since
//   its death, kBurstDamage of them. One whose rules gib their own dead (FxModule::gibs_its_dead)
//   says it: a body's entity turned a piece (its head) bursts it at once (`FxFrame::burst_now`),
//   and so does Quake's own server when a blast takes a figure below its gib line, living or dead.
// - **The game's pieces.** Those of a figure that has a body are hidden while they are what they
//   came as (`FxState::claimed`): the body's own are what flies. One that no body came of (no
//   skeleton, every place taken) keeps the game's, given back the frame after.
// - **The sound.** What strikes the ground is heard by its speed and its weight, in the game's own
//   sounds (FxModule::body_sounds): a body's thud, a torn piece, a gun let go.
// - **The blood.** The first tear of a body throws a body's blood (r_blood_gibs) along its pieces'
//   mean way; every other tear and every cut through it sprays; a piece in the air trails and
//   leaves a spot where it strikes hard.
//
// ge:summary The dead's blood as they tear and strike, and the game's own gibs hidden for them
// ge:keywords step_corpses claim_server_gibs give-back gibs v_ragdoll tear blood trail burst_now
// ge:keywords strike_sound thud clatter body_sounds landed
// ge:skill shooter detail
// ge:test tests/shooters_edge_gib_claims_test.cpp
#include <algorithm>
#include <cmath>
#include <vector>

#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/figures/fallen.hpp"
#include "shooters_edge/client/figures/fallen_figures.hpp"
#include "shooters_edge/client/world/world_models.hpp"

namespace shooters_edge::client {

namespace {

namespace fx = effects;
namespace rg = ge::ragdoll;

constexpr uint8_t kMostStrikes = 14;  // the blood spots one body leaves where it strikes
constexpr double kStruckMs = 1.5;     // struck this hard flesh leaves a spot
constexpr double kTrailMs = 1.2;      // a torn piece slower than this trails no blood
constexpr double kTrailS = 2.5;       // nor one torn off longer ago than this
constexpr double kHeardMs = 1.0;      // a strike slower than this is not heard
constexpr double kLoudMs = 6.0;       // and one this fast is as loud as it gets
constexpr double kFaintest = 0.06;    // the least volume worth a voice
constexpr double kLateS = 0.3;        // a film's body caught up with: what it did before is over
constexpr double kHeardAgainS = 0.2;  // a body's strikes this close together are one
constexpr size_t kMostHeard = 8;      // the effects' own sounds a frame at most
constexpr int kTearDrops = 4;         // the pellets' worth a tear past a body's first sprays
constexpr double kClaimS = 0.3;       // a server's piece new this soon after a body it burst
constexpr float kClaimU = 160;        // and this near it is that body's
constexpr float kGoneU = 64;          // a body gone as a piece came this near was torn apart

// A figure named for tearing that no body came of (FxState::claims): the game's own pieces are
// what is left of it, so they are shown. Its place is kept, so pieces still to come are not taken
// for another body's near it.
void give_back_gibs(const FallenBodies& bodies, FxState& s) {
  for (const int body : s.torn_asked) {
    if (fallen_of(bodies, body) >= 0) continue;
    std::erase_if(s.claimed, [body](const auto& kv) { return kv.second.body == body; });
    for (FxState::Claim& c : s.claims)
      if (c.entity == body) c.ours = false;
  }
  s.torn_asked.clear();
}

// The mean way of `b`'s flesh, m/s, and its middle.
void middle_and_way(const Fallen& b, double mid[3], double way[3]) {
  double sum = 0, v[3] = {0, 0, 0};
  for (int32_t i = 0; i < b.corpse.parts; ++i) {
    const rg::FleshPart& p = b.corpse.part[size_t(i)];
    const double m = b.corpse.body->part[size_t(i)].mass;
    v[0] += p.v.x * m, v[1] += p.v.y * m, v[2] += p.v.z * m;
    sum += m;
  }
  const ge::core::Vec3 out =
      way_out({v[0] / std::max(sum, 1e-9), v[1] / std::max(sum, 1e-9), v[2] / std::max(sum, 1e-9)});
  const ge::core::Vec3 at = fallen_middle(b);
  mid[0] = at.x, mid[1] = at.y, mid[2] = at.z;
  way[0] = out.x, way[1] = out.y, way[2] = out.z;
}

// What the event `e` of the body `b` leaves in blood. `own`: the game throws the burst's itself.
void event_blood(FxState& s, const Fallen& b, FxState::BodyBlood& blood, const FallenEvent& e,
                 bool own, double t, FxFrame& out) {
  if (!e.flesh) return;
  if (e.kind == rg::Event::landed) {
    if (e.speed < kStruckMs || blood.strikes >= kMostStrikes) return;
    blood.strikes++;
    const double v[3] = {-e.normal[0] * e.speed, -e.normal[1] * e.speed, -e.normal[2] * e.speed};
    piece_struck(s, e.at, v, t);
    return;
  }
  if (e.kind != rg::Event::tore && e.kind != rg::Event::opened) return;
  if (e.kind == rg::Event::tore && !blood.burst) {
    blood.burst = true;
    blood.burst_t = t;
    if (own) return;
    double mid[3], way[3];
    middle_and_way(b, mid, way);
    body_burst_blood(s, mid, way, t, out);
    return;
  }
  fx::BloodHit h;
  h.amount = s.on.blood_amount;
  std::copy(e.at, e.at + 3, h.at);
  std::copy(e.normal, e.normal + 3, h.dir);
  h.count = kTearDrops;
  h.by = fx::BloodBy::pellet;
  h.floor_y = e.at[1] - 1;
  fx::blood_spray(h, s.seed++, &out.births);
}

// The part of `b` that struck the ground at `e`, heard: his trunk loud, a limb faint, a torn piece
// wet, what he held as metal. A body is heard again only a moment after its last.
void strike_sound(FxState& s, const Fallen& b, const FxModule::BodySounds& own,
                  const FallenEvent& e, FxFrame& out) {
  if (e.speed < kHeardMs || out.sounds.size() >= kMostHeard) return;
  const rg::Physique& body = *b.corpse.body;
  const rg::Tissue tissue = body.part[size_t(e.part)].tissue;
  const bool gear = tissue == rg::Tissue::gear;
  const char* name = gear ? own.clatter : b.burst ? own.wet : own.thud;
  if (name == nullptr || *name == '\0') return;
  double& last = gear ? s.body_heard[size_t(e.place)].gear : s.body_heard[size_t(e.place)].flesh;
  if (e.t >= last && e.t - last < kHeardAgainS) return;
  double whole = 0;
  for (int32_t i = 0; i < b.corpse.parts; ++i) whole += body.part[size_t(i)].mass;
  const double share = body.part[size_t(e.part)].mass / std::max(whole, 1e-9);
  const double weight = gear ? 0.5 : std::clamp(share * 6, 0.15, 1.0);
  const double volume = std::min(e.speed / kLoudMs, 1.0) * weight;
  if (volume < kFaintest) return;
  last = e.t;
  DemoSound sound;
  sound.name = name;
  sound.volume = float(volume);
  sound.attenuation = 2;
  sound.origin = {float(e.at[0] / ge::bsp::kUnitM), float(e.at[2] / ge::bsp::kUnitM),
                  float(e.at[1] / ge::bsp::kUnitM)};
  out.sounds.push_back(sound);
}

// The blood that `b`'s pieces trail through the air, one line a piece.
void trail_blood(FxState& s, const Fallen& b, FxState::BodyBlood& blood, double t, FxFrame& out) {
  for (int32_t root = 0; root < b.corpse.parts; ++root) {
    const size_t r = size_t(root);
    if (b.corpse.island[r] != root || b.corpse.asleep[r]) continue;
    const rg::FleshPart& p = b.corpse.part[r];
    if (b.corpse.body->part[r].tissue != rg::Tissue::flesh) continue;
    const ge::core::Vec3 at = out_of_body(b, p.at.p);
    const double now[3] = {at.x, at.y, at.z};
    FxState::BodyBlood::Trail& trail = blood.trail[r];
    if (trail.known && ge::core::hypot3(p.v.x, p.v.y, p.v.z) > kTrailMs &&
        t - blood.burst_t < kTrailS)
      trail.carry = fx::blood_trail(trail.last, now, fx::kBloodStep, trail.carry, s.seed++,
                                    first_shades(s), &out.births);
    std::copy(now, now + 3, trail.last);
    trail.known = true;
  }
}

}  // namespace

void claim_server_gibs(const FxScene& l, FxState& s, double t, FxFrame& out) {
  out.burst_now.clear();
  if (!s.on.ragdolls || s.models == nullptr || l.game_fx == nullptr) {
    s.claimed.clear();
    s.claims.clear();
    s.torn_asked.clear();
    s.shown.clear();
    return;
  }
  const WorldModels& wm = *s.models;
  const auto bleeds = [&](const Placed& m) {
    if (m.entity <= 0 || m.modelindex <= 0 || size_t(m.modelindex) >= wm.kinds.size()) return false;
    return ((wm.kinds[size_t(m.modelindex)].flags | (m.bleeds ? fx::kTrailGib : 0u)) &
            fx::kTrailGib) != 0;
  };
  const auto first_seen = [&](const Placed& m) {
    const auto was = s.bleeding.find(m.entity);
    return was == s.bleeding.end() || was->second.modelindex != m.modelindex;
  };
  give_back_gibs(wm.fallen.bodies, s);
  // A claimed piece gone, or another model now, is the server's again.
  std::erase_if(s.claimed, [&](const auto& kv) {
    return std::none_of(l.models.begin(), l.models.end(), [&](const Placed& p) {
      return p.entity == kv.first && p.modelindex == kv.second.modelindex;
    });
  });
  std::erase_if(s.claims, [t](const FxState::Claim& c) { return c.t > t || t - c.t > kClaimS; });
  // The figures the server tore apart: each one's entity turned one of its pieces (the head),
  // lying dead or killed outright.
  for (const Placed& m : l.models) {
    if (!bleeds(m) || s.claimed.contains(m.entity)) continue;
    const bool lay = first_seen(m) && fallen_of(wm.fallen.bodies, m.entity) >= 0;
    if (!lay && !killed_outright(wm, m.entity, m.modelindex)) continue;
    out.burst_now.push_back(m.entity);
    s.torn_asked.push_back(m.entity);
    s.claims.push_back({m.origin, t, m.entity});
    s.claimed[m.entity] = {m.modelindex, m.entity};
  }
  // Or its entity went as pieces came where it was.
  const auto came_near = [&](sh::Vec3f at) {
    return std::ranges::any_of(l.models, [&](const Placed& m) {
      return bleeds(m) && first_seen(m) && !s.claimed.contains(m.entity) &&
             sh::length(m.origin - at) <= kGoneU;
    });
  };
  for (const Placed& m : l.models) s.shown.erase(m.entity);  // what is left of them went
  for (const auto& [entity, was] : s.shown) {
    if (fallen_of(wm.fallen.bodies, entity) < 0 && !killed_outright(wm, entity, 0)) continue;
    if (!came_near(was.at)) continue;
    out.burst_now.push_back(entity);
    s.torn_asked.push_back(entity);
    s.claims.push_back({was.at, t, entity});
  }
  s.shown.clear();
  for (const Placed& m : l.models)
    if (m.entity > 0 && !bleeds(m)) s.shown[m.entity] = {m.modelindex, m.origin};
  // The pieces new near one of those just now are the nearest one's.
  for (const Placed& m : l.models) {
    if (!bleeds(m) || !first_seen(m) || s.claimed.contains(m.entity)) continue;
    const FxState::Claim* from = nullptr;
    float best = kClaimU * kClaimU;
    for (const FxState::Claim& c : s.claims) {
      const float dx = m.origin.x - c.at.x, dy = m.origin.y - c.at.y, dz = m.origin.z - c.at.z;
      const float d = dx * dx + dy * dy + dz * dz;
      if (d <= best && (from == nullptr || d < best)) best = d, from = &c;
    }
    if (from != nullptr && from->ours) s.claimed[m.entity] = {m.modelindex, from->entity};
  }
  if (!s.claimed.empty())
    std::erase_if(out.models, [&](const Placed& p) {
      const auto it = s.claimed.find(p.entity);
      return it != s.claimed.end() && it->second.modelindex == p.modelindex;
    });
}

void step_corpses(const FxScene& l, FxState& s, double t, FxFrame& out) {
  out.burst_damage = 0;
  if (!(s.on.ragdolls || out.told_deaths) || s.models == nullptr) {
    s.body_blood.clear();
    return;
  }
  if (l.game_fx == nullptr || !l.game_fx->gibs_its_dead) out.burst_damage = kBurstDamage;
  const FallenBodies& f =
      s.models->things_fallen != nullptr ? *s.models->things_fallen : s.models->fallen.bodies;
  if (f.event_serial < s.fallen_seen) s.fallen_seen = 0;  // a new map's bodies
  // A game that drops its own bodies among its things bleeds them in its own pictures (its burst's
  // blood and its pieces' trails: q3_effect_meshes); the sprays, stains and sounds are everyone's.
  const bool own = s.models->things_fallen != nullptr;
  const bool bleeds = s.on.blood && !s.on.gibs_hidden && s.on.blood_amount > 0;
  for (const FallenEvent& e : f.events) {
    if (e.serial <= s.fallen_seen) continue;
    s.fallen_seen = e.serial;
    const Fallen& b = f.bodies[size_t(e.place)];
    if (!b.used || b.serial != e.body) continue;
    const bool late = out.told_deaths && f.t - e.t > kLateS;
    if (late && e.kind != rg::Event::landed) {
      if (e.kind == rg::Event::tore) s.body_blood[e.body].burst = true;
      continue;
    }
    if (!late && e.kind == rg::Event::landed && l.game_fx != nullptr)
      strike_sound(s, b, l.game_fx->body_sounds, e, out);
    if (!bleeds) continue;
    event_blood(s, b, s.body_blood[e.body], e, own, t, out);
  }
  if (s.body_blood.empty()) return;
  std::erase_if(s.body_blood, [&](const auto& kv) {
    return std::ranges::none_of(f.bodies,
                                [&](const Fallen& b) { return b.used && b.serial == kv.first; });
  });
  for (const Fallen& b : f.bodies) {
    if (own || !b.used || !b.burst || !bleeds) continue;
    const auto it = s.body_blood.find(b.serial);
    if (it != s.body_blood.end()) trail_blood(s, b, it->second, t, out);
  }
}

}  // namespace shooters_edge::client
