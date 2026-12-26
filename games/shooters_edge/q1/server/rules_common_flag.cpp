// QUAKE II'S GRAPPLE AND ITS FOUR TECHS IN THE CLASSIC RULES (classic remix's `cr_grapple q2` and
// `cr_techs q2`, told as the server's `sv_grapple` and `sv_techs`): each works as in Quake II's own
// rules, whose code it is (q2/defs/q2_hook.hpp, q2/defs/q2_tech_rules.hpp); this file is the
// classic rules' side, the hook as one of their missiles and the techs as things on their map.
//
// - **The hook** flies from the player's side when he says `hook` (the key of `+hook`), whatever
//   weapon he holds, and stays out until `unhook`, his death or something it can hurt: that it
//   hurts and leaves. Anywhere else but the sky it bites, a door or a lift taking it along, and
//   draws him in each frame. No fall hurts while it holds or just after.
// - **The techs** lie in a deathmatch: the set is kept whole a frame at a time. Each is thrown up
//   from a start, taken by touch, one to a player, and flung where he falls. `drop tech` throws
//   his ahead. The one he carries shows in the bar where Quake shows the runes.
//
// Both are settled when the map starts.
//
// ge:summary The classic rules with Quake II's grapple and techs: hook, pull, cable, the tech set
// ge:keywords grapple hook_fire hook_pull hook_touch techs tech_frame tech_touch item_tech1 sigil
// ge:keywords cr_grapple cr_techs sv_grapple sv_techs items2 time-accel disruptor-shield autodoc
// ge:skill progs shooter
// ge:test tests/shooters_edge_remix_flag_test.cpp
#include <cstdint>
#include <string_view>

#include "shooters_edge/q1/server/rules_variant.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/classic/shot_axes.hpp"
#include "shooters_edge/q2/defs/q2_arm_strings.hpp"
#include "shooters_edge/q2/defs/q2_hook.hpp"
#include "shooters_edge/q2/defs/q2_tech_rules.hpp"
#if defined(SE_RULES_CAMPAIGN)
#include "shooters_edge/q1/server/rules_campaign_q2.hpp"
#endif
#endif

namespace shooters_edge::server::rules::SE_RULES_NS {

#if SE_BUILT_Q2

namespace {

namespace gc = ge::classic;

#if defined(SE_RULES_CAMPAIGN)
constexpr int kFlagBase = kStringCount + kSqStringCount;
#else
constexpr int kFlagBase = kStringCount;
#endif

int32_t name_at(A& q, std::string_view name) { return q.str(kFlagBase + gc::q2_arm_string(name)); }

bool plays(A& q, int32_t e) {
  return q.is(q.i(e, q.L.f.classname), "player") && q.f(e, q.L.f.health) > 0 &&
         q.f(e, q.L.f.deadflag) == kDeadNo && !on(q.g(g_match_over));
}

// THE HOOK.

gc::Q2Hook hook_of(A& q, int32_t p) {
  return static_cast<gc::Q2Hook>(static_cast<int>(q.f(p, f_hook_state)));
}
void set_hook(A& q, int32_t p, gc::Q2Hook h) { q.set_f(p, f_hook_state, static_cast<float>(h)); }

void hook_heard(A& q, int32_t e, const char* sample) {
  q.sound(e, kChanWeapon, name_at(q, sample), 1, kAttnNorm);
}

void hook_away(A& q, int32_t p) {
  if (hook_of(q, p) == gc::Q2Hook::none) return;
  q.remove(q.i(p, f_hook));
  q.set_i(p, f_hook, q.world());
  set_hook(q, p, gc::Q2Hook::none);
  q.set_f(p, f_hook_soft, q.time() + static_cast<float>(gc::kQ2HookSoft_s));
  hook_heard(q, p, gc::kQ2HookFiles.comes_back);
}

void hook_fire(A& q, int32_t p) {
  hook_away(q, p);
  q.makevectors(q.v(p, q.L.f.v_angle));
  const Vec3 ahead = q.v_forward(), origin = q.v(p, q.L.f.origin);
  const Vec3 side = q.v_right() * 8.0f + Vec3{0, 0, q.v(p, q.L.f.view_ofs).z - 6};
  // A wall between him and the hand: the hook starts short of it, and meets it at once.
  q.traceline(origin + Vec3{0, 0, q.v(p, q.L.f.view_ofs).z}, origin + ahead * 24.0f + side, 1, p);
  const Vec3 from = q.gv(q.L.g.trace_endpos) - ahead;
  const int32_t h = q.spawn();
  q.set_i(h, q.L.f.owner, p);
  q.set_f(h, q.L.f.movetype, kMovetypeFlymissile);
  q.set_f(h, q.L.f.solid, kSolidBbox);
  q.set_v(h, q.L.f.velocity, ahead * gc::kQ2HookSpeed);
  q.set_v(h, q.L.f.angles, q.vectoangles(ahead));
  q.setmodel(h, name_at(q, gc::kQ2HookFiles.hook));
  q.setsize(h, {0, 0, 0}, {0, 0, 0});
  q.setorigin(h, from);
  q.set_i(h, q.L.f.touch, q.fn(fn_hook_touch));
  q.set_i(p, f_hook, h);
  q.set_f(p, f_hook_told, q.time());
  set_hook(q, p, gc::Q2Hook::flying);
  q.set_f(p, f_show_hostile, q.time() + 1);
  hook_heard(q, p, gc::kQ2HookFiles.thrown);
}

// The cable, told ten times a second while it is long enough to see.
void hook_cable(A& q, int32_t p) {
  if (q.time() < q.f(p, f_hook_told)) return;
  q.set_f(p, f_hook_told, q.time() + static_cast<float>(gc::kQ2HookCable_s));
  q.makevectors(q.v(p, q.L.f.v_angle));
  const gc::ShotAxes<Vec3> view{q.v_forward(), q.v_right(), q.v_up()};
  const Vec3 hand = q.v(p, q.L.f.origin) +
                    gc::q2_hook_cable_from(view, 1.0f, q.v(p, q.L.f.view_ofs).z);
  const Vec3 hook = q.v(q.i(p, f_hook), q.L.f.origin);
  if (q.vlen(hook - hand) < gc::kQ2HookNear) return;
  q.trailparticles(p, q.particleeffectnum(name_at(q, gc::kQ2HookCable)), hand, hook);
}

// THE TECHS.

gc::Q2Tech tech_of(A& q, int32_t e) {
  return static_cast<gc::Q2Tech>(static_cast<int>(q.f(e, f_tech)));
}

// Heard once a second at most.
void tech_heard(A& q, int32_t p, const char* sample) {
  if (q.time() < q.f(p, f_tech_heard)) return;
  q.set_f(p, f_tech_heard, q.time() + static_cast<float>(gc::kQ2TechHeardEvery_s));
  q.sound(p, kChanItem, name_at(q, sample), 1, kAttnNorm);
}

// A tech in the world at `at`, going `way`.
void tech_thrown(A& q, gc::Q2Tech t, Vec3 at, Vec3 way) {
  const gc::Q2TechRow& row = gc::q2_tech_row(t);
  const int32_t e = q.spawn();
  q.set_i(e, q.L.f.classname, name_at(q, row.classname));
  q.set_f(e, f_tech, static_cast<float>(t));
  q.set_f(e, q.L.f.flags, kFlItem);
  q.set_f(e, q.L.f.solid, kSolidTrigger);
  q.set_f(e, q.L.f.movetype, kMovetypeToss);
  q.setmodel(e, name_at(q, row.model));
  q.setsize(e, {-15, -15, -15}, {15, 15, 15});
  q.setorigin(e, at);
  q.set_v(e, q.L.f.velocity, way);
  q.set_v(e, q.L.f.avelocity, {0, 100, 0});
  q.set_i(e, q.L.f.touch, q.fn(fn_tech_touch));
  q.set_i(e, q.L.f.think, q.fn(fn_remove_self));  // untouched: the set puts it elsewhere
  q.set_f(e, q.L.f.nextthink, q.time() + static_cast<float>(gc::kQ2TechLies_s));
}

// The set kept whole over this world (`q2_techs_whole`'s host).
struct TechSet {
  A& q;
  bool tech_about(gc::Q2Tech t) const {
    const int32_t player = q.s(s_player);
    for (int32_t p = q.find(q.world(), q.L.f.classname, player); p != 0;
         p = q.find(p, q.L.f.classname, player))
      if (tech_of(q, p) == t) return true;
    const int32_t lies = name_at(q, gc::q2_tech_row(t).classname);
    return q.find(q.world(), q.L.f.classname, lies) != 0;
  }
  void tech_place(gc::Q2Tech t) const {
    const int32_t start = q.s(s_info_player_deathmatch);
    int32_t spot = q.world();
    float seen = 0;
    for (int32_t s = q.find(q.world(), q.L.f.classname, start); s != 0;
         s = q.find(s, q.L.f.classname, start)) {
      seen += 1;
      if (q.random() * seen < 1) spot = s;
    }
    if (spot == q.world()) return;
    q.makevectors({0, q.random() * 360, 0});
    tech_thrown(q, t, q.v(spot, q.L.f.origin) + Vec3{0, 0, gc::kQ2TechAbove},
                q.v_forward() * gc::kQ2TechDrift + Vec3{0, 0, gc::kQ2TechHop});
  }
};

// The one he carries, where the bar shows Quake's runes: the bits over those the level has given.
void tech_shown([[maybe_unused]] A& q, [[maybe_unused]] int32_t p) {
#if !defined(SE_RULES_CAMPAIGN)
  constexpr int kRuneBits = 5;  // the runes begin at this bit of an item word's second half
  const int runes = static_cast<int>(q.gf(q.L.g.serverflags)) & 15;
  const int t = static_cast<int>(tech_of(q, p));
  q.set_f(p, f_items2, static_cast<float>((runes | (t > 0 ? 1 << (t - 1) : 0)) << kRuneBits));
#endif
}

void tech_lost(A& q, int32_t p, Vec3 way) {
  const gc::Q2Tech t = tech_of(q, p);
  if (t == gc::Q2Tech::none) return;
  q.set_f(p, f_tech, 0);
  tech_shown(q, p);
  tech_thrown(q, t, q.v(p, q.L.f.origin), way);
}

// Time Accel: what his weapon has left to wait is halved as it is set.
void tech_hurries(A& q, int32_t p) {
  const float due = q.f(p, f_attack_finished), hand = q.f(p, f_q2_next);
  const bool fired = due > q.f(p, f_tech_due) && due > q.time();
  const gc::Q2Tech t = tech_of(q, p);
  const auto sooner = [&](float at) {
    return q.time() + (at - q.time()) / static_cast<float>(gc::q2_tech_pace(t));
  };
  if (fired) q.set_f(p, f_attack_finished, sooner(due));
  if (hand > q.f(p, f_tech_hand) && hand > q.time()) q.set_f(p, f_q2_next, sooner(hand));
  q.set_f(p, f_tech_due, q.f(p, f_attack_finished));
  q.set_f(p, f_tech_hand, q.f(p, f_q2_next));
  if (!fired) return;
  if (t == gc::Q2Tech::accel) tech_heard(q, p, gc::q2_tech_row(t).sound);
  if (t == gc::Q2Tech::amplifier)
    tech_heard(q, p,
               q.f(p, f_super_damage_finished) > q.time() ? gc::kQ2TechAmplifiedQuad
                                                          : gc::q2_tech_row(t).sound);
}

}  // namespace

void flag_precache(A& q) {
  q.set_g(g_hooks, q.is(q.cvar_string(name_at(q, "sv_grapple")), "q2") ? 1.0f : 0.0f);
  q.set_g(g_techs, q.deathmatch() != 0 && q.is(q.cvar_string(name_at(q, "sv_techs")), "q2") ? 1.0f
                                                                                           : 0.0f);
  if (on(q.g(g_hooks))) {
    const gc::Q2HookFiles& f = gc::kQ2HookFiles;
    q.precache_model(name_at(q, f.hook));
    for (const char* s : {f.thrown, f.bites, f.draws, f.hangs, f.comes_back})
      q.precache_sound(name_at(q, s));
  }
  if (on(q.g(g_techs))) {
    for (const gc::Q2TechRow& row : gc::kQ2TechRows) {
      q.precache_model(name_at(q, row.model));
      q.precache_sound(name_at(q, row.sound));
    }
    q.precache_sound(name_at(q, gc::kQ2TechAmplifiedQuad));
    q.precache_sound(name_at(q, gc::kQ2TechTaken));
  }
}

void flag_world_frame(A& q) {
  if (!on(q.g(g_techs)) || on(q.g(g_match_over))) return;
  TechSet set{q};
  gc::q2_techs_whole(set, q.time());
}

void flag_before(A& q) {
  const int32_t me = q.self();
  if (hook_of(q, me) == gc::Q2Hook::none) return;
  if (gc::q2_hook_holds(hook_of(q, me))) {
    const Vec3 to = q.v(q.i(me, f_hook), q.L.f.origin) -
                    (q.v(me, q.L.f.origin) + q.v(me, q.L.f.view_ofs));
    const float off = q.vlen(to);
    const gc::Q2Hook was = hook_of(q, me), now = gc::q2_hook_drawn(was, off);
    if (now != was) {
      set_hook(q, me, now);
      hook_heard(q, me, gc::kQ2HookFiles.hangs);
    }
    const float gravity = q.cvar(name_at(q, "sv_gravity")) * q.f(me, f_gravity);
    q.set_v(me, q.L.f.velocity, gc::q2_hook_pull(q.normalize(to), gravity));
  }
  hook_cable(q, me);
}

void flag_after(A& q) {
  const int32_t me = q.self();
  if (on(q.g(g_techs))) {
    tech_hurries(q, me);
    if (tech_of(q, me) == gc::Q2Tech::autodoc) {
      float health = q.f(me, q.L.f.health), armour = q.f(me, q.L.f.armorvalue);
      double due = static_cast<double>(q.f(me, f_tech_heals));
      if (gc::q2_tech_dose(health, armour, due, static_cast<double>(q.time()))) {
        q.set_f(me, q.L.f.health, health);
        q.set_f(me, q.L.f.armorvalue, armour);
        q.set_f(me, f_tech_heals, static_cast<float>(due));
        tech_heard(q, me, gc::q2_tech_row(gc::Q2Tech::autodoc).sound);
      }
    }
  }
  tech_shown(q, me);  // the runes too, which the word would leave out
}

bool flag_obituary(A& q, int32_t targ, int32_t attacker) {
  const int32_t how = q.i(targ, f_deathtype);
  if (!on(q.g(g_hooks)) || !q.is(how, gc::kQ2HookKills)) return false;
  say_all(q, kPrintMedium,
          {q.i(targ, q.L.f.netname), q.s(s_space), how, q.s(s_space),
           q.i(attacker, q.L.f.netname), name_at(q, gc::kQ2HookKillsTail), q.s(s_nl)});
  return true;
}

bool flag_soft_landing(A& q) {
  const int32_t me = q.self();
  return gc::q2_hook_holds(hook_of(q, me)) || q.time() <= q.f(me, f_hook_soft);
}

void flag_dies(A& q, int32_t p) {
  hook_away(q, p);
  const auto fling = [&] {
    return static_cast<float>(gc::kQ2TechFling) * (2 * q.random() - 1);
  };
  if (tech_of(q, p) == gc::Q2Tech::none) return;
  const float x = fling(), y = fling();
  tech_lost(q, p, {x, y, gc::kQ2TechHop});
}

float flag_does(A& q, int32_t attacker, float points) {
  return on(q.g(g_techs)) ? gc::q2_tech_does(tech_of(q, attacker), points) : points;
}

float flag_lets_through(A& q, int32_t targ, float taken) {
  if (!on(q.g(g_techs)) || !gc::q2_tech_shields(tech_of(q, targ), taken)) return taken;
  tech_heard(q, targ, gc::q2_tech_row(gc::Q2Tech::shield).sound);
  return q.ceil(taken / 2);
}

// float(string word, string rest) GE_ClientCommand: the player's `hook`, `unhook` and `drop tech`.
void GE_ClientCommand(A& q) {
  const int32_t me = q.self(), word = q.arg_i(0), rest = q.arg_i(1);
  q.ret_f(0);
  if (q.is(word, "hook")) {
    if (on(q.g(g_hooks)) && plays(q, me)) hook_fire(q, me);
    if (!on(q.g(g_hooks))) say_to(q, me, kPrintHigh, {name_at(q, gc::kQ2HookNone)});
    q.ret_f(1);
  } else if (q.is(word, "unhook")) {
    hook_away(q, me);
    q.ret_f(1);
  } else if (q.is(word, "drop") && q.is(rest, "tech")) {
    if (plays(q, me)) {
      q.makevectors({0, q.v(me, q.L.f.v_angle).y, 0});
      const Vec3 way = q.v_forward() * 200.0f + Vec3{0, 0, gc::kQ2TechHop};
      q.set_f(me, f_tech_left, q.time() + 1);  // out of his own hands first
      tech_lost(q, me, way);
    }
    q.ret_f(1);
  }
}

// void() hook_touch: what the hook met. Its owner's is `self.owner`.
void hook_touch(A& q) {
  const int32_t h = q.self(), met = q.other(), p = q.i(h, q.L.f.owner);
  if (met == p) return;
  const bool sky = q.pointcontents(q.v(h, q.L.f.origin)) == kContentSky;
  const bool flesh = !sky && q.f(met, q.L.f.takedamage) != 0;
  const gc::Q2HookMet what = sky     ? gc::Q2HookMet::sky
                             : flesh ? gc::Q2HookMet::flesh
                                     : gc::Q2HookMet::solid;
  if (flesh) {
    q.set_i(met, f_deathtype, name_at(q, gc::kQ2HookKills));
    damage(q, met, h, p, static_cast<float>(gc::kQ2HookHurts));
  }
  if (!gc::q2_hook_bites(what)) {
    hook_away(q, p);
    return;
  }
  hook_heard(q, h, gc::kQ2HookFiles.bites);
  hook_heard(q, p, gc::kQ2HookFiles.draws);
  q.set_v(h, q.L.f.velocity, {0, 0, 0});
  q.set_f(h, q.L.f.movetype, kMovetypeNone);
  q.set_f(h, q.L.f.solid, kSolidNot);
  q.set_i(h, q.L.f.touch, 0);
  set_hook(q, p, gc::Q2Hook::bitten);
  if (met == q.world()) return;
  q.set_i(h, q.L.f.enemy, met);  // a door, a lift: it goes along
  q.set_v(h, f_finaldest, q.v(h, q.L.f.origin) - q.v(met, q.L.f.origin));
  q.set_i(h, q.L.f.think, q.fn(fn_hook_rides));
  q.set_f(h, q.L.f.nextthink, q.time());
}

// void() hook_rides: each frame, where what it bit has gone.
void hook_rides(A& q) {
  const int32_t h = q.self();
  q.setorigin(h, q.v(q.i(h, q.L.f.enemy), q.L.f.origin) + q.v(h, f_finaldest));
  q.set_f(h, q.L.f.nextthink, q.time());
}

// void() tech_touch.
void tech_touch(A& q) {
  const int32_t me = q.self(), o = q.other();
  if (!plays(q, o) || q.time() < q.f(o, f_tech_left)) return;
  if (tech_of(q, o) != gc::Q2Tech::none) {
    if (q.time() < q.f(o, f_tech_told)) return;
    q.set_f(o, f_tech_told, q.time() + static_cast<float>(gc::kQ2TechToldEvery_s));
    say_to(q, o, kPrintHigh, {name_at(q, gc::kQ2TechOneEach)});
    return;
  }
  const gc::Q2Tech t = tech_of(q, me);
  q.set_f(o, f_tech, static_cast<float>(t));
  q.set_f(o, f_tech_heals, q.time());
  tech_shown(q, o);
  q.sound(o, kChanItem, name_at(q, gc::kQ2TechTaken), 1, kAttnNorm);
  say_to(q, o, kPrintLow, {q.s(s_you_got_the), name_at(q, gc::q2_tech_row(t).name), q.s(s_nl)});
  q.remove(me);
}

#else  // SE_BUILT_Q2

// Quake II is not in this build (SE_GAMES): there is no grapple and no tech.
void flag_precache(A& /*q*/) {}
void flag_world_frame(A& /*q*/) {}
void flag_before(A& /*q*/) {}
void flag_after(A& /*q*/) {}
bool flag_soft_landing(A& /*q*/) { return false; }
bool flag_obituary(A& /*q*/, int32_t /*targ*/, int32_t /*attacker*/) { return false; }
void flag_dies(A& /*q*/, int32_t /*p*/) {}
float flag_does(A& /*q*/, int32_t /*attacker*/, float points) { return points; }
float flag_lets_through(A& /*q*/, int32_t /*targ*/, float taken) { return taken; }
void GE_ClientCommand(A& q) { q.ret_f(0); }
void hook_touch(A& /*q*/) {}
void hook_rides(A& /*q*/) {}
void tech_touch(A& /*q*/) {}

#endif  // SE_BUILT_Q2

}  // namespace shooters_edge::server::rules::SE_RULES_NS
