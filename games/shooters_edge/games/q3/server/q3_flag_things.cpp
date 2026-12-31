// Quake II's grapple and techs in Quake III Arena's rules (q3_flag_things.hpp).
//
// ge:summary Quake II's grapple thrown on a key and its techs carried in Quake III Arena's match
// ge:keywords q3 grapple hook techs cr_grapple cr_techs classic-remix tech-touch tech-lost
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_flag_things_test.cpp
#include "shooters_edge/games/q3/server/q3_flag_things.hpp"

#include <algorithm>
#include <string>

#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#if SE_REMIX_Q2_Q3
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#include "shooters_edge/games/q2/defs/q2_tech_rules.hpp"
#endif

namespace shooters_edge::server {

#if SE_REMIX_Q2_Q3

namespace {

using gc::Q2Tech;

constexpr int32_t kTechHalf = 15;       // a tech's box, each way from its middle
constexpr int32_t kTechTurn = 100;      // degrees a second it turns, lying or flying
constexpr int32_t kOutOfHandMs = 1000;  // a tech thrown is not picked up again before this
constexpr float kThrownAhead = 200;     // units/s along the floor, thrown by `drop tech`
constexpr float kEyesUnder = 6;         // the hook leaves the gun's hand, this far below them
constexpr float kFromEyes = 14;         // and this far ahead

int32_t ms(double seconds) { return static_cast<int32_t>(seconds * 1000); }
double seconds_in(const Q3Game& g) {
  return static_cast<double>(g.level.time - g.level.start_time) / 1000;
}

void heard(Q3Game& g, Q3Ent& e, const char* sample) {
  q3_sound(g, e, q3_sound_index(g, "sound/" + std::string(sample)));
}
void told(Q3Game& g, const Q3Ent& e, std::string_view line) {
  while (line.ends_with('\n')) line.remove_suffix(1);
  q3_send(g, e.s.number, "cp \"" + std::string(line) + "\"");
}

const Q3Client* player(const Q3Game& g, const Q3Ent& e) {
  return e.is_client ? &g.clients[q3_num(g, e)] : nullptr;
}

bool plays(const Q3Game& g, const Q3Ent& e) {
  const Q3Client* c = player(g, e);
  return c != nullptr && c->pers.connected == Q3Connected::yes &&
         c->sess.team != gc::kQ3TeamSpectator && e.health > 0 && !g.level.intermission_time;
}

Q2Tech tech_of(const Q3Game& g, const Q3Ent& e) {
  const Q3Client* c = player(g, e);
  // One who watches another carries that one's state, not his tech.
  if (c == nullptr || c->sess.team == gc::kQ3TeamSpectator) return Q2Tech::none;
  return static_cast<Q2Tech>(c->ps.stats[gc::kQ3StatTech]);
}

void tech_heard(Q3Game& g, Q3Ent& e, const char* sample) {
  int32_t& next = g.client_of(e).tech_heard_at;
  if (g.level.time < next) return;
  next = g.level.time + ms(gc::kQ2TechHeardEvery_s);
  heard(g, e, sample);
}

// A tech in the world at `at`, going `way`; `from` threw it (-1: nobody).
void tech_thrown(Q3Game& g, Q2Tech t, sh::Vec3f at, sh::Vec3f way, int32_t from) {
  Q3Ent& e = q3_spawn(g);
  const gc::Q2TechRow& row = gc::q2_tech_row(t);
  e.class_name = row.classname;
  e.count = static_cast<int32_t>(t);
  e.s.type = gc::kQ3KindGeneral;
  e.s.model = q3_model_index(g, row.model);
  constexpr auto kHalf = static_cast<float>(kTechHalf);
  e.r.mins = {-kHalf, -kHalf, -kHalf};
  e.r.maxs = {kHalf, kHalf, kHalf};
  e.r.contents = gc::kQ3Trigger;
  e.touch = Q3Touch::tech;
  e.physics_object = true;
  e.physics_bounce = 0.5f;
  e.clip_mask = gc::kQ3MaskDeadSolid;
  e.activator = from;
  e.timestamp = g.level.time;
  q3_set_origin(e, at);
  e.s.pos.kind = gc::kQ3TrGravity;
  e.s.pos.time = g.level.time;
  gc::q3_put(e.s.pos.delta, way);
  e.s.apos.kind = gc::kQ3TrLinear;
  e.s.apos.time = g.level.time;
  e.s.apos.delta[1] = static_cast<float>(kTechTurn);
  e.think = Q3Think::free;  // untouched: the set puts it elsewhere
  e.next_think = g.level.time + ms(gc::kQ2TechLies_s);
  q3_link(g.space, e);
}

// His tech leaves him, going `way`.
void tech_leaves(Q3Game& g, Q3Ent& e, sh::Vec3f way, int32_t from) {
  const Q2Tech t = tech_of(g, e);
  g.client_of(e).ps.stats[gc::kQ3StatTech] = 0;
  tech_thrown(g, t, gc::q3_vec(g.client_of(e).ps.origin), way, from);
}

// The set kept whole over this world (`q2_techs_whole`'s host).
struct TechSet {
  Q3Game& g;
  bool tech_about(Q2Tech t) const {
    const int32_t players = g.level.max_clients;
    for (int32_t n = 0; n < g.level.entity_count; ++n) {
      const Q3Ent& e = g.ents[n];
      if (!e.in_use) continue;
      if (n < players ? tech_of(g, e) == t
                      : e.touch == Q3Touch::tech && e.count == static_cast<int32_t>(t))
        return true;
    }
    return false;
  }
  void tech_place(Q2Tech t) const {
    sh::Vec3f at, angles;
    if (q3_select_spawn_point(g, {}, at, angles) < 0) return;
    float turned[3] = {0, 360 * q3_random(g), 0};
    const sh::Vec3f way = gc::q3_view_axes(turned).forward * gc::kQ2TechDrift;
    tech_thrown(g, t, at + sh::Vec3f{0, 0, gc::kQ2TechAbove}, {way.x, way.y, gc::kQ2TechHop}, -1);
  }
};

}  // namespace

void q3_flag_start(Q3Game& g) {
  g.level.hooks = g.set.grapple == "q2";
  g.level.techs = g.set.techs == "q2" && g.set.game_type != gc::kQ3GameSinglePlayer;
  if (g.level.hooks) {
    const gc::Q2HookFiles& f = gc::kQ2HookFiles;
    q3_model_index(g, f.hook);
    for (const char* s : {f.thrown, f.bites, f.hangs, f.comes_back})
      q3_sound_index(g, "sound/" + std::string(s));
  }
  if (!g.level.techs) return;
  for (const gc::Q2TechRow& row : gc::kQ2TechRows) {
    q3_model_index(g, row.model);
    q3_sound_index(g, "sound/" + std::string(row.sound));
  }
  q3_sound_index(g, "sound/" + std::string(gc::kQ2TechAmplifiedQuad));
  q3_sound_index(g, "sound/" + std::string(gc::kQ2TechTaken));
}

void q3_flag_frame(Q3Game& g) {
  if (!g.level.techs || g.level.intermission_time) return;
  TechSet set{g};
  gc::q2_techs_whole(set, seconds_in(g));
}

// THE HOOK.

void q3_hook_throw(Q3Game& g, Q3Ent& e) {
  if (!g.level.hooks) return told(g, e, gc::kQ2HookNone);
  if (!plays(g, e)) return;
  Q3Client& c = g.client_of(e);
  if (c.hook >= 0) q3_weapon_hook_free(g, g.ents[c.hook]);
  const gc::Q3PlayerState& ps = c.ps;
  const auto view = gc::q3_view_axes(ps.view_angles);
  const sh::Vec3f eyes =
      gc::q3_vec(ps.origin) + sh::Vec3f{0, 0, static_cast<float>(ps.view_height)};
  const sh::Vec3f hand = eyes + view.forward * kFromEyes + sh::Vec3f{0, 0, -kEyesUnder};
  // A wall between him and the hand: the hook starts short of it, and meets it at once.
  const gc::Q3Trace clear =
      q3_trace(g.space, g.ents, eyes, {}, {}, hand, e.s.number, gc::kQ3MaskShot);
  Q3Ent& hook = q3_launch_missile(g, e, gc::kQ3GrapplingHook, clear.end, view.forward);
  gc::q3_put(hook.s.pos.delta, view.forward * gc::kQ2HookSpeed);
  std::copy_n(ps.view_angles, 2, hook.s.apos.base);  // it points the way it was thrown
  hook.damage = gc::kQ2HookHurts;
  hook.s.other_entity = e.s.number;  // whose cable a client draws to it
  hook.s.model = q3_model_index(g, gc::kQ2HookFiles.hook);
  hook.lent_hook = true;
  c.hook = hook.s.number;
  heard(g, e, gc::kQ2HookFiles.thrown);
}

void q3_hook_let_go(Q3Game& g, Q3Ent& e) {
  Q3Client& c = g.client_of(e);
  if (c.hook < 0 || !g.ents[c.hook].lent_hook) return;
  if (c.ps.move_flags & gc::kQ3MfGrapplePull)
    c.hook_soft_until = g.level.time + ms(gc::kQ2HookSoft_s);
  q3_weapon_hook_free(g, g.ents[c.hook]);
  heard(g, e, gc::kQ2HookFiles.comes_back);
}

bool q3_hook_met(Q3Game& g, Q3Ent& hook, bool flesh) {
  if (!hook.lent_hook || !flesh) return false;
  q3_hook_let_go(g, g.ents[hook.parent]);
  return true;
}

void q3_hook_bit(Q3Game& g, const Q3Ent& hook) {
  if (!hook.lent_hook) return;
  Q3Ent& owner = g.ents[hook.parent];
  g.client_of(owner).ps.stats[gc::kQ3StatHookSpeed] = static_cast<int32_t>(gc::kQ2HookSpeed);
  heard(g, owner, gc::kQ2HookFiles.bites);
}

bool q3_hook_softens(const Q3Game& g, const Q3Ent& e) {
  const Q3Client* c = player(g, e);
  if (c == nullptr) return false;
  const bool held =
      c->hook >= 0 && g.ents[c->hook].lent_hook && (c->ps.move_flags & gc::kQ3MfGrapplePull) != 0;
  return held || g.level.time <= c->hook_soft_until;
}

// THE TECHS.

void q3_tech_touch(Q3Game& g, Q3Ent& tech, Q3Ent& other) {
  if (!other.is_client || !plays(g, other)) return;
  if (tech.activator == other.s.number && g.level.time - tech.timestamp < kOutOfHandMs) return;
  Q3Client& c = g.client_of(other);
  if (tech_of(g, other) != Q2Tech::none) {
    if (g.level.time < c.tech_told_at) return;
    c.tech_told_at = g.level.time + ms(gc::kQ2TechToldEvery_s);
    return told(g, other, gc::kQ2TechOneEach);
  }
  c.ps.stats[gc::kQ3StatTech] = tech.count;
  c.tech_heals_s = 0;
  told(g, other, gc::q2_tech_row(static_cast<Q2Tech>(tech.count)).name);
  heard(g, other, gc::kQ2TechTaken);
  q3_free(g, tech);
}

void q3_tech_drop(Q3Game& g, Q3Ent& e) {
  if (!plays(g, e) || tech_of(g, e) == Q2Tech::none) return told(g, e, "You have no tech to drop.");
  float turned[3] = {0, g.client_of(e).ps.view_angles[1], 0};
  const sh::Vec3f way = gc::q3_view_axes(turned).forward * kThrownAhead;
  tech_leaves(g, e, {way.x, way.y, gc::kQ2TechHop}, e.s.number);
}

void q3_tech_lost(Q3Game& g, Q3Ent& e) {
  if (tech_of(g, e) == Q2Tech::none) return;
  constexpr auto kFling = static_cast<float>(gc::kQ2TechFling);
  const float x = kFling * q3_crandom(g), y = kFling * q3_crandom(g);
  tech_leaves(g, e, {x, y, gc::kQ2TechHop}, -1);
}

void q3_tech_turn(Q3Game& g, Q3Ent& e) {
  if (tech_of(g, e) != Q2Tech::autodoc || !plays(g, e)) return;
  Q3Client& c = g.client_of(e);
  int32_t* const stats = c.ps.stats;
  if (!gc::q2_tech_dose(e.health, stats[gc::kQ3StatArmor], c.tech_heals_s, seconds_in(g))) return;
  stats[gc::kQ3StatHealth] = e.health;
  tech_heard(g, e, gc::q2_tech_row(Q2Tech::autodoc).sound);
}

void q3_tech_fired(Q3Game& g, Q3Ent& e) {
  const Q2Tech t = tech_of(g, e);
  if (t != Q2Tech::amplifier && t != Q2Tech::accel) return;
  const bool quad = t == Q2Tech::amplifier && g.client_of(e).ps.powerups[gc::kQ3PowerQuad] != 0;
  tech_heard(g, e, quad ? gc::kQ2TechAmplifiedQuad : gc::q2_tech_row(t).sound);
}

int32_t q3_tech_does(const Q3Game& g, const Q3Ent& by, int32_t damage) {
  return static_cast<int32_t>(gc::q2_tech_does(tech_of(g, by), static_cast<float>(damage)));
}

int32_t q3_tech_lets_through(Q3Game& g, Q3Ent& target, int32_t take) {
  if (!gc::q2_tech_shields(tech_of(g, target), static_cast<float>(take))) return take;
  tech_heard(g, target, gc::q2_tech_row(Q2Tech::shield).sound);
  return (take + 1) / 2;
}

#else  // a build without Quake II has neither

void q3_flag_start(Q3Game&) {}
void q3_flag_frame(Q3Game&) {}
void q3_hook_throw(Q3Game&, Q3Ent&) {}
void q3_hook_let_go(Q3Game&, Q3Ent&) {}
void q3_tech_drop(Q3Game&, Q3Ent&) {}
bool q3_hook_met(Q3Game&, Q3Ent&, bool) { return false; }
void q3_hook_bit(Q3Game&, const Q3Ent&) {}
bool q3_hook_softens(const Q3Game&, const Q3Ent&) { return false; }
void q3_tech_touch(Q3Game&, Q3Ent&, Q3Ent&) {}
void q3_tech_lost(Q3Game&, Q3Ent&) {}
void q3_tech_turn(Q3Game&, Q3Ent&) {}
void q3_tech_fired(Q3Game&, Q3Ent&) {}
int32_t q3_tech_does(const Q3Game&, const Q3Ent&, int32_t damage) { return damage; }
int32_t q3_tech_lets_through(Q3Game&, Q3Ent&, int32_t take) { return take; }

#endif

}  // namespace shooters_edge::server
