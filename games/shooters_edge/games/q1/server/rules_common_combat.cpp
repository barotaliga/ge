// The arena's damage and death: what a hit does (armour first, then health, a push away from the
// blow), a blast to everything near it, a telefrag, and how a death is scored and told. A thing
// with its own `th_hurt` and `th_die` (a door, a button) answers the hit itself; a player's are
// arena_player's.
//
// ge:summary The arena's damage, blasts, telefrags and the scoring of a death in C++
// ge:keywords arena native-arena damage radius_damage telefrag score_death blow_push armour
// ge:skill quakec shooter
// ge:test tests/shooters_edge_arena_rules_test.cpp
#include <cstdint>

#include "shooter/hit_rules.hpp"
#include "shooters_edge/games/q1/server/rules_variant.hpp"

namespace shooters_edge::server::rules::SE_RULES_NS {

// score_death(targ, attacker): the frags a death is worth (+1 a kill, -1 to the killer for a
// teammate, -1 for one's own hand or the world's), told in the loaded game's words when it has
// them, else ours; nothing before the match when the game asks for quiet.
void score_death(A& q, int32_t targ, int32_t attacker) {
  if (!q.is(q.i(targ, q.L.f.classname), "player")) return;
  if (game_quiet(q)) return;
  int32_t how = q.i(targ, f_deathtype);
  const int32_t told = death_words(q, targ, attacker);
  // Quake's telefrags against the pentagram: the one who dies loses a frag; the holder gains none.
  const bool shielded = q.is(how, "deflected") | q.is(how, "satans power");
  if ((attacker == targ) | (quake_rules(q) & shielded)) {
    q.set_f(targ, q.L.f.frags, q.f(targ, q.L.f.frags) - 1);
    if (!q.is(told, "")) {
      say_all(q, kPrintMedium, {told});
    } else {
      say_all(q, kPrintMedium, {q.i(targ, q.L.f.netname), q.s(s_fragged_themselves)});
    }
    return;
  }
  if (q.is(q.i(attacker, q.L.f.classname), "player")) {
    if (midair_on(q)) {  // only a counted hit scores (common_midair.cpp)
      midair_kill(q, targ, attacker, told, how);
      return;
    }
    if (same_team(q, targ, attacker)) {
      q.set_f(attacker, q.L.f.frags, q.f(attacker, q.L.f.frags) - 1);
    } else {
      q.set_f(attacker, q.L.f.frags, q.f(attacker, q.L.f.frags) + 1);
    }
    note_frag(q, attacker, targ);
    if (flag_obituary(q, targ, attacker)) return;
    if (q2_obituary(q, targ, attacker)) return;  // a Quake II weapon's own words
    if (q3_obituary(q, targ, attacker)) return;  // a Quake III Arena weapon's own
    if (!q.is(told, "")) {
      say_all(q, kPrintMedium, {told});
      return;
    }
    if (q.is(how, "")) how = q.s(s_fragged);
    say_all(q, kPrintMedium,
            {q.i(targ, q.L.f.netname), q.s(s_was), how, q.s(s_by), q.i(attacker, q.L.f.netname),
             q.s(s_nl)});
    return;
  }
  q.set_f(targ, q.L.f.frags, q.f(targ, q.L.f.frags) - 1);
  if (!q.is(told, "")) {
    say_all(q, kPrintMedium, {told});
    return;
  }
  if (q.is(how, "")) how = q.s(s_died);
  say_all(q, kPrintMedium, {q.i(targ, q.L.f.netname), q.s(s_space), how, q.s(s_nl)});
}

// blow_push(targ, inflictor, damage): away from the blow's centre, `damage` x 8.
void blow_push(A& q, int32_t targ, int32_t inflictor, float damage) {
  if ((inflictor == q.world()) | (q.f(targ, q.L.f.movetype) != kMovetypeWalk)) return;
  Vec3 dir = q.v(targ, q.L.f.origin) -
             (q.v(inflictor, q.L.f.absmin) + q.v(inflictor, q.L.f.absmax)) * 0.5f;
  dir = q.normalize(dir);
  // Another game's weapon (common_q2_arms.cpp, common_q3_arms.cpp): its hit set's push; 1 Quake
  // II's, 2 Quake III Arena's shot along its line, 3 its blast from under its middle, 4 its
  // missile's own hit along its flight. A shot's pellets told as one blow (rules_pellets.hpp) each
  // push by their own share, so the set's most a blow is a pellet's.
  if (on(q.g(g_q2_blow))) {
    const float kick = q.g(g_q2_kick) < 0 ? damage : q.g(g_q2_kick);
    const int32_t owner = q.i(inflictor, q.L.f.owner);
    const bool own = (inflictor == targ) | (owner == targ);
    const ge::shooter::HitRules& set =
        q.g(g_q2_blow) >= 2 ? ge::shooter::kQ3Hits : ge::shooter::kQ2Hits;
    if (q.g(g_q2_blow) == 4) dir = q.normalize(q.v(inflictor, q.L.f.velocity));
    if (q.g(g_q2_blow) == 3) {
      Vec3 from = (q.v(inflictor, q.L.f.absmin) + q.v(inflictor, q.L.f.absmax)) * 0.5f;
      from.z -= set.push_lift;
      dir = q.normalize(q.v(targ, q.L.f.origin) - from);
    }
    const float pellets = q.g(g_blow_pellets) > 1 ? q.g(g_blow_pellets) : 1.0f;
    const float each = static_cast<float>(static_cast<int>(kick / pellets));
    const float push = ge::shooter::blow_push(set, each, own) * pellets;
    q.set_v(targ, q.L.f.velocity, q.v(targ, q.L.f.velocity) + dir * push);
    return;
  }
  q.set_v(targ, q.L.f.velocity, q.v(targ, q.L.f.velocity) + dir * damage * 8);
}

namespace {

// A player's blow that took `points` off another living player or a monster, kept on him until the
// frame's end, when the server tells his client (`take_client_data`, the hit marker). Nothing for a
// blow on himself, on a teammate or on a door.
void note_hit(A& q, int32_t targ, int32_t attacker, float points) {
  if ((attacker == targ) | (points <= 0)) return;
  if (!q.is(q.i(attacker, q.L.f.classname), "player")) return;
  constexpr int kMonsterFlag = 32;
  const bool player = q.is(q.i(targ, q.L.f.classname), "player");
  if (!player && !on(band(q.f(targ, q.L.f.flags), kMonsterFlag))) return;
  if (player && same_team(q, targ, attacker)) return;
  q.set_f(attacker, f_hit_dealt, q.f(attacker, f_hit_dealt) + points);
}

// Quake's own order of a hit: the quad, the armour's share, the push (and the rocket jump's
// extra on one's own blow), then the shield and the teams, then the health. Teamplay 1 and 3
// spare teammates, 1 also one's own blows; 2 spares nobody. A mover's crush spares nobody.
bool quake_damage(A& q, int32_t targ, int32_t inflictor, int32_t attacker, float amount) {
  if (q.f(attacker, f_super_damage_finished) > q.time()) {
    const bool crush = q.is(q.i(targ, f_deathtype), "squished");
    if (!crush) amount = amount * (q.deathmatch() == 4 ? 8.0f : 4.0f);
  }
  float saved = q.ceil(q.f(targ, q.L.f.armortype) * amount);
  if (saved >= q.f(targ, q.L.f.armorvalue)) {
    saved = q.f(targ, q.L.f.armorvalue);
    q.set_f(targ, q.L.f.armortype, 0);
    const float items = q.f(targ, q.L.f.items);
    q.set_f(targ, q.L.f.items, items - band(items, kItArmorAll));
  }
  q.set_f(targ, q.L.f.armorvalue, q.f(targ, q.L.f.armorvalue) - saved);
  const float taken = flag_lets_through(q, targ, q.ceil(amount - saved));
  q.set_f(targ, q.L.f.dmg_take, q.f(targ, q.L.f.dmg_take) + taken);
  q.set_f(targ, q.L.f.dmg_save, q.f(targ, q.L.f.dmg_save) + saved);
  q.set_i(targ, q.L.f.dmg_inflictor, inflictor);
  blow_push(q, targ, inflictor, amount);
  if ((attacker == targ) & (q.g(g_rj) > 1) & (inflictor != q.world()) & !on(q.g(g_q2_blow)) &
      (q.f(targ, q.L.f.movetype) == kMovetypeWalk)) {
    const Vec3 dir =
        q.normalize(q.v(targ, q.L.f.origin) -
                    (q.v(inflictor, q.L.f.absmin) + q.v(inflictor, q.L.f.absmax)) * 0.5f);
    q.set_v(targ, q.L.f.velocity, q.v(targ, q.L.f.velocity) + dir * amount * q.g(g_rj));
  }
  if (on(band(q.f(targ, q.L.f.flags), kFlGodmode))) return false;  // the cheat `god`
  if (q.f(targ, f_invincible_finished) > q.time()) {
    if (q.time() >= q.f(q.self(), f_protect_heard)) {
      q.sound(targ, kChanItem, q.s(s_protect3_wav), 1, kAttnNorm);
      q.set_f(q.self(), f_protect_heard, q.time() + 2);
    }
    return false;
  }
  const float tp = q.cvar(q.s(s_teamplay));
  if (!q.is(q.i(targ, f_deathtype), "squished") & (q.g(g_telefragging) == 0)) {
    const bool mates = same_team(q, targ, attacker);
    if (((tp == 1) | (tp == 3)) & mates) return false;
    const bool own = (tp == 1) & (attacker == targ) & q.is(q.i(targ, q.L.f.classname), "player") &
                     !q.is(q.infokey(targ, q.s(s_team)), "");
    if (own) return false;
  }
  q.set_f(targ, q.L.f.health, q.f(targ, q.L.f.health) - taken);
  note_hit(q, targ, attacker, taken + saved);
  return true;
}

// What a blow of `points` by `attacker` is worth: one that stands in another monster's place under
// classic remix (`match_harm`, client/remix/remix.hpp's `cr_monsters_match`) hits as hard as that
// one. The health is counted in whole points, so what a blow comes short of one is kept for its
// next.
float matched_harm(A& q, int32_t attacker, float points) {
  const float harm = q.f(attacker, f_match_harm);
  if (harm <= 0) return points;
  const float all = points * harm + q.f(attacker, f_match_left);
  const auto whole = static_cast<float>(static_cast<int>(all));
  q.set_f(attacker, f_match_left, all - whole);
  return whole;
}

}  // namespace

// damage(targ, inflictor, attacker, damage): `damage` points from `attacker` through `inflictor`.
void damage(A& q, int32_t targ, int32_t inflictor, int32_t attacker, float points) {
  points = matched_harm(q, attacker, points);
  if (points <= 0 && q.f(attacker, f_match_harm) > 0) return;  // short of a whole point yet
  float amount = flag_does(q, attacker, points);
  // A body that still takes blows after its death (Quake II's monsters' corpses in the campaign,
  // campaign_q2_kinds.cpp): the blow off its health, then its own `th_hurt` (a gib past its gib
  // health). Nothing else is done to it: no armour, push or pain.
  if (on(q.f(targ, q.L.f.takedamage)) & (q.f(targ, q.L.f.health) <= 0) &
      (q.f(targ, q.L.f.deadflag) == kDeadDead) & (q.i(targ, f_th_hurt) != 0)) {
    if (on(q.g(g_match_over))) return;
    q.set_f(targ, q.L.f.health, q.f(targ, q.L.f.health) - q.ceil(amount));
    q.set_ge(g_damage_attacker, attacker);
    const int32_t was = q.self();
    q.set_self(targ);
    q.call(q.i(targ, f_th_hurt));
    q.set_self(was);
    return;
  }
  if ((q.f(targ, q.L.f.takedamage) == 0) | (q.f(targ, q.L.f.health) <= 0)) return;
  if (on(q.g(g_match_over))) return;
  if (quake_rules(q) && !midair_on(q) && (q.deathmatch() != 4)) {
    if (!quake_damage(q, targ, inflictor, attacker, amount)) return;
    q.set_ge(g_damage_attacker, attacker);
    const int32_t was = q.self();
    q.set_self(targ);
    if (q.f(targ, q.L.f.health) <= 0) {
      score_death(q, targ, attacker);
      const int32_t die = q.i(q.self(), f_th_die);
      if (die != 0) {
        q.call(die);
      } else {
        player_die(q);
      }
    } else {
      const int32_t hurt = q.i(q.self(), f_th_hurt);
      if (hurt != 0) {
        q.call(hurt);
      } else {
        player_pain(q);
      }
    }
    q.set_self(was);
    return;
  }
  if (q.f(targ, f_invincible_finished) > q.time()) return;  // the shield
  {
    const bool not_tele = q.g(g_telefragging) == 0;
    const bool mates = same_team(q, targ, attacker);  // asked either way: no short circuit
    if (not_tele & mates) {
      if (team_shoves(q, targ, attacker)) blow_push(q, targ, inflictor, amount);
      return;
    }
  }
  if (q.f(attacker, f_super_damage_finished) > q.time()) {  // the quad (deathmatch 4: eight)
    if (q.deathmatch() == 4) {
      amount = amount * 8;
    } else {
      amount = amount * 4;
    }
  }
  // Midair (common_midair.cpp): the mode's push and harm on a player, or the usual way on.
  const bool midair = midair_on(q) & q.is(q.i(targ, q.L.f.classname), "player");
  if (midair) {
    amount = midair_blow(q, targ, inflictor, attacker, amount);
    if (amount < 0) return;
  }
  // Armour takes its share, as far as it lasts.
  float saved = q.ceil(q.f(targ, q.L.f.armortype) * amount);
  if (saved >= q.f(targ, q.L.f.armorvalue)) {
    saved = q.f(targ, q.L.f.armorvalue);
    q.set_f(targ, q.L.f.armortype, 0);
    const float items = q.f(targ, q.L.f.items);
    q.set_f(targ, q.L.f.items, items - band(items, kItArmorAll));
  }
  q.set_f(targ, q.L.f.armorvalue, q.f(targ, q.L.f.armorvalue) - saved);
  const float taken = flag_lets_through(q, targ, q.ceil(amount - saved));
  q.set_f(targ, q.L.f.dmg_take, q.f(targ, q.L.f.dmg_take) + taken);
  q.set_f(targ, q.L.f.dmg_save, q.f(targ, q.L.f.dmg_save) + saved);
  q.set_i(targ, q.L.f.dmg_inflictor, inflictor);
  if (!midair) blow_push(q, targ, inflictor, amount);
  if (on(band(q.f(targ, q.L.f.flags), kFlGodmode))) return;  // the cheat `god`
  // Deathmatch 4's spawn protection: the armour wore and the blow pushed, the health is spared.
  if ((q.f(targ, f_shield_finished) > q.time()) & (q.g(g_telefragging) == 0)) {
    dmm4_soaked(q, targ);
    return;
  }
  q.set_f(targ, q.L.f.health, q.f(targ, q.L.f.health) - taken);
  note_hit(q, targ, attacker, taken + saved);
  q.set_ge(g_damage_attacker, attacker);
  const int32_t was_self = q.self();
  q.set_self(targ);
  if (q.f(targ, q.L.f.health) <= 0) {
    score_death(q, targ, attacker);
    const int32_t die = q.i(q.self(), f_th_die);
    if (die != 0) {
      q.call(die);
    } else {
      player_die(q);
    }
  } else {
    const int32_t hurt = q.i(q.self(), f_th_hurt);
    if (hurt != 0) {
      q.call(hurt);
    } else {
      player_pain(q);
    }
  }
  q.set_self(was_self);
}

// Whether two bodies' boxes meet, as the map holds them (each a unit larger a side).
bool boxes_meet(A& q, int32_t a, int32_t b) {
  const Vec3 amin = q.v(a, q.L.f.absmin), amax = q.v(a, q.L.f.absmax);
  const Vec3 bmin = q.v(b, q.L.f.absmin), bmax = q.v(b, q.L.f.absmax);
  return (amin.x < bmax.x) & (amax.x > bmin.x) & (amin.y < bmax.y) & (amax.y > bmin.y) &
         (amin.z < bmax.z) & (amax.z > bmin.z);
}

// telefrag(who): `who` takes the spot: a living player whose box his own meets there dies,
// teammate or not, unless a shield holds him, when `who` dies instead.
void telefrag(A& q, int32_t who) {
  int32_t p = q.findradius(q.v(who, q.L.f.origin), 128);  // past any two bodies that can meet
  while (p != 0) {
    const int32_t next = q.i(p, q.L.f.chain);  // a death may search the world again
    if ((p != who) & q.is(q.i(p, q.L.f.classname), "player") & (q.f(p, q.L.f.health) > 0) &
        boxes_meet(q, p, who)) {
      q.set_g(g_telefragging, 1);
      if (quake_rules(q) & (q.f(p, f_invincible_finished) > q.time())) {
        // Quake's pentagram: it deflects the telefrag onto the one arriving; when both hold
        // one, both lose it and both die, each by the other's.
        if (q.f(who, f_invincible_finished) > q.time()) {
          for (const int32_t e : {p, who}) {
            q.set_f(e, f_invincible_finished, 0);
            const float items = q.f(e, q.L.f.items);
            q.set_f(e, q.L.f.items, items - band(items, kItInvulnerability));
          }
          q.set_i(p, f_deathtype, q.s(s_satans_power));
          damage(q, p, who, who, 50000);
          q.set_i(who, f_deathtype, q.s(s_satans_power));
          damage(q, who, p, p, 50000);
        } else {
          q.set_i(who, f_deathtype, q.s(s_deflected));
          damage(q, who, p, p, 50000);
        }
        q.set_g(g_telefragging, 0);
        return;
      }
      if ((q.deathmatch() == 4) & (q.f(p, f_shield_finished) > q.time())) {
        // Deathmatch 4 onto a protected player: both protected, both die; else `who` does.
        if (q.f(who, f_shield_finished) > q.time()) {
          q.set_f(p, f_shield_finished, 0);
          q.set_i(p, f_deathtype, q.s(s_telefragged));
          damage(q, p, q.world(), q.world(), 50000);
        }
        q.set_f(who, f_shield_finished, 0);
        q.set_i(who, f_deathtype, q.s(s_telefragged));
        damage(q, who, q.world(), q.world(), 50000);
        q.set_g(g_telefragging, 0);
        return;
      }
      if (q.f(p, f_invincible_finished) > q.time()) {
        q.set_i(who, f_deathtype, q.s(s_telefragged));
        damage(q, who, p, p, 50000);
        q.set_g(g_telefragging, 0);
        return;
      }
      q.set_i(p, f_deathtype, q.s(s_telefragged));
      damage(q, p, who, who, 50000);
      q.set_g(g_telefragging, 0);
    }
    p = next;
  }
}

// radius_damage(inflictor, attacker, points, ignore, how): a blast at `inflictor`: `points` less
// half the distance to each thing's centre (the attacker half that, a thing with a blast_share
// that share).
void radius_damage(A& q, int32_t inflictor, int32_t attacker, float points, int32_t ignore,
                   int32_t how) {
  int32_t e = q.findradius(q.v(inflictor, q.L.f.origin), points + 40);
  while (e != 0) {
    if ((e != ignore) & (q.f(e, q.L.f.takedamage) != 0)) {
      const Vec3 centre = q.v(e, q.L.f.origin) + (q.v(e, q.L.f.mins) + q.v(e, q.L.f.maxs)) * 0.5f;
      float d = points - 0.5f * q.vlen(q.v(inflictor, q.L.f.origin) - centre);
      if (e == attacker) d = d * 0.5f;
      if (on(q.f(e, f_blast_share))) d = d * q.f(e, f_blast_share);
      const bool seen = !quake_rules(q) || quake_sees(q, inflictor, e);
      if ((d > 0) & seen) {
        q.set_i(e, f_deathtype, how);
        damage(q, e, inflictor, attacker, d);
      }
    }
    e = q.i(e, q.L.f.chain);
  }
  // Quake's: the bodies lying about take it too, and burst (its gib models are the packs').
  if (quake_rules(q)) quake_blast_bodies(q, inflictor, points);
}

}  // namespace shooters_edge::server::rules::SE_RULES_NS
