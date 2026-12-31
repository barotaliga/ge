// QUAKE II'S WEAPONS FIRED BY THE CLASSIC RULES (classic remix's `cr_items q2`): a slot whose row
// fires `q2_*` is Quake II's weapon whole, stepped by Quake II's own hand and shots
// (games/shooters_edge/games/q2/defs/q2_arms.hpp) under the classic rules' armour, quad and
// scoring.
//
// - **The hand** steps ten times a second, as Quake II's server does: a weapon taken up runs its
//   raise, a ready one its idle, attack fires from the first fire frame and a shot goes on each
//   fire frame, so each weapon keeps its own period (the shotgun 1.2 s, the railgun 1.6 s) and the
//   held-fire runs (the machinegun, the chaingun's spin up to three bullets a frame, the
//   hyperblaster's loop). The frame is the player's `weaponframe`, so the view model plays it.
//   Attack steps its tenth at once rather than at its end, so a click shorter than a tenth fires.
//   Another weapon chosen waits for this one to be put away (`q2_hand_asks`, asked by
//   `weapon_set`), as in Quake II: until then the hand, the bar and the ammunition are this one's.
// - **The shots**: the blaster's and hyperblaster's bolts, the shotgun's 12 pellets and the super
//   shotgun's two halves of 10 turned 5 degrees each way, the bullets' spread, the chaingun's
//   muzzle, the grenade's throw and fuse, the rocket at 650 with its hit of 100 to 120 and its
//   blast, the rail through every body in its line; each from Quake II's muzzle offset, its
//   damage (deathmatch's in deathmatch) and its knockback (500 x kick / 200; 1600 x on oneself).
// - **What they make**: Quake II's samples (each shot's, the pump and reload after it, the
//   chaingun's spin, the click when empty), the hits' and blasts' effects by Quake II's names
//   (puffs, sparks, blood, the rail's line, the blasts and their water kinds), and its obituaries.
// - **The footsteps** (`cr_sounds q2`, which sets `g_footsteps`): each player's stride on Quake
//   II's 0.1 s clock, a step at each stride it turns over, as `g_footsteps` says when.
//
// ge:summary The classic rules firing Quake II's weapons whole: its hand, shots, hits and sounds
// ge:keywords remix cr_items q2-arms real-weapons hand-step railgun shotgun-period pellets
// ge:keywords bullets chaingun hyperblaster bolt rocket grenade q2-knockback q2-obituary
// ge:keywords q2_footsteps footsteps g_footsteps cr_sounds
// ge:skill quakec shooter
// ge:test tests/shooters_edge_remix_q2_arms_test.cpp
#include <cstdint>
#include <string_view>

#include "core/num.hpp"
#include "shooter/hit_rules.hpp"
#include "shooters_edge/games/q1/server/rules_pellets.hpp"
#include "shooters_edge/games/q1/server/rules_variant.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_arm_strings.hpp"
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#include "shooters_edge/games/q2/defs/q2_hand.hpp"
#include "shooters_edge/games/q2/defs/q2_shots.hpp"
#include "shooters_edge/games/q2/defs/q2_view.hpp"
#if defined(SE_RULES_CAMPAIGN)
#include "shooters_edge/games/q1/server/rules_campaign_q2.hpp"
#endif
#endif

namespace shooters_edge::server::rules::SE_RULES_NS {

#if SE_BUILT_Q2

namespace {

namespace gc = ge::classic;

#if defined(SE_RULES_CAMPAIGN)
constexpr int kQ2Base = kStringCount + kSqStringCount;
#else
constexpr int kQ2Base = kStringCount;
#endif

constexpr float kStep = 0.1f;  // the hand's step, s (Quake II's server frame)
constexpr float kMostSteps = 4;

// One of Quake II's weapons' strings, by its index (q2_arm_strings.hpp).
int32_t q2s(A& q, int index) { return q.str(kQ2Base + index); }
template <size_t N>
constexpr int idx(const char (&name)[N]) {
  return gc::q2_arm_string(std::string_view(name, N - 1));
}
constexpr int idx(const char* name) { return gc::q2_arm_string(name); }

// The Quake II weapon a held weapon `w` is (its row's fire word), else -1.
int arm_of(A& q, float w) {
  const int32_t fire = weapon_word(q, w, 0);
  for (int a = 0; a < gc::kQ2ArmCount; a++)
    if (q.is(fire, gc::kQ2ArmFireWords[a])) return a;
  return -1;
}

const gc::Q2Arm& arm(int a) { return gc::q2_arm(static_cast<gc::Q2ArmId>(a)); }
bool in_deathmatch(A& q) { return q.deathmatch() != 0; }
int hit_points(A& q, int a) { return in_deathmatch(q) ? arm(a).damage_dm : arm(a).damage_sp; }
bool quad_on(A& q, int32_t e) { return q.f(e, f_super_damage_finished) > q.time(); }

// A sample now, or `delay` s later from a helper (the pump and reload after the shot).
void sound_at(A& q, int32_t e, float chan, int index, float delay) {
  if (index < 0) return;
  if (delay <= 0) {
    q.sound(e, chan, q2s(q, index), 1, kAttnNorm);
    return;
  }
  const int32_t h = q.spawn();
  q.set_i(h, q.L.f.owner, e);
  q.set_f(h, f_q2_sound, static_cast<float>(index));
  q.set_f(h, q.L.f.nextthink, q.time() + delay);
  q.set_i(h, q.L.f.think, q.fn(fn_q2_sound_later));
}

// An effect by Quake II's name at a point, facing `dir`.
void effect_at(A& q, int index, Vec3 at, Vec3 dir) {
  q.pointparticles(q.particleeffectnum(q2s(q, index)), at, dir, 1);
}

// Quake II's knockback for the blows that follow: `kick` (or, below 0, each blow's own points),
// four times under the quad.
void blow_kick(A& q, float kick) {
  q.set_g(g_q2_blow, 1);
  q.set_g(g_q2_kick, kick);
}
void blow_done(A& q) {
  q.set_g(g_q2_blow, 0);
  q.set_g(g_q2_kick, 0);
}

// What a kill by Quake II's weapon `a` reads (`blast`: by its splash).
void kill_words(A& q, int32_t targ, int a, bool blast) {
  const gc::Q2ArmWords w = gc::q2_arm_words(static_cast<gc::Q2ArmId>(a), blast);
  if (w.words != nullptr) q.set_i(targ, f_deathtype, q2s(q, idx(w.words)));
}

// A blow of `points` to `targ` by `me`'s weapon `a`, Quake II's knockback `kick`; `pellets` of a
// shot at once, each of those points and that kick.
void hit(A& q, int32_t targ, int32_t inflictor, int32_t attacker, float points, float kick, int a,
         bool blast, int pellets = 1) {
  if (q.f(targ, q.L.f.takedamage) == 0) return;
  kill_words(q, targ, a, blast);
  const auto n = static_cast<float>(pellets);
  blow_kick(q, (quad_on(q, attacker) ? kick * 4 : kick) * n);
  q.set_g(g_blow_pellets, n);
  damage(q, targ, inflictor, attacker, points * n);
  q.set_g(g_blow_pellets, 0);
  blow_done(q);
}

// A blast at `inflictor` of `points` over `radius` by Quake II's hit set
// (genres/shooter/hit_rules.hpp): whoever's box the radius touches takes the points less half
// the distance to its middle; half on the attacker, the knockback the blow's points; `spare` is
// left out. The walk asks a little wider than the radius, since it finds things by their middles.
constexpr float kBoxReach = 64;
constexpr const ge::shooter::HitRules& kArmHits = *profiles::remix_hits("q1", "q2");
ge::shooter::Vec3f kit(Vec3 v) { return {v.x, v.y, v.z}; }
void q2_radius(A& q, int32_t inflictor, int32_t attacker, float points, int32_t spare, float radius,
               int a) {
  const Vec3 at = q.v(inflictor, q.L.f.origin);
  int32_t e = q.findradius(at, radius + kBoxReach);
  while (e != 0) {
    const int32_t next = q.i(e, q.L.f.chain);
    if ((e != spare) & (q.f(e, q.L.f.takedamage) != 0)) {
      const Vec3 place = q.v(e, q.L.f.origin);
      const Vec3 low = place + q.v(e, q.L.f.mins), high = place + q.v(e, q.L.f.maxs);
      const Vec3 mid = place + (q.v(e, q.L.f.mins) + q.v(e, q.L.f.maxs)) * 0.5f;
      float d = ge::shooter::blast_points(kArmHits, kit(at), points, radius,
                                          {kit(place), kit(low), kit(high), kit(mid)});
      if (e == attacker) d = d * 0.5f;
      if ((d > 0) & quake_sees(q, inflictor, e)) {
        kill_words(q, e, a, true);
        blow_kick(q, -1);
        damage(q, e, inflictor, attacker, d);
        blow_done(q);
      }
    }
    e = next;
  }
}

Vec3 eye(A& q, int32_t e) { return q.v(e, q.L.f.origin) + q.v(e, q.L.f.view_ofs); }

// Quake II's muzzle: `forward` and `right` along the view from the origin, the eye less 8 up.
Vec3 muzzle(A& q, int32_t e, float forward, float right) {
  const Vec3 o = q.v(e, q.L.f.origin);
  return Vec3{o.x, o.y, o.z + q.v(e, q.L.f.view_ofs).z - 8} + q.v_forward() * forward +
         q.v_right() * right;
}

using Axes = gc::Q2Axes<Vec3>;
using Barrel = gc::Q2Barrel<Vec3>;

// The view's axes as the engine holds them.
Axes view_axes(A& q) { return {q.v_forward(), q.v_right(), q.v_up()}; }

// THESE RULES' WORLD AS A HOST OF QUAKE II'S SHOTS (games/q2/defs/q2_shots.hpp): weapon `a` fired
// by `self`. Its pellets are gathered by the body they met (`pellets`) and given at the shot's end.
struct Rounds {
  A& q;
  int a;
  float kick;
  bool pellets;
  Axes aim;
  int32_t skip = q.self();
  PelletsMet bodies{};

  struct Met {
    float fraction = 1;
    int32_t ent = 0;
    Vec3 end, normal;
  };

  Met line(Vec3 from, Vec3 to) const {
    q.traceline(from, to, 0, skip);
    return {q.gf(q.L.g.trace_fraction), q.gi(q.L.g.trace_ent), q.gv(q.L.g.trace_endpos),
            q.gv(q.L.g.trace_plane_normal)};
  }
  static bool clear(const Met& m) { return m.fraction >= 1; }
  static Vec3 end(const Met& m) { return m.end; }
  float crandom() { return rules::SE_RULES_NS::crandom(q); }

  gc::Q2Liquid liquid_at(Vec3 at) const {
    const float c = q.pointcontents(at);
    return c == kContentWater   ? gc::Q2Liquid::water
           : c == kContentSlime ? gc::Q2Liquid::slime
           : c == kContentLava  ? gc::Q2Liquid::lava
                                : gc::Q2Liquid::none;
  }
  bool liquid(Vec3 at) const { return liquid_at(at) != gc::Q2Liquid::none; }
  // These rules' lines pass a liquid unseen, so the way is felt a stride at a time and the stride
  // that gets wet halved down to the surface.
  gc::Q2Surface<Vec3> surface(Vec3 from, Vec3 to) const {
    constexpr float kStride = 32;
    constexpr int kHalvings = 8;
    const Vec3 way = to + from * -1.0f;
    const float far = q.vlen(way);
    if (far <= 0) return {};
    const Vec3 dir = way * (1 / far);
    for (int stride = 0; float(stride) * kStride < far; stride++) {
      const float dry = float(stride) * kStride;
      float low = dry, high = dry + kStride < far ? dry + kStride : far;
      gc::Q2Liquid found = liquid_at(from + dir * high);
      if (found == gc::Q2Liquid::none) continue;
      for (int i = 0; i < kHalvings; i++) {
        const float mid = (low + high) * 0.5f;
        const gc::Q2Liquid there = liquid_at(from + dir * mid);
        if (there == gc::Q2Liquid::none) {
          low = mid;
        } else {
          high = mid;
          found = there;
        }
      }
      // A liquid's surface lies flat, but for the side of one shot into from below or beside.
      return {found, from + dir * high, {0, 0, dir.z > 0 ? -1.0f : 1.0f}};
    }
    return {};
  }
  Axes turned(Vec3 from, Vec3 to) const {
    q2_whole_vectors(q, to + from * -1.0f);
    return view_axes(q);
  }
  void splash(const gc::Q2Surface<Vec3>& in) const {
    effect_at(q, idx(gc::q2_splash_effect(in.liquid)), in.at, in.normal);
  }
  void bubbles(Vec3 from, Vec3 to) const {
    q.trailparticles(q.self(), q.particleeffectnum(q2s(q, idx(gc::kQ2Bubbles))), from, to);
  }

  bool harms(const Met& m) const { return m.ent != q.world() && q.f(m.ent, q.L.f.takedamage) != 0; }
  // Blood off what bleeds (a player or a monster, `kDamageAim`), sparks off a button or a door.
  void body_mark(const Met& m, const char* sparks) const {
    const bool bleeds = q.f(m.ent, q.L.f.takedamage) == kDamageAim;
    effect_at(q, idx(bleeds ? gc::kQ2HitBlood : sparks), m.end, m.normal);
  }
  void blow(const Met& m) const {
    hit(q, m.ent, q.self(), q.self(), static_cast<float>(hit_points(q, a)), kick, a, false);
  }
  void strike(const Met& m, Vec3 dir) {
    if (clear(m)) return;
    if (harms(m)) {
      body_mark(m, gc::kQ2HitSparks);
      if (pellets)
        bodies.add(m.ent);
      else
        blow(m);
      return;
    }
    if (q.pointcontents(m.end + dir * 2) == kContentSky) return;
#if defined(SE_RULES_CAMPAIGN)
    sq_note_impact(q, q.self(), m.end);  // Quake II's monsters may hear where it landed
#endif
    effect_at(q, idx(gc::q2_wall_effect(static_cast<gc::Q2ArmId>(a))), m.end, m.normal);
  }
  bool through(const Met& m, Vec3 /*dir*/, Vec3& from) {
    if (clear(m) || !harms(m)) return false;
    body_mark(m, gc::kQ2RailSparks);
    blow(m);
    skip = m.ent;
    from = m.end;
    return true;
  }
  void rail_end(Vec3 start, const Met& m) const {
    q.trailparticles(q.self(), q.particleeffectnum(q2s(q, idx(gc::kQ2RailLine))), start, m.end);
  }

  Barrel from_muzzle(const Axes& ax, float across, float up) const {
    const int32_t me = q.self();
    const Vec3 origin = q.v(me, q.L.f.origin);
    const float height = q.v(me, q.L.f.view_ofs).z;
    return {origin, gc::q2_muzzle(origin, height, ax, arm(a).forward, across) + ax.up * up, ax};
  }
  Barrel barrel(float turn) const {
    if (turn == 0) return from_muzzle(aim, arm(a).right, 0);
    const Vec3 view = q.v(q.self(), q.L.f.v_angle);
    q.makevectors({view.x, view.y + turn, view.z});
    return from_muzzle(view_axes(q), arm(a).right, 0);
  }
  Barrel barrel_at(float across, float up) const { return from_muzzle(aim, across, up); }
};

// The shot's blow to each body its pellets met.
void give_pellets(A& q, const PelletsMet& met, int a, float kick) {
  const int32_t me = q.self();
  for (int i = 0; i < met.count; i++)
    hit(q, met.bodies[i].ent, me, me, static_cast<float>(hit_points(q, a)), kick, a, false,
        met.bodies[i].pellets);
}

// A missile of row `w` from the muzzle along the view.
int32_t missile(A& q, float w, int a, float mtype, float spd, float life) {
  const int32_t me = q.self();
  const int32_t m = q.spawn();
  q.set_i(m, q.L.f.owner, me);
  q.set_f(m, q.L.f.movetype, mtype);
  q.set_f(m, q.L.f.solid, kSolidBbox);
  q.set_v(m, q.L.f.velocity, q.v_forward() * spd);
  q.set_v(m, q.L.f.angles, q.vectoangles(q.v_forward()));
  q.set_f(m, q.L.f.nextthink, q.time() + life);
  q.set_i(m, q.L.f.think, q.fn(fn_remove_self));
  q.setmodel(m, weapon_missile(q, w));
  q.setsize(m, {0, 0, 0}, {0, 0, 0});
  Vec3 start = muzzle(q, me, arm(a).forward, arm(a).right);
  q.traceline(eye(q, me), start, 0, me);
  if (q.gf(q.L.g.trace_fraction) < 1) start = q.gv(q.L.g.trace_endpos) - q.v_forward();
  q.setorigin(m, start);
  q.set_f(m, q.L.f.weapon, w);
  q.set_f(m, f_q2_arm, static_cast<float>(a));
  missile_now(q, m);
#if defined(SE_RULES_CAMPAIGN)
  if (mtype == kMovetypeFlymissile) sq_offer_dodge(q, m);  // a bolt or a rocket: the dodge
#endif
  return m;
}

// The bolt of fire frame `fired`: the hyperblaster's from round its ring.
void fire_bolt(A& q, float w, int a, int fired) {
  const int32_t m = missile(q, w, a, kMovetypeFlymissile, gc::kQ2BoltSpeed, gc::kQ2BoltLife);
  q.set_i(m, q.L.f.classname, q2s(q, idx("bolt")));  // drawn as Quake II's bolt (its streak)
  if (static_cast<gc::Q2ArmId>(a) == gc::Q2ArmId::hyperblaster) {
    const gc::Q2Ring ring = gc::q2_hyper_ring(fired);
    q.setorigin(m, q.v(m, q.L.f.origin) + q.v_forward() * ring.forward + Vec3{0, 0, ring.up});
  }
  q.set_f(m, q.L.f.effects, kEfDimlight);
  q.set_f(m, f_dmg, static_cast<float>(hit_points(q, a)));
  q.set_i(m, q.L.f.touch, q.fn(fn_q2_bolt_touch));
}

void fire_grenade(A& q, float w, int a) {
  const int32_t m = missile(q, w, a, kMovetypeBounce, gc::kQ2GrenadeSpeed, gc::kQ2GrenadeFuse);
  Rounds draws{q, a, 0, false, view_axes(q)};
  q.set_v(m, q.L.f.velocity, gc::q2_grenade_throw(draws, draws.aim, gc::kQ2GrenadeSpeed));
  q.set_v(m, q.L.f.avelocity, {300, 300, 300});
  q.set_i(m, q.L.f.classname, q.s(s_grenade));
  q.set_f(m, f_dmg, static_cast<float>(hit_points(q, a)));
  q.set_i(m, q.L.f.touch, q.fn(fn_q2_grenade_touch));
  q.set_i(m, q.L.f.think, q.fn(fn_q2_grenade_blast));
}

void fire_rocket(A& q, float w, int a) {
  const int32_t m = missile(q, w, a, kMovetypeFlymissile, gc::kQ2RocketSpeed, gc::kQ2RocketLife);
  q.set_i(m, q.L.f.classname, q.s(s_rocket));
  q.set_f(m, f_dmg, static_cast<float>(hit_points(q, a) + gc::q2_rocket_extra(q.random())));
  q.set_i(m, q.L.f.touch, q.fn(fn_q2_rocket_touch));
  midair_fired(q, m);
}

// The draw of a rest on an idle pause frame: off the rules' tenth and the player, so a rest moves
// none of the rules' own random draws.
uint32_t pause_draw(A& q, int32_t me) {
  const auto tenth =
      static_cast<uint32_t>(static_cast<int64_t>(ge::core::num::round(q.time() * 10.0f)));
  return gc::q2_pause_draw(tenth, static_cast<uint32_t>(body_place(q, me)));
}

// One step's `shots` of weapon `a` (row `w`) on frame `fired`, the `held`th shot in a row. The
// machinegun's bullets go where its kick tips the view: its climb (outside deathmatch) and its yaw
// and roll shake, the shake drawn as the window draws its own (`gc::q2_shot_kick`), off the tenth
// and the player.
void fire(A& q, float w, int a, int shots, int held, int fired) {
  const int32_t me = q.self();
  Vec3 aim = q.v(me, q.L.f.v_angle);
  if (static_cast<gc::Q2ArmId>(a) == gc::Q2ArmId::machinegun) {
    const float none[3] = {0, 0, 0};
    const gc::Q2Kick k =
        gc::q2_shot_kick(gc::Q2ArmId::machinegun, none,
                         gc::q2_machine_climb(held - 1, in_deathmatch(q)), pause_draw(q, me));
    aim = {aim.x + k.angles[0], aim.y + k.angles[1], aim.z + k.angles[2]};
  }
  q.makevectors(aim);
  const float kick = static_cast<float>(arm(a).kick);
  switch (static_cast<gc::Q2ArmId>(a)) {
    case gc::Q2ArmId::blaster:
    case gc::Q2ArmId::hyperblaster:
      fire_bolt(q, w, a, fired);
      break;
    case gc::Q2ArmId::shotgun:
    case gc::Q2ArmId::super_shotgun:
    case gc::Q2ArmId::machinegun:
    case gc::Q2ArmId::chaingun: {
      const auto id = static_cast<gc::Q2ArmId>(a);
      const bool pellets = id == gc::Q2ArmId::shotgun || id == gc::Q2ArmId::super_shotgun;
      Rounds rounds{q, a, kick, pellets, view_axes(q)};
      gc::q2_fire_rounds(rounds, id, shots);
      give_pellets(q, rounds.bodies, a, kick);
      break;
    }
    case gc::Q2ArmId::grenade_launcher:
      fire_grenade(q, w, a);
      break;
    case gc::Q2ArmId::rocket_launcher:
      fire_rocket(q, w, a);
      break;
    case gc::Q2ArmId::railgun: {
      const auto push =
          static_cast<float>(in_deathmatch(q) ? gc::kQ2RailKickDm : gc::kQ2RailKickSp);
      Rounds rail{q, a, push, false, view_axes(q)};
      gc::q2_rail(rail, rail.barrel(0));
      break;
    }
    default:  // the BFG and the hand grenade have no slot in the classic rules
      break;
  }
  // The samples: the shot's (the bullets' drawn among five), then the action worked after it.
  gc::Q2ArmSound heard[3] = {};
  const int n = gc::q2_arm_shot_sounds(static_cast<gc::Q2ArmId>(a), shots, heard);
  for (int k = 0; k < n; k++) {
    int index = idx(heard[k].name);
    if (heard[k].variants > 0) {
      const int pick = static_cast<int>(q.random() * static_cast<float>(heard[k].variants));
      index = idx(gc::kQ2GunSounds[pick < heard[k].variants ? pick : 0]);
    }
    sound_at(q, me, k == 0 ? kChanWeapon : kChanAuto, index, heard[k].delay);
  }
}

bool can_fire(A& q, float w, int a) {
  return arm(a).per_shot == 0 || ammo_for(q, w) >= static_cast<float>(arm(a).per_shot);
}

// The hand kept in the player's own fields.
gc::Q2Hand hand_of(A& q, int32_t me) {
  return {static_cast<gc::Q2HandState>(static_cast<int>(q.f(me, f_q2_state))),
          static_cast<int>(q.f(me, f_q2_frame)), static_cast<int>(q.f(me, f_q2_held))};
}
void keep_hand(A& q, int32_t me, const gc::Q2Hand& h) {
  q.set_f(me, f_q2_state, static_cast<float>(h.state));
  q.set_f(me, f_q2_frame, static_cast<float>(h.frame));
  q.set_f(me, f_q2_held, static_cast<float>(h.held_shots));
  q.set_f(me, q.L.f.weaponframe, static_cast<float>(h.frame));
}

// The hand taking Quake II's weapon `a` up: its raise from frame 0.
void take_up(A& q, int32_t me, int a) {
  q.set_f(me, f_q2_arm, static_cast<float>(a + 1));
  q.set_f(me, f_q2_wanted, 0);
  gc::Q2Hand h;
  gc::q2_hand_take(h);
  keep_hand(q, me, h);
}

// The shots of a firing step, `w` in hand.
void firing_step(A& q, float w, int a, bool attack, gc::Q2Hand& h) {
  const int32_t me = q.self();
  const gc::Q2Arm& r = arm(a);
  const int have = r.per_shot == 0 ? 1 << 20 : static_cast<int>(ammo_for(q, w)) / r.per_shot;
  const bool again = attack && can_fire(q, w, a);
  const gc::Q2Firing f =
      gc::q2_firing_step(r.frames, r.held, h.frame, h.held_shots, attack, have, again);
  if (f.done) h.state = gc::Q2HandState::ready;
  if (f.done || f.shots <= 0) return;
  if (r.per_shot > 0) ammo_spend(q, w, static_cast<float>(f.shots * r.per_shot));
  q.set_f(me, f_show_hostile, q.time() + 1);
  q.set_f(me, q.L.f.effects, bor(q.f(me, q.L.f.effects), kEfMuzzleflash));
  if (quake_rules(q)) quake_quad_heard(q);
  fire(q, w, a, f.shots, h.held_shots, h.frame - 1);
}

// One step of the hand of weapon `w` (Quake II's `a`), attack held or not.
void hand_step(A& q, float w, int a, bool attack) {
  const int32_t me = q.self();
  const gc::Q2Arm& r = arm(a);
  gc::Q2Hand h = hand_of(q, me);
  const int was = h.frame;
  const bool was_firing = h.state == gc::Q2HandState::firing;
  const float wanted = q.f(me, f_q2_wanted);
  switch (gc::q2_hand_turn(r.frames, gc::kQ2ArmPauses[a], h,
                           {.attack = attack,
                            .loaded = can_fire(q, w, a),
                            .lower = wanted > 0,
                            .draw = pause_draw(q, me)})) {
    case gc::Q2HandTurn::waits:
      break;
    case gc::Q2HandTurn::fires:
      firing_step(q, w, a, attack, h);
      break;
    case gc::Q2HandTurn::empty:
      if (q.time() >= q.f(me, f_q2_click) + 1) {
        sound_at(q, me, kChanAuto, idx(gc::kQ2NoAmmo), 0);
        q.set_f(me, f_q2_click, q.time());
      }
      weapon_select_best(q);
      return;
    case gc::Q2HandTurn::lowered:
      q.set_f(me, q.L.f.weapon, wanted);
      take_up(q, me, arm_of(q, wanted));
      weapon_show(q);
      return;
  }
  const bool firing = h.state == gc::Q2HandState::firing;
  if (firing) q.set_f(me, f_attack_finished, q.time() + kStep);
  const int sound = gc::q2_arm_sound(static_cast<gc::Q2ArmId>(a), was, was_firing, h.frame, firing);
  if (sound >= 0) sound_at(q, me, kChanAuto, idx(gc::kQ2ArmSounds[sound]), 0);
  keep_hand(q, me, h);
}

}  // namespace

void q2_whole_vectors(A& q, Vec3 way) {
  const auto whole = [](float turn) {
    return static_cast<float>(static_cast<int>(turn > 180 ? turn - 360 : turn));
  };
  const Vec3 angles = q.vectoangles(way);
  q.makevectors({-whole(angles.x), whole(angles.y), 0});
}

bool q2_weapon_frame(A& q) {
  if (!on(q.g(g_q2_arms))) return false;
  const int32_t me = q.self();
  const float w = q.f(me, q.L.f.weapon);
  const int a = arm_of(q, w);
  if (a < 0) {
    q2_hand_drop(q);
    return false;
  }
  const bool attack = q.f(me, q.L.f.button0) != 0;
  if (q.f(me, f_q2_arm) != static_cast<float>(a + 1)) {  // taken up: the raise from frame 0
    take_up(q, me, a);
    q.set_f(me, f_q2_next, q.time());
    q.set_f(me, f_q2_stepped, attack ? 1.0f : 0.0f);  // its first step is one, attack held or not
  }
  if (q.f(me, q.L.f.deadflag) != kDeadNo) return true;
  if (q.f(me, f_q2_next) < q.time() - kStep * kMostSteps) q.set_f(me, f_q2_next, q.time());
  // The tenths that end by this command: the hand steps once each, unless attack stepped it.
  while (q.time() >= q.f(me, f_q2_next)) {
    q.set_f(me, f_q2_next, q.f(me, f_q2_next) + kStep);
    const bool stepped = on(q.f(me, f_q2_stepped));
    q.set_f(me, f_q2_stepped, 0);
    if (stepped) continue;
    hand_step(q, w, a, false);
    if (arm_of(q, q.f(me, q.L.f.weapon)) != a) return true;  // the next weapon came up
  }
  // Attack steps the tenth it is held in at once, so a tap shorter than a tenth still fires.
  if (attack && !on(q.f(me, f_q2_stepped))) {
    q.set_f(me, f_q2_stepped, 1);
    hand_step(q, w, a, true);
  }
  return true;
}

// The view model's frame while `w` is shown afresh (ammunition taken): a Quake II weapon already in
// hand stays on its hand's frame (its frame 0 is the bottom of its raise, out of sight); anything
// else rests on 0.
float q2_hand_frame(A& q, float w) {
  if (!on(q.g(g_q2_arms))) return 0;
  const int32_t me = q.self();
  const int a = arm_of(q, w);
  return a >= 0 && q.f(me, f_q2_arm) == static_cast<float>(a + 1) ? q.f(me, f_q2_frame) : 0.0f;
}

// Whether weapon `w` waits for the weapon in `self`'s hand to be put away: both Quake II's, and the
// hand is up. The hand's own again: the one it waited for is let be.
bool q2_hand_asks(A& q, float w) {
  const int32_t me = q.self();
  if (!on(q.g(g_q2_arms)) || q.f(me, f_q2_arm) == 0) return false;
  const float held = q.f(me, q.L.f.weapon);
  const bool waits =
      arm_of(q, w) >= 0 && q.f(me, f_q2_arm) == static_cast<float>(arm_of(q, held) + 1);
  q.set_f(me, f_q2_wanted, waits && w != held ? w : 0.0f);
  return waits;
}

// The hand empty again: the next weapon is up at once (a death, a spawn).
void q2_hand_drop(A& q) {
  q.set_f(q.self(), f_q2_arm, 0);
  q.set_f(q.self(), f_q2_wanted, 0);
}

bool q2_arsenal(A& q) {
  for (int slot = 1; slot <= 8; slot++)
    if (arm_of(q, weapon_of_rank(static_cast<float>(slot))) >= 0) return true;
  return false;
}

void q2_weapon_precache(A& q) {
  // Quake II's footsteps (classic remix's `cr_sounds q2` sets `g_footsteps`), read once.
  q.set_g(g_q2_steps, q.cvar(q2s(q, idx("g_footsteps"))));
  if (q.g(g_q2_steps) >= 1)
    for (const char* s : gc::kQ2Footsteps) q.precache_sound(q2s(q, idx(s)));
  q.set_g(g_q2_arms, q2_arsenal(q) ? 1.0f : 0.0f);  // read once: the frames and deaths ask it
  if (!on(q.g(g_q2_arms))) return;
  for (int i = 0; i < gc::kQ2ArmStringCount; i++) {
    const std::string_view s = gc::kQ2ArmStrings[static_cast<size_t>(i)];
    if (s.ends_with(".wav")) q.precache_sound(q2s(q, i));
  }
}

// Quake II's footsteps on the classic rules, under `g_footsteps` (classic remix's `cr_sounds q2`):
// the stride's clock stepped on Quake II's 0.1 s frames
// (games/shooters_edge/games/q2/defs/q2_view.hpp), a step's sound on the body at each stride it
// turns over, one of the four at random.
void q2_footsteps(A& q) {
  const float when = q.g(g_q2_steps);
  if (when < 1) return;
  const int32_t me = q.self();
  if (q.f(me, f_q2_stride_next) > q.time() + 1) q.set_f(me, f_q2_stride_next, 0);  // a new map
  const Vec3 v = q.v(me, q.L.f.velocity);
  const float speed = q.vlen({v.x, v.y, 0});
  const bool ground = band(q.f(me, q.L.f.flags), kFlOnground) != 0;
  for (int n = 0; n < 4 && q.f(me, f_q2_stride_next) <= q.time(); n++) {
    q.set_f(me, f_q2_stride_next,
            q.f(me, f_q2_stride_next) <= 0 ? q.time() + kStep : q.f(me, f_q2_stride_next) + kStep);
    float bob = q.f(me, f_q2_bob), step = q.f(me, f_q2_bob_step);
    const bool turned = gc::step_q2_stride(bob, step, speed, ground, false);
    q.set_f(me, f_q2_bob, bob);
    q.set_f(me, f_q2_bob_step, step);
    if (!turned || !gc::q2_footstep_heard(static_cast<int>(when), ground, speed)) continue;
    const auto pick = static_cast<int>(q.random() * 4) & 3;
    q.sound(me, kChanBody, q2s(q, idx(gc::kQ2Footsteps[pick])), 1, kAttnNorm);
  }
}

bool q2_obituary(A& q, int32_t targ, int32_t attacker) {
  if (!on(q.g(g_q2_arms))) return false;
  const int32_t how = q.i(targ, f_deathtype);
  for (int a = 0; a < gc::kQ2ArmCount; a++)
    for (const bool blast : {false, true}) {
      const gc::Q2ArmWords w = gc::q2_arm_words(static_cast<gc::Q2ArmId>(a), blast);
      if (w.words == nullptr || !q.is(how, w.words)) continue;
      say_all(q, kPrintMedium,
              {q.i(targ, q.L.f.netname), q.s(s_space), how, q.s(s_space),
               q.i(attacker, q.L.f.netname), q2s(q, idx(w.tail)), q.s(s_nl)});
      return true;
    }
  return false;
}

// void() q2_bolt_touch: a bolt's hit, or its spark on a wall.
void q2_bolt_touch(A& q) {
  const int32_t me = q.self();
  if (q.other() == q.i(me, q.L.f.owner)) return;
  if (q.pointcontents(q.v(me, q.L.f.origin)) == kContentSky) {
    q.remove(me);
    return;
  }
  const int a = static_cast<int>(q.f(me, f_q2_arm));
  const Vec3 back = q.normalize(q.v(me, q.L.f.velocity)) * -1.0f;
  if (q.f(q.other(), q.L.f.takedamage) != 0) {
    effect_at(q, idx(gc::kQ2HitBlood), q.v(me, q.L.f.origin), back);
    hit(q, q.other(), me, q.i(me, q.L.f.owner), q.f(me, f_dmg), static_cast<float>(arm(a).kick), a,
        false);
  } else {
#if defined(SE_RULES_CAMPAIGN)
    sq_note_impact(q, me, q.v(me, q.L.f.origin));  // Quake II's monsters may hear where it landed
#endif
    effect_at(q, idx(gc::kQ2HitBolt), q.v(me, q.L.f.origin), back);
  }
  q.remove(me);
}

// void() q2_rocket_touch: the hit (no knockback of its own), then the blast, sparing the one hit.
void q2_rocket_touch(A& q) {
  const int32_t me = q.self();
  if (q.other() == q.i(me, q.L.f.owner)) return;
  if (q.pointcontents(q.v(me, q.L.f.origin)) == kContentSky) {
    q.remove(me);
    return;
  }
  const int a = static_cast<int>(q.f(me, f_q2_arm));
  const int32_t owner = q.i(me, q.L.f.owner);
  if (q.f(q.other(), q.L.f.takedamage) != 0)
    hit(q, q.other(), me, owner, q.f(me, f_dmg), 0, a, false);
  q.set_v(me, q.L.f.origin, q.v(me, q.L.f.origin) - q.normalize(q.v(me, q.L.f.velocity)) * 8);
  q2_radius(q, me, owner, gc::kQ2RocketSplash, q.other(), gc::kQ2RocketRadius, a);
#if defined(SE_RULES_CAMPAIGN)
  sq_note_impact(q, me, q.v(me, q.L.f.origin));  // Quake II's monsters may hear where it landed
#endif
  const bool wet = q.pointcontents(q.v(me, q.L.f.origin)) <= -3;
  effect_at(q, idx(wet ? gc::kQ2RocketBlastWater : gc::kQ2RocketBlast), q.v(me, q.L.f.origin),
            {0, 0, 1});
  sound_at(q, me, kChanAuto, idx(gc::kQ2RocketBoom), 0);
  q.remove(me);
}

// void() q2_grenade_touch: a bounce off the world, a blast on what can be hurt.
void q2_grenade_touch(A& q) {
  const int32_t me = q.self();
  if (q.other() == q.i(me, q.L.f.owner)) return;
  if (q.pointcontents(q.v(me, q.L.f.origin)) == kContentSky) {
    q.remove(me);
    return;
  }
  if (q.f(q.other(), q.L.f.takedamage) == 0) {
    sound_at(q, me, kChanVoice, idx(gc::kQ2GrenadeBounce), 0);
    if (same_vec(q.v(me, q.L.f.velocity), {0, 0, 0})) q.set_v(me, q.L.f.avelocity, {0, 0, 0});
    return;
  }
  q.set_i(me, q.L.f.enemy, q.other());
  q2_grenade_blast(q);
}

// void() q2_grenade_blast: on its fuse or a body: the one it hit takes the blast whole by its
// distance, everything else near the splash.
void q2_grenade_blast(A& q) {
  const int32_t me = q.self();
  const int a = static_cast<int>(q.f(me, f_q2_arm));
  const int32_t owner = q.i(me, q.L.f.owner);
  const int32_t enemy = q.i(me, q.L.f.enemy);
  const float points = q.f(me, f_dmg);
  if ((enemy != 0) && (q.f(enemy, q.L.f.takedamage) != 0)) {
    const Vec3 mid =
        q.v(enemy, q.L.f.origin) + (q.v(enemy, q.L.f.mins) + q.v(enemy, q.L.f.maxs)) * 0.5f;
    const float d = points - 0.5f * q.vlen(q.v(me, q.L.f.origin) - mid);
    kill_words(q, enemy, a, false);
    blow_kick(q, d);
    damage(q, enemy, me, owner, d);
    blow_done(q);
  }
  q2_radius(q, me, owner, points, enemy, gc::kQ2GrenadeRadius, a);
#if defined(SE_RULES_CAMPAIGN)
  sq_note_impact(q, me, q.v(me, q.L.f.origin));  // Quake II's monsters may hear where it landed
#endif
  const bool wet = q.pointcontents(q.v(me, q.L.f.origin)) <= -3;
  effect_at(q, idx(wet ? gc::kQ2GrenadeBlastWater : gc::kQ2GrenadeBlast), q.v(me, q.L.f.origin),
            {0, 0, 1});
  sound_at(q, me, kChanAuto, idx(gc::kQ2GrenadeBoom), 0);
  q.remove(me);
}

// void() q2_sound_later: a helper's sample on its owner, then gone.
void q2_sound_later(A& q) {
  const int32_t me = q.self();
  const int32_t owner = q.i(me, q.L.f.owner);
  if (owner != 0)
    q.sound(owner, kChanAuto, q2s(q, static_cast<int>(q.f(me, f_q2_sound))), 1, kAttnNorm);
  q.remove(me);
}

#else  // SE_BUILT_Q2

// Quake II is not in this build (SE_GAMES): no slot holds one of its weapons and no sound set is
// its, so its hand, footsteps and missiles are never asked for; their calls do nothing.
bool q2_weapon_frame(A& /*q*/) { return false; }
float q2_hand_frame(A& /*q*/, float /*w*/) { return 0; }
bool q2_hand_asks(A& /*q*/, float /*w*/) { return false; }
void q2_hand_drop(A& /*q*/) {}
bool q2_arsenal(A& /*q*/) { return false; }
void q2_weapon_precache(A& /*q*/) {}
void q2_footsteps(A& /*q*/) {}
bool q2_obituary(A& /*q*/, int32_t /*targ*/, int32_t /*attacker*/) { return false; }
void q2_bolt_touch(A& /*q*/) {}
void q2_rocket_touch(A& /*q*/) {}
void q2_grenade_touch(A& /*q*/) {}
void q2_grenade_blast(A& /*q*/) {}
void q2_sound_later(A& /*q*/) {}

#endif  // SE_BUILT_Q2

}  // namespace shooters_edge::server::rules::SE_RULES_NS
