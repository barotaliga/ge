// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE III ARENA'S COMBAT: a hit taken, a blast, a death.
//
// - **A hit** (`q3_damage`): a mover is used by it and nothing more. A player is pushed, then
//   shielded or not (a team mate with friendly fire off, god mode), then the battle suit halves
//   it and the armour takes its share (shooters_edge/games/q3/defs/q3_body.hpp works the numbers);
//   the attacker's hit count moves (down for a team mate), the victim's frame sums the hit for his
//   view's kick, and at no health left he dies. A corpse only loses health until it is gibbed.
// - **A blast** (`q3_radius_damage`): everything hurtable whose box is within the radius and in
//   sight of the middle (five lines: the box's middle and four points 15 units round it) takes
//   the damage less by the distance, pushed from 24 units under itself.
// - **A death** (`q3_die_player`): an obituary for everyone, the score (one down for a suicide,
//   a team kill or the world's doing; one up and the rewards for a kill: two within three
//   seconds is "excellent", by the gauntlet "humiliation"), the weapon in hand and the powers
//   dropped, the scoreboard shown, and the body left as a corpse that can still be gibbed: gibbed
//   at once at 40 under, else one of three death animations in turn.
//
// ge:summary Quake III Arena's rules: damage taken, blasts, deaths, scores, dropped items
// ge:keywords q3 q3-combat damage knockback armour battle-suit friendly-fire god-mode
// ge:keywords radius-damage can-damage player-die obituary add-score score-plum rewards
// ge:keywords excellent gauntlet toss-items look-at-killer gib body-die death-animation
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#include <algorithm>
#include <span>
#include <utility>

#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/server/q3_flag_things.hpp"
#include "shooters_edge/games/q3/server/q3_rules.hpp"

namespace shooters_edge::server {

namespace {

constexpr int32_t kBodyLiesMs = 1700;  // no rising before the death has played
constexpr float kCorpseTop = -8;       // a corpse's box ends under its origin
constexpr float kNearCapture = 200;
constexpr int32_t kLeastHealth = -999;
constexpr float kPowerFan = 45;  // degrees between the powers a dead player throws

// Whose flag each carried power is, in the order a death looks for one.
struct FlagHome {
  int32_t power, team;
};
constexpr FlagHome kFlagHomes[] = {{gc::kQ3PowerNeutralFlag, gc::kQ3TeamFree},
                                   {gc::kQ3PowerRedFlag, gc::kQ3TeamRed},
                                   {gc::kQ3PowerBlueFlag, gc::kQ3TeamBlue}};

// The flag `c` carries goes home (and out of his hands when `taken`): false when he has none.
bool send_flag_home(Q3Game& g, Q3Client& c, bool taken) {
  for (const FlagHome& f : kFlagHomes) {
    if (!c.ps.powerups[f.power]) continue;
    q3_team_return_flag(g, f.team);
    if (taken) c.ps.powerups[f.power] = 0;
    return true;
  }
  return false;
}

// The stand a flag carrier of `team` was running for, while its flag stands there: -1 when it
// is away.
int32_t goal_stand(const Q3Game& g, int32_t team) {
  const bool to_own_base = g.set.game_type == gc::kQ3GameCaptureTheFlag;
  const std::string_view stand =
      (team == gc::kQ3TeamBlue) == to_own_base ? "team_CTF_blueflag" : "team_CTF_redflag";
  for (int32_t at = q3_find_class(g, -1, stand); at >= 0; at = q3_find_class(g, at, stand))
    if (!(g.ents[at].flags & kQ3FlDroppedItem))
      return g.ents[at].r.sv_flags & kQ3SvNoClient ? -1 : at;
  return -1;
}

// A carrier felled within 200 units of where he would have scored: his client and his killer's
// are told (a bit flipped each).
void mark_near_capture(Q3Game& g, Q3Client& c, Q3Ent& by) {
  if (!q3_carried_flag(c.ps)) return;
  const int32_t stand = goal_stand(g, c.sess.team);
  if (stand < 0) return;
  const sh::Vec3f gap = gc::q3_vec(c.ps.origin) - gc::q3_vec(g.ents[stand].s.origin);
  if (sh::length(gap) >= kNearCapture) return;
  for (Q3Client* told : {&c, by.is_client ? &g.client_of(by) : nullptr})
    if (told) told->ps.persistant[gc::kQ3PersPlayerEvents] ^= kQ3PlayerEventHolyShit;
}

void burst(Q3Game& g, Q3Ent& body, int32_t killer) {
  q3_kamikaze_defused(g, body);
  q3_add_event(g, body, gc::kQ3EvGibPlayer, killer);
  body.r.contents = 0;
  body.s.type = gc::kQ3KindInvisible;
  body.take_damage = false;
}

// The weapon a dead player leaves: the one in hand unless everybody has it, where one he is
// changing to counts when he owns it; nothing without ammunition.
int32_t weapon_left(const Q3Ent& self, const Q3Client& c) {
  const auto common = [](int32_t w) { return w == gc::kQ3Machinegun || w == gc::kQ3GrapplingHook; };
  int32_t weapon = self.s.weapon;
  if (common(weapon)) {
    if (c.ps.weapon_state == gc::kQ3WeaponDropping) weapon = c.pers.cmd.weapon;
    if (weapon >= gc::kQ3TeamArenaWeaponCount) return gc::kQ3WeaponNone;
    if (!(c.ps.stats[gc::kQ3StatWeapons] & (1 << weapon))) return gc::kQ3WeaponNone;
  }
  const bool worth = weapon > gc::kQ3Machinegun && !common(weapon) && c.ps.ammo[weapon];
  return worth ? weapon : gc::kQ3WeaponNone;
}

// One death being worked out.
struct Death {
  Q3Game& g;
  Q3Ent& self;
  Q3Client& c;
  Q3Ent& by;  // who is to blame (the world's entity for nobody)
  int32_t inflictor, attacker, means;
  int32_t killer = gc::kQ3EntityWorld;  // the player to name, else the world
};

// How each means of death is written in the match's log.
constexpr std::string_view kMeansLogged[gc::kQ3MeansCount] = {
    "MOD_UNKNOWN", "MOD_SHOTGUN",        "MOD_GAUNTLET",       "MOD_MACHINEGUN",
    "MOD_GRENADE", "MOD_GRENADE_SPLASH", "MOD_ROCKET",         "MOD_ROCKET_SPLASH",
    "MOD_PLASMA",  "MOD_PLASMA_SPLASH",  "MOD_RAILGUN",        "MOD_LIGHTNING",
    "MOD_BFG",     "MOD_BFG_SPLASH",     "MOD_WATER",          "MOD_SLIME",
    "MOD_LAVA",    "MOD_CRUSH",          "MOD_TELEFRAG",       "MOD_FALLING",
    "MOD_SUICIDE", "MOD_TARGET_LASER",   "MOD_TRIGGER_HURT",   "MOD_GRAPPLE",
    "MOD_NAIL",    "MOD_CHAINGUN",       "MOD_PROXIMITY_MINE", "MOD_KAMIKAZE",
    "MOD_JUICED"};

// Everyone is told who died, by whom and how, and the log keeps it.
void announce(const Death& d) {
  const bool by_player = d.killer != gc::kQ3EntityWorld;
  const bool known = d.means >= 0 && d.means < gc::kQ3MeansCount;
  q3_log(d.g, gc::log_kill({.killer = d.killer,
                            .victim = d.self.s.number,
                            .means = d.means,
                            .killer_name = by_player ? d.g.clients[d.killer].pers.name : "",
                            .victim_name = d.c.pers.name,
                            .means_name = known ? kMeansLogged[d.means] : "<bad obituary>"}));
  Q3Ent& notice = q3_temp_entity(d.g, d.self.r.origin, gc::kQ3EvObituary);
  notice.r.sv_flags = kQ3SvBroadcast;
  gc::Q3EntityState& s = notice.s;
  s.other_entity2 = d.killer;
  s.other_entity = d.self.s.number;
  s.event_parm = gc::q3_means_told(d.means, d.g.set.team_arena);
}

// One down for a suicide, a team kill or the world's doing; one up for a kill, with its awards.
void settle_scores(const Death& d) {
  Q3Game& g = d.g;
  const sh::Vec3f where = d.self.r.origin;
  if (!d.by.is_client) return q3_add_score(g, d.self, where, -1);
  Q3Client& killer = g.client_of(d.by);
  killer.last_killed_client = d.self.s.number;
  if (&d.by == &d.self || q3_same_team(g, d.self, d.by)) return q3_add_score(g, d.by, where, -1);
  q3_add_score(g, d.by, where, 1);
  if (d.means == gc::kQ3MeansGauntlet) {
    q3_award(g, killer, gc::kQ3EfAwardGauntlet, gc::kQ3PersGauntletFrag);
    // The victim's client plays the humiliation too.
    d.c.ps.persistant[gc::kQ3PersPlayerEvents] ^= kQ3PlayerEventGauntlet;
  }
  const int32_t since_last = g.level.time - std::exchange(killer.last_kill_time, g.level.time);
  if (since_last < kQ3RewardWindowMs)
    q3_award(g, killer, gc::kQ3EfAwardExcellent, gc::kQ3PersExcellent);
}

// The player's entity becomes his corpse, facing who killed him: burst at once, or fallen by
// one of three animations in turn and still there to be burst.
void lay_out(const Death& d, bool may_burst) {
  Q3Game& g = d.g;
  Q3Ent& self = d.self;
  gc::Q3PlayerState& ps = d.c.ps;
  gc::Q3EntityState& s = self.s;
  s.loop_sound = s.powerups = 0;
  s.weapon = gc::kQ3WeaponNone;
  self.r.maxs.z = g.set.body != nullptr ? g.set.body->dead_top : kCorpseTop;
  self.r.contents = gc::kQ3Corpse;
  self.take_damage = true;

  int32_t faced = -1;
  for (const int32_t who : {d.inflictor, d.attacker})
    if (who >= 0 && who != s.number) faced = who;
  const sh::Vec3f lies_at = gc::q3_vec(s.pos.base);
  const float yaw =
      faced < 0 ? s.angles[1] : gc::q3_yaw_of(gc::q3_vec(g.ents[faced].s.pos.base) - lies_at);
  ps.stats[gc::kQ3StatDeadYaw] = static_cast<int32_t>(yaw);
  s.angles[0] = s.angles[2] = 0;
  std::ranges::copy(s.angles, ps.view_angles);

  d.c.respawn_time = g.level.time + kBodyLiesMs;
  std::ranges::fill(ps.powerups, 0);
  if (d.means == gc::kQ3MeansSuicide || (may_burst && self.health <= gc::kQ3GibHealth)) {
    burst(g, self, d.killer);
  } else {
    constexpr int32_t kFalls[] = {gc::kQ3AnimDeath1, gc::kQ3AnimDeath2, gc::kQ3AnimDeath3};
    int32_t& next = g.level.death_anim;
    const int32_t turn = std::exchange(next, (next + 1) % 3);
    for (int32_t* const anim : {&ps.legs_anim, &ps.torso_anim})
      *anim = (~*anim & gc::kQ3AnimToggle) | kFalls[turn];
    // A body that should have burst but may not stays just above it.
    self.health = std::max<int32_t>(self.health, gc::kQ3GibHealth + 1);
    self.die = Q3Die::body;
    q3_add_event(g, self, gc::kQ3EvDeath1 + turn, d.killer);
    if (s.flags & gc::kQ3EfKamikaze) q3_kamikaze_death_timer(g, self);
  }
  q3_link(g.space, self);
}

// What a hit takes from a player's health, with all it does to him on the way.
int32_t strike_player(Q3Game& g, Q3Ent& target, Q3Ent& by, const Q3Strike& hit) {
  Q3Client& c = g.client_of(target);
  const bool own = &by == &target;
  const bool mate = q3_same_team(g, target, by);
  // A kamikaze reaches friends; a mine bursting in a sphere does too.
  const bool wide = (hit.flags & kQ3DamageNoTeamProtection) || hit.means == gc::kQ3MeansJuiced;
  const bool by_player = by.is_client && !own;
  // Another game's weapon pushes by its own speed a point and its own most, under the server's
  // scale all the same.
  const bool foreign = hit.hits != &sh::kQ3Hits;
  const float own_speed = own ? hit.hits->push_own : hit.hits->push_a_point;
  const float push_scale =
      foreign ? g.set.knockback * own_speed / sh::kQ3Hits.push_a_point : g.set.knockback;
  const gc::Q3Blow blow{
      .damage = hit.damage,
      .flags = hit.flags,
      .means = hit.means,
      .aimed = hit.dir != nullptr,
      .dir = hit.dir && !c.noclip ? *hit.dir : sh::Vec3f{},
      .by_self = own,
      .by_other_player = by_player,
      .dealer_max_health = by_player ? q3_dealer_most(g.client_of(by).ps) : 100,
      .push_most = static_cast<int32_t>(hit.hits->push_most),
      .knock = hit.knock,
  };
  const gc::Q3Target shield{
      .noclip = c.noclip,
      .no_knockback = (target.flags & kQ3FlNoKnockback) != 0,
      .shielded = (target.flags & kQ3FlGodMode) ||
                  (mate && !own && !g.set.friendly_fire && !wide) || q3_mine_spares(g, target, hit),
      .worn = g.set.worn_items,
  };
  gc::Q3Hurt hurt = gc::q3_hurt(c.ps, blow, shield, push_scale);
  // The caller's direction comes back at unit length (scaled once, as the push was), unless the
  // player was noclipping: nothing reaches one, and the direction is left as it came.
  if (hit.dir && !c.noclip) sh::normalize(*hit.dir);
  if (hurt.suit) q3_add_event(g, target, gc::kQ3EvPowerupBattleSuit, 0);
  if (!hurt.landed) return 0;
  hurt.take = q3_tech_lets_through(g, target, hurt.take);
  if (g.set.debug_damage) {
    // The time, whom it struck, the health before, what it takes and what the armour kept.
    q3_print(g, std::to_string(g.level.time) + ": client:" + std::to_string(target.s.number) +
                    " health:" + std::to_string(target.health) + " damage:" +
                    std::to_string(hurt.take) + " armor:" + std::to_string(hurt.armour) + "\n");
  }

  // The dealer's hit count (down for a team mate), and what his client shows of the victim:
  // the health and the armour before this hit.
  const int32_t kind = target.s.type;
  if (by_player && target.health > 0 && kind != gc::kQ3KindMissile && kind != gc::kQ3KindGeneral) {
    int32_t* const dealer = g.client_of(by).ps.persistant;
    dealer[gc::kQ3PersHits] += mate ? -1 : 1;
    dealer[gc::kQ3PersAttackeeArmor] =
        target.health << 8 | (c.ps.stats[gc::kQ3StatArmor] + hurt.armour);
  }
  // What the frame's end makes one kick of.
  c.damage_knockback += hurt.push;
  c.damage_blood += hurt.take;
  c.damage_armor += hurt.armour;
  c.damage_from_world = hit.dir == nullptr;
  c.damage_from = hit.dir ? *hit.dir : target.r.origin;
  c.ps.persistant[gc::kQ3PersAttacker] = by.s.number;
  if (g.set.game_type == gc::kQ3GameCaptureTheFlag || g.set.game_type == gc::kQ3GameOneFlag)
    q3_team_check_hurt_carrier(g, target, by);
  c.last_hurt_means = hit.means;
  c.last_hurt_client = by.s.number;
  return hurt.take;
}

// What a hit takes from anything else (a corpse): only health, a point at least.
int32_t strike_thing(const Q3Game& g, const Q3Ent& target, const Q3Ent& by, const Q3Strike& hit) {
  if (hit.dir) sh::normalize(*hit.dir);
  if ((target.flags & kQ3FlGodMode) && !(hit.flags & kQ3DamageNoProtection)) return 0;
  const int32_t scaled =
      by.is_client ? hit.damage * q3_dealer_most(g.client_of(by).ps) / 100 : hit.damage;
  return std::max(scaled, 1);
}

}  // namespace

int32_t q3_item_of_power(int32_t power) {
  for (const gc::Q3ItemKind kind :
       {gc::kQ3ItemPowerup, gc::kQ3ItemTeam, gc::kQ3ItemPersistantPowerup})
    if (const int32_t item = gc::q3_find_item(kind, power, true))
      return item;  // the base game holds none of the pack's powers
  return 0;
}

void q3_award(const Q3Game& g, Q3Client& c, int32_t flag, int32_t counter) {
  c.reward_time = g.level.time + kQ3RewardShownMs;
  c.ps.entity_flags = (c.ps.entity_flags & ~kQ3EfAwards) | flag;
  ++c.ps.persistant[counter];
}

void q3_add_score(Q3Game& g, Q3Ent& e, sh::Vec3f origin, int32_t score) {
  if (!e.is_client || g.level.warmup_time) return;
  // The number floats up where it was made, for the scorer alone.
  Q3Ent& plum = q3_temp_entity(g, origin, gc::kQ3EvScorePlum);
  q3_only_for(plum, e.s.number);
  plum.s.time = score;
  plum.s.other_entity = e.s.number;
  int32_t* const tally = g.client_of(e).ps.persistant;
  tally[gc::kQ3PersScore] += score;
  if (g.set.game_type == gc::kQ3GameTeam) g.level.team_scores[tally[gc::kQ3PersTeam]] += score;
  q3_calculate_ranks(g);
}

void q3_toss_client_items(Q3Game& g, Q3Ent& self) {
  const Q3Client& c = g.client_of(self);
  if (const int32_t weapon = weapon_left(self, c))
    q3_drop_item(g, self, gc::q3_find_item(gc::kQ3ItemWeapon, weapon, true), 0);
  if (g.set.game_type == gc::kQ3GameTeam) return;
  // The powers still running, fanned out, each with the time it had left.
  float angle = kPowerFan;
  for (int32_t power = 1; power < gc::kQ3PowerCount; ++power) {
    if (c.ps.powerups[power] <= g.level.time) continue;
    const int32_t item = q3_item_of_power(power);
    if (!item) continue;
    q3_throw_power(g, self, item, power, angle);
    angle += kPowerFan;
  }
}

void q3_die_body(Q3Game& g, Q3Ent& self) {
  if (self.health > gc::kQ3GibHealth) return;
  if (g.set.blood)
    burst(g, self, 0);
  else
    self.health = gc::kQ3GibHealth + 1;
}

void q3_die_player(Q3Game& g, Q3Ent& self, const Q3Kill& how) {
  Q3Client& c = g.client_of(self);
  if (g.level.intermission_time || c.ps.move_type == gc::kQ3MoveDead) return;
  const int32_t inflictor = how.inflictor, means = how.means;
  const int32_t attacker = how.attacker < 0 ? gc::kQ3EntityWorld : how.attacker;
  Death d{g, self, c, g.ents[attacker], inflictor, attacker, means};
  if (const int32_t named = d.by.s.number; named >= 0 && named < gc::kQ3MaxClients)
    d.killer = named;

  mark_near_capture(g, c, d.by);
  if (c.hook >= 0) q3_weapon_hook_free(g, g.ents[c.hook]);
  q3_mine_dies_with(g, self);
  c.ps.move_type = gc::kQ3MoveDead;
  announce(d);
  self.enemy = attacker;
  ++c.ps.persistant[gc::kQ3PersKilled];
  settle_scores(d);
  q3_team_frag_bonuses(g, self, inflictor, attacker);

  // A carrier who kills himself sends the flag home at once. Where nothing may be dropped his
  // things are lost with him, and a flag goes home from there too.
  if (means == gc::kQ3MeansSuicide) send_flag_home(g, c, true);
  const int32_t place = q3_point_contents(g.space, g.ents, self.r.origin, -1);
  const bool no_drop = (static_cast<uint32_t>(place) & gc::kQ3NoDrop) != 0;
  if (no_drop)
    send_flag_home(g, c, false);
  else
    q3_toss_client_items(g, self);
  q3_drop_persistent(g, self);
  q3_tech_lost(g, self);
  if (g.set.game_type == gc::kQ3GameHarvester) q3_toss_cubes(g, self);

  // The scores, for the dead and for whoever watches him.
  q3_send_scores(g, self);
  for (int32_t i = 0; i < g.level.max_clients; ++i) {
    const Q3Client& w = g.clients[i];
    const bool watching =
        w.pers.connected == Q3Connected::yes && w.sess.team == gc::kQ3TeamSpectator;
    if (watching && w.sess.spectator_client == self.s.number) q3_send_scores(g, g.ents[i]);
  }
  lay_out(d, g.set.blood && !no_drop);
}

void q3_damage(Q3Game& g, Q3Ent& target, Q3Strike hit) {
  if (!target.take_damage || g.level.intermission_queued) return;
  if (q3_sphere_spares(g, target, hit)) return;
  const int32_t inflictor = hit.inflictor < 0 ? gc::kQ3EntityWorld : hit.inflictor;
  const int32_t attacker = hit.attacker < 0 ? gc::kQ3EntityWorld : hit.attacker;
  // Shooting a door or a button at rest uses it, and that is all.
  if (target.s.type == gc::kQ3KindMover) {
    if (target.mover_at == Q3MoverAt::first && target.use != Q3Use::none)
      q3_use(g, target, attacker);
    return;
  }
  Q3Ent& by = g.ents[attacker];
  if (g.set.game_type == gc::kQ3GameObelisk && q3_obelisk_spared(g, target, by)) return;
  if (const int32_t does = by.is_client ? q3_tech_does(g, by, hit.damage) : hit.damage;
      does != hit.damage) {
    // A tech's harm pushes no harder than the blow without it: his handicap and the most count.
    if (hit.knock < 0) {
      const int32_t whole =
          &by == &target ? hit.damage : hit.damage * q3_dealer_most(g.client_of(by).ps) / 100;
      hit.knock = std::min(whole, static_cast<int32_t>(hit.hits->push_most));
    }
    hit.damage = does;
  }
  const int32_t take =
      target.is_client ? strike_player(g, target, by, hit) : strike_thing(g, target, by, hit);
  if (!take) return;
  target.health -= take;
  if (target.is_client) g.client_of(target).ps.stats[gc::kQ3StatHealth] = target.health;
  if (target.health > 0) {
    if (target.die == Q3Die::obelisk) q3_obelisk_pain(g, target, attacker, take);
    return;
  }
  if (target.is_client) target.flags |= kQ3FlNoKnockback;
  target.health = std::max(target.health, kLeastHealth);
  target.enemy = attacker;
  q3_die(g, target, {inflictor, attacker, take, hit.means});
}

bool q3_can_damage(Q3Game& g, const Q3Ent& target, sh::Vec3f origin, const sh::HitRules& hits) {
  // Round a corner the first line may be blocked while one beside it is not. The first also
  // counts when it ends on the target itself.
  const auto lines =
      sh::blast_sight(hits, sh::hit_body(target.r.origin, target.r.absmin, target.r.absmax));
  for (size_t n = 0; n < lines.size(); ++n) {
    const gc::Q3Trace t =
        q3_trace(g.space, g.ents, origin, {}, {}, lines[n], gc::kQ3EntityNone, gc::kQ3MaskSolid);
    if (t.fraction == 1.0f || (n == 0 && t.entity == target.s.number)) return true;
  }
  return false;
}

bool q3_radius_damage(Q3Game& g, const Q3Blast& blast) {
  const sh::HitRules& hits = *blast.hits;
  const float radius = std::max(sh::blast_radius(hits, blast.damage, blast.radius), 1.0f);
  const sh::Vec3f reach{radius, radius, radius};
  int32_t near[gc::kQ3MaxEntities];
  const int count = q3_entities_in_box(g.space, g.ents, blast.origin - reach, blast.origin + reach,
                                       near, gc::kQ3MaxEntities);
  bool hurt_someone = false;
  for (const int32_t slot : std::span(near, static_cast<size_t>(count))) {
    Q3Ent& e = g.ents[slot];
    if (slot == blast.ignore || !e.take_damage) continue;
    const sh::HitBody body = sh::hit_body(e.r.origin, e.r.absmin, e.r.absmax);
    const float points = sh::blast_points(hits, blast.origin, blast.damage, blast.radius, body);
    if (points < 0 || !q3_can_damage(g, e, blast.origin, hits)) continue;
    hurt_someone |= q3_counts_as_hit(g, e, blast.attacker);
    sh::Vec3f push = sh::blast_push_way(hits, blast.origin, body);
    q3_damage(g, e,
              {.damage = static_cast<int32_t>(points),
               .means = blast.means,
               .flags = kQ3DamageRadius,
               .attacker = blast.attacker,
               .dir = &push,
               .point = &blast.origin,
               .hits = &hits});
  }
  return hurt_someone;
}

}  // namespace shooters_edge::server
