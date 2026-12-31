// The arena's items: health, armour, ammunition, weapons, backpacks and the powers lying on the
// map. Each is a trigger a living player picks up by touching; it is gone for its respawn time,
// then comes back with a sound. What a pickup prints names the item in the loaded game's words
// when its profile gives them (`name_of`), in ours when it gives none.
//
//   item_health  25 (spawnflags 1: 15; 2: 100 that may go to 250 and decays a point a second) 20 s
//   item_armor1  100 at 30 %   item_armor2  150 at 60 %   item_armorInv  200 at 80 %            20
//   s item_shells 20  item_spikes 25  item_rockets 5  item_cells 6 (spawnflags 1: twice) 20 s
//   weapon_*     the weapon and some of its ammunition                                         30 s
//   the quad (four times the damage), the shield (no damage taken), the cloak (seen as a
//   pair of eyes) and the hazard suit (air under water, no slime, lava a fifth as often), 30 s
//   each; a second suit taken starts its 30 s again                                          60 s
//
// A dead player leaves their backpack, and where the arena's settings ask it (`drop_on_death`)
// their quad, cloak or suit with the time it had left (`power_drop`, `dropped_power_touch`).
//
// ge:summary The arena's pickups (health, armour, ammunition, weapons, packs, powers) in C++
// ge:keywords arena native-arena items pickup item_health item_armor1 backpack power_frame
// ge:keywords ammo_give weapon_touch quad shield cloak ring invisibility power_drop
// ge:keywords dropped-power sv_dropquad sv_dropring sv_dropsuit hazard-suit biosuit envirosuit
// ge:skill quakec shooter
// ge:test tests/shooters_edge_arena_rules_test.cpp
#include <cstdint>

#include "shooters_edge/games/q1/defs/q1_body.hpp"
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_body.hpp"
#endif
#include "shooters_edge/games/q1/server/rules_variant.hpp"

namespace shooters_edge::server::rules::SE_RULES_NS {

namespace gc = ge::classic;

namespace {

constexpr float kMaxShells = 100;
constexpr float kMaxNails = 200;
constexpr float kMaxRockets = 100;
constexpr float kMaxCells = 100;
constexpr float kPowerTime = 30;

// Takes the item away for its respawn time, its targets fired.
void item_taken(A& q) {
  const int32_t me = q.self();
  q.sound(q.other(), kChanItem, q.i(me, q.L.f.noise), 1, kAttnNorm);
  q.stuffcmd(q.other(), q.s(s_bf));
  q.set_f(me, q.L.f.solid, kSolidNot);
  q.set_f(me, q.L.f.modelindex, 0);
  q.set_f(me, q.L.f.nextthink, q.time() + q.f(me, f_respawn_time));
  q.set_i(me, q.L.f.think, q.fn(fn_item_return));
  if (!items_come_back(q)) {
    q.set_f(me, q.L.f.nextthink, q.time());
    q.set_i(me, q.L.f.think, q.fn(fn_remove_self));
  }
  q.set_ge(g_activator, q.other());
  use_targets(q);
}

// Common setup: a trigger box on the floor, its model and pick-up sound.
void item_start(A& q, int32_t mdl, int32_t snd, Vec3 lo, Vec3 hi, float respawn) {
  if (!q.is(mdl, "")) q.precache_model(mdl);  // the old box of no kind has none
  q.precache_sound(snd);
  if (midair_on(q)) {  // nothing lies on the map in midair
    q.remove(q.self());
    return;
  }
  q.setmodel(q.self(), mdl);
  const int32_t me = q.self();
  q.set_i(me, q.L.f.noise, snd);
  q.set_f(me, q.L.f.flags, kFlItem);
  q.set_f(me, q.L.f.solid, kSolidTrigger);
  q.set_f(me, q.L.f.movetype, kMovetypeToss);
  q.set_f(me, f_respawn_time, quake_rules(q) ? quake_item_respawn(q, respawn) : respawn);
  q.setsize(me, lo, hi);
  q.set_v(me, q.L.f.origin, q.v(me, q.L.f.origin) + Vec3{0, 0, 6});
  if (q.droptofloor() == 0) {
    q.dprint({q.s(s_fell_out), q.vtos(q.v(q.self(), q.L.f.origin)), q.s(s_nl)});
    q.remove(q.self());
  }
}

// A living player who may pick things up.
bool can_pick_up(A& q) {
  const int32_t o = q.other();
  return q.is(q.i(o, q.L.f.classname), "player") & (q.f(o, q.L.f.health) > 0) &
         (q.g(g_match_over) == 0);
}

// And may take health, armour or a pack: in deathmatch 4 not while a shield holds him.
bool can_heal(A& q) {
  if (!can_pick_up(q)) return false;
  const bool not_dm4 = q.deathmatch() != 4;
  const bool open = !dmm4_shielded(q, q.other());
  return not_dm4 | open;
}

// Adds to `other`'s ammunition up to the maxima; true when anything was taken.
bool ammo_give(A& q, float shells, float nails, float rockets, float cells) {
  const int32_t o = q.other();
  auto sum = [&] {
    return q.f(o, q.L.f.ammo_shells) + q.f(o, q.L.f.ammo_nails) + q.f(o, q.L.f.ammo_rockets) +
           q.f(o, q.L.f.ammo_cells);
  };
  const float before = sum();
  // Another game's weapons (classic remix) carry to that game's limits, kept in the world's own
  // ammunition fields by arsenal_keep (0: Quake's).
  const int32_t w = q.world();
  const auto most = [&](int f, float own) { return q.f(w, f) > 0 ? q.f(w, f) : own; };
  q.set_f(o, q.L.f.ammo_shells,
          min_of(q.f(o, q.L.f.ammo_shells) + shells, most(q.L.f.ammo_shells, kMaxShells)));
  q.set_f(o, q.L.f.ammo_nails,
          min_of(q.f(o, q.L.f.ammo_nails) + nails, most(q.L.f.ammo_nails, kMaxNails)));
  q.set_f(o, q.L.f.ammo_rockets,
          min_of(q.f(o, q.L.f.ammo_rockets) + rockets, most(q.L.f.ammo_rockets, kMaxRockets)));
  q.set_f(o, q.L.f.ammo_cells,
          min_of(q.f(o, q.L.f.ammo_cells) + cells, most(q.L.f.ammo_cells, kMaxCells)));
  return sum() > before;
}

// `self`'s own ammunition given to `other`.
bool ammo_give_own(A& q) {
  const int32_t me = q.self();
  return ammo_give(q, q.f(me, q.L.f.ammo_shells), q.f(me, q.L.f.ammo_nails),
                   q.f(me, q.L.f.ammo_rockets), q.f(me, q.L.f.ammo_cells));
}

// `other` takes `self`'s weapon in hand when `better` says so (a weapon on the map and a pack ask
// it differently), else the status bar is shown afresh.
void take_in_hand(A& q, bool (*better)(A&, int32_t pickup, float had), float had) {
  const int32_t was_self = q.self();
  q.set_self(q.other());
  if (better(q, was_self, had)) {
    weapon_set(q, q.f(was_self, q.L.f.weapon));
  } else {
    weapon_show(q);
  }
  q.set_self(was_self);
}

// A weapon on the map: new to him and ranked above the one he holds.
bool weapon_better(A& q, int32_t pickup, float had) {
  if (quake_rules(q)) return quake_takes_in_hand(q, q.f(pickup, q.L.f.weapon), false);
  const bool fresh = had == 0;
  const bool ranked =
      weapon_rank(q.f(q.self(), q.L.f.weapon)) < weapon_rank(q.f(pickup, q.L.f.weapon));
  return fresh & ranked;
}

// A pack: it holds a weapon new to him, ranked below the one he holds (as the rule reads).
bool pack_better(A& q, int32_t pickup, float had) {
  if (quake_rules(q))
    return (q.f(pickup, q.L.f.weapon) != 0) &&
           quake_takes_in_hand(q, q.f(pickup, q.L.f.weapon), true);
  const bool fresh = had == 0;
  const bool has = q.f(pickup, q.L.f.weapon) != 0;
  const bool ranked =
      weapon_rank(q.f(pickup, q.L.f.weapon)) < weapon_rank(q.f(q.self(), q.L.f.weapon));
  return fresh & has & ranked;
}

// An item in another game's look (classic remix, `cr_items`): the setting `setting`'s row,
// "<model> <sound> <lift>" ("-" keeps the item's own sound), else its own `mdl` and `snd`. Another
// game's model is drawn about its origin, where a brush model of ours starts at it: an item whose
// box starts at its origin takes the box's middle as its origin and a box about it, so the trigger
// stays where it was and the model stands in its middle; its origin is raised by the lift (that
// game's models stand that far above the floor) and its box lowered as far. The row's fourth word,
// an amount by that game's own rules (a box's ammunition, a health's points), is answered (0 none);
// its fifth, the health it may take a player to, is kept in the item's `max_health`. A model "-"
// is the item's own, lying as it does.
float dressed_start(A& q, int32_t setting, int32_t mdl, int32_t snd, Vec3 lo, Vec3 hi,
                    float respawn) {
  const int32_t row = q.cvar_string(setting);
  float amount = 0;
  if (!q.is(row, "")) {
    const float words = q.tokenize(row);
    if (words > 3) amount = number_of(q, q.argv(3));
    if (words > 4) q.set_f(q.self(), q.L.f.max_health, number_of(q, q.argv(4)));
    if (q.is(q.argv(0), "-")) {
      item_start(q, mdl, snd, lo, hi, respawn);
      return amount;
    }
    mdl = q.strzone(q.argv(0));  // held by the item for as long as the map runs
    if (words > 1 && !q.is(q.argv(1), "-")) snd = q.strzone(q.argv(1));
    const float lift = words > 2 ? number_of(q, q.argv(2)) : 0;
    const int32_t me = q.self();
    const Vec3 mid{(lo.x + hi.x) * 0.5f, (lo.y + hi.y) * 0.5f, -lift};
    const Vec3 at = q.v(me, q.L.f.origin);
    q.set_v(me, q.L.f.origin, {at.x + mid.x, at.y + mid.y, at.z - mid.z});
    lo = {lo.x - mid.x, lo.y - mid.y, lo.z - lift};
    hi = {hi.x - mid.x, hi.y - mid.y, hi.z - lift};
  }
  item_start(q, mdl, snd, lo, hi, respawn);
  return amount;
}

void armour_start(A& q, float slot, float bit) {
  int32_t row;
  if (slot == 1) {
    row = q.cvar_string(q.s(s_arsenal_armour1));
  } else if (slot == 2) {
    row = q.cvar_string(q.s(s_arsenal_armour2));
  } else {
    row = q.cvar_string(q.s(s_arsenal_armour3));
  }
  if (q.is(row, "")) {
    if (slot == 1) {
      row = q.s(s_armour_row1);
    } else if (slot == 2) {
      row = q.s(s_armour_row2);
    } else {
      row = q.s(s_armour_row3);
    }
  }
  const float words = q.tokenize(row);
  const int32_t mdl = q.strzone(q.argv(3));  // held by the item for as long as the map runs
  const int32_t snd = q.strzone(q.argv(4));
  const int32_t me = q.self();
  q.set_f(me, q.L.f.armortype, number_of(q, q.argv(0)));
  q.set_f(me, q.L.f.armorvalue, number_of(q, q.argv(1)));
  q.set_f(me, q.L.f.skin, number_of(q, q.argv(2)));
  // Quake II's take rule (classic remix): the most it holds, kept where an item has no health.
  q.set_f(me, q.L.f.max_health, words > 5 ? number_of(q, q.argv(5)) : 0);
  // Another game's armour stands its model's origin that far over the floor (its box lowered).
  const float lift = words > 6 ? number_of(q, q.argv(6)) : 0;
  q.set_f(me, q.L.f.items, bit);
  q.set_i(me, q.L.f.touch, q.fn(fn_armour_touch));
  if (lift != 0) q.set_v(me, q.L.f.origin, q.v(me, q.L.f.origin) + Vec3{0, 0, lift});  // foot stays
  // `0 - lift`, never `-lift`: no lift leaves the foot +0, not -0 (its bits are digested)
  item_start(q, mdl, snd, {-16, -16, 0 - lift}, {16, 16, 56 - lift}, 20);
}

// An ammunition box: `big` (spawnflags 1) holds twice as much and lies as the big box's model.
void ammo_start(A& q, int32_t mdl, int32_t big, int32_t setting) {
  const int32_t me = q.self();
  if (q.deathmatch() == 4) {  // none lies on the map in deathmatch 4
    q.remove(me);
    return;
  }
  float n = 1;
  if (on(band(q.f(me, q.L.f.spawnflags), 1))) {
    n = 2;
    mdl = big;
  }
  q.set_f(me, q.L.f.ammo_shells, q.f(me, q.L.f.ammo_shells) * n);
  q.set_f(me, q.L.f.ammo_nails, q.f(me, q.L.f.ammo_nails) * n);
  q.set_f(me, q.L.f.ammo_rockets, q.f(me, q.L.f.ammo_rockets) * n);
  q.set_f(me, q.L.f.ammo_cells, q.f(me, q.L.f.ammo_cells) * n);
  q.set_i(me, q.L.f.touch, q.fn(fn_ammo_touch));
  // Another game's box (classic remix) holds that game's own amount.
  if (const float own =
          dressed_start(q, setting, mdl, q.s(s_lock4_wav), {0, 0, 0}, {32, 32, 56}, 20);
      own > 0) {
    for (const int f : {q.L.f.ammo_shells, q.L.f.ammo_nails, q.L.f.ammo_rockets, q.L.f.ammo_cells})
      if (q.f(me, f) > 0) q.set_f(me, f, own * n);
  }
}

// A weapon lying in slot `w`'s place: the arsenal's row gives its pickup model and ammunition;
// a row with none leaves the map's own.
void weapon_start(A& q, float w, int32_t name, int32_t mdl) {
  const int32_t me = q.self();
  if (q.deathmatch() == 4) {  // every player holds them all in deathmatch 4
    q.remove(me);
    return;
  }
  q.set_f(me, q.L.f.weapon, w);
  q.set_i(me, q.L.f.netname, name);
  q.set_i(me, q.L.f.touch, q.fn(fn_weapon_touch));
  const int32_t pickup = weapon_word(q, w, 15);
  float lift = 0;
  if (!q.is(pickup, "") & !q.is(pickup, "-")) {
    mdl = q.strzone(pickup);  // held by the item for as long as the map runs
    // Another game's weapon stands its model's origin that far over the floor (its box lowered).
    lift = weapon_number(q, w, 18);
    const float n = weapon_number(q, w, 16);
    const int32_t kind = weapon_word(q, w, 1);
    q.set_f(me, q.L.f.ammo_shells, 0);
    q.set_f(me, q.L.f.ammo_nails, 0);
    q.set_f(me, q.L.f.ammo_rockets, 0);
    q.set_f(me, q.L.f.ammo_cells, 0);
    if (q.is(kind, "shells")) {
      q.set_f(me, q.L.f.ammo_shells, n);
    } else if (q.is(kind, "nails")) {
      q.set_f(me, q.L.f.ammo_nails, n);
    } else if (q.is(kind, "rockets")) {
      q.set_f(me, q.L.f.ammo_rockets, n);
    } else if (q.is(kind, "cells")) {
      q.set_f(me, q.L.f.ammo_cells, n);
    }
  }
  // Another game's weapons (classic remix) bring their own pickup sound.
  int32_t snd = q.s(s_pkup_wav);
  if (const int32_t own = q.cvar_string(q.s(s_arsenal_pickup)); !q.is(own, ""))
    snd = q.strzone(own);
  if (lift != 0) q.set_v(me, q.L.f.origin, q.v(me, q.L.f.origin) + Vec3{0, 0, lift});  // foot stays
  item_start(q, mdl, snd, {-16, -16, 0 - lift}, {16, 16, 56 - lift}, 30);
}

int32_t pack_weapon_name(A& q, float w) {
  if (w == kWDouble) return q.s(s_double_scattergun);
  if (w == kWSpiker) return q.s(s_spiker);
  if (w == kWHeavySpiker) return q.s(s_heavy_spiker);
  if (w == kWGrenades) return q.s(s_grenade_launcher);
  if (w == kWRockets) return q.s(s_rocket_launcher);
  return q.s(s_arc_gun);
}

// A weapon's class name: the key of its name in the loaded game's words.
int32_t pack_weapon_class(A& q, float w) {
  if (w == kWDouble) return q.s(s_weapon_supershotgun);
  if (w == kWSpiker) return q.s(s_weapon_nailgun);
  if (w == kWHeavySpiker) return q.s(s_weapon_supernailgun);
  if (w == kWGrenades) return q.s(s_weapon_grenadelauncher);
  if (w == kWRockets) return q.s(s_weapon_rocketlauncher);
  return q.s(s_weapon_lightning);
}

// One amount of a backpack's list: ", " before all but the first.
float pack_say_amount(A& q, float listed, float amount, int32_t unit) {
  if (amount == 0) return listed;
  if (on(listed)) say_to(q, q.other(), kPrintLow, {q.s(s_comma)});
  say_to(q, q.other(), kPrintLow, {q.ftos(amount), q.s(s_space), unit});
  return 1;
}

// What `other` is told of the backpack `self` (`had`: he had its weapon).
void backpack_say(A& q, float had) {
  const int32_t me = q.self();
  const int32_t o = q.other();
  if (q.is(name_of(q, q.s(s_item_shells), 0), "")) {
    if (on(q.f(me, q.L.f.weapon))) {
      say_to(q, o, kPrintLow, {q.s(s_got_backpack_with), q.i(me, q.L.f.netname), q.s(s_nl)});
    } else {
      say_to(q, o, kPrintLow, {q.s(s_got_backpack)});
    }
    return;
  }
  say_to(q, o, kPrintLow, {q.s(s_you_get)});
  float listed = 0;
  if ((q.f(me, q.L.f.weapon) != 0) & (had == 0)) {
    say_to(q, o, kPrintLow,
           {q.s(s_the),
            name_of(q, pack_weapon_class(q, q.f(me, q.L.f.weapon)), q.i(me, q.L.f.netname))});
    listed = 1;
  }
  listed = pack_say_amount(q, listed, q.f(me, q.L.f.ammo_shells),
                           name_of(q, q.s(s_item_shells), q.s(s_shells)));
  listed = pack_say_amount(q, listed, q.f(me, q.L.f.ammo_nails),
                           name_of(q, q.s(s_item_spikes), q.s(s_nails)));
  listed = pack_say_amount(q, listed, q.f(me, q.L.f.ammo_rockets),
                           name_of(q, q.s(s_item_rockets), q.s(s_rockets)));
  pack_say_amount(q, listed, q.f(me, q.L.f.ammo_cells),
                  name_of(q, q.s(s_item_cells), q.s(s_cells)));
  say_to(q, o, kPrintLow, {q.s(s_nl)});
}

// An artifact: `setting` is its look in another game (classic remix, `arsenal_power<n>`).
void power_start(A& q, int32_t mdl, int32_t snd, float bit, int32_t setting) {
  const int32_t me = q.self();
  q.set_f(me, q.L.f.items, bit);
  q.set_i(me, q.L.f.touch, q.fn(fn_power_touch));
  // Another classic game's (classic remix) casts no light where it lies.
  const bool dressed = !q.is(q.cvar_string(q.s(s_arsenal_back)), "");
  if ((bit == kItQuad) & !dressed) {
    q.set_f(me, q.L.f.effects, kEfDimlight | kEfBlue);
  } else if ((bit == kItInvulnerability) & !dressed) {
    q.set_f(me, q.L.f.effects, kEfDimlight | kEfRed);
  }
  dressed_start(q, setting, mdl, snd, {-16, -16, -24}, {16, 16, 32}, 60);
}

// A power's end told 3 s before it comes, once, in the loaded game's words (none in ours).
void power_warn(A& q, float bit, float finished, int32_t key, int32_t sample) {
  const int32_t me = q.self();
  if ((finished == 0) | (finished - 3 > q.time()) | (band(q.f(me, f_power_said), bit) != 0)) return;
  q.set_f(me, f_power_said, bor(q.f(me, f_power_said), bit));
  const int32_t told = game_words(q, key, 0, 0, 0, 0);
  if (q.is(told, "")) return;
  say_to(q, q.self(), kPrintHigh, {told});
  q.sound(q.self(), kChanItem, sample, 1, kAttnNorm);
}

// `field` less its `bit`.
void clear_bit(A& q, int32_t e, int field, float bit) {
  const float v = q.f(e, field);
  q.set_f(e, field, v - band(v, bit));
}

// The sound of an item coming back: the rules' own, or the game's whose things are worn (classic
// remix, `arsenal_back`).
int32_t back_sound(A& q) {
  const int32_t own = q.cvar_string(q.s(s_arsenal_back));
  return q.is(own, "") ? q.s(s_itembk2_wav) : own;
}

}  // namespace

// void() item_return: shown again after its respawn time.
void item_return(A& q) {
  const int32_t me = q.self();
  q.set_f(me, q.L.f.solid, kSolidTrigger);
  q.setmodel(me, q.i(me, q.L.f.model));
  q.setorigin(q.self(), q.v(q.self(), q.L.f.origin));
  q.sound(q.self(), kChanVoice, back_sound(q), 1, kAttnNorm);
}

// void() health_decay: the big box's extra a point a second, then it comes back after its wait.
void health_decay(A& q) {
  const int32_t me = q.self();
  const int32_t p = q.i(me, q.L.f.owner);
  if (q.f(p, q.L.f.health) > q.f(p, q.L.f.max_health)) {
    q.set_f(p, q.L.f.health, q.f(p, q.L.f.health) - 1);
    q.set_f(me, q.L.f.nextthink, q.time() + 1);
    return;
  }
  q.set_i(me, q.L.f.owner, q.world());
  if (!items_come_back(q)) {
    q.remove(me);
    return;
  }
  q.set_f(me, q.L.f.nextthink, q.time() + q.f(me, f_respawn_time));
  q.set_i(me, q.L.f.think, q.fn(fn_item_return));
}

void health_touch(A& q) {
  if (!can_heal(q)) return;
  const int32_t me = q.self();
  const int32_t o = q.other();
  float limit = q.f(o, q.L.f.max_health);
  if (on(band(q.f(me, q.L.f.spawnflags), 2))) limit = gc::kQ1MegaLimit;
  if (q.f(me, q.L.f.max_health) > 0) limit = q.f(me, q.L.f.max_health);  // its row's (cr_items)
  if (q.f(o, q.L.f.health) >= limit) return;
  q.set_f(o, q.L.f.health, q.f(o, q.L.f.health) + q.f(me, q.L.f.health));
  if (q.f(o, q.L.f.health) > limit) q.set_f(o, q.L.f.health, limit);
  say_to(q, o, kPrintLow, {q.s(s_you_receive), q.ftos(q.f(me, q.L.f.health)), q.s(s_health_nl)});
  item_taken(q);
  if (on(band(q.f(q.self(), q.L.f.spawnflags), 2))) {
    q.set_i(q.self(), q.L.f.owner, q.other());
    q.set_f(q.self(), q.L.f.nextthink, q.time() + gc::kQ1MegaDrainAfter);
    q.set_i(q.self(), q.L.f.think, q.fn(fn_health_decay));
  }
}

void item_health(A& q) {
  const int32_t me = q.self();
  const float flags = q.f(me, q.L.f.spawnflags);
  if ((q.deathmatch() == 4) & (band(flags, 2) != 0)) {  // no mega health in deathmatch 4
    q.remove(me);
    return;
  }
  q.set_i(me, q.L.f.touch, q.fn(fn_health_touch));
  // Another game's box (classic remix) gives that game's own points (dressed_start's answer).
  float own;
  if (on(band(flags, 1))) {
    q.set_f(me, q.L.f.health, gc::kQ1HealthSmall);
    own = dressed_start(q, q.s(s_arsenal_health1), q.s(s_b_bh10), q.s(s_r_item1_wav), {0, 0, 0},
                        {32, 32, 56}, 20);
  } else if (on(band(flags, 2))) {
    q.set_f(me, q.L.f.health, gc::kQ1HealthMega);
    own = dressed_start(q, q.s(s_arsenal_health3), q.s(s_b_bh100), q.s(s_r_item2_wav), {0, 0, 0},
                        {32, 32, 56}, 20);
  } else {
    q.set_f(me, q.L.f.health, gc::kQ1HealthPlain);
    own = dressed_start(q, q.s(s_arsenal_health2), q.s(s_b_bh25), q.s(s_health1_wav), {0, 0, 0},
                        {32, 32, 56}, 20);
  }
  if (own > 0) q.set_f(me, q.L.f.health, own);
}

void armour_touch(A& q) {
  if (!can_heal(q)) return;
  const int32_t me = q.self();
  const int32_t o = q.other();
  const float items = q.f(o, q.L.f.items);
  if (q.f(me, q.L.f.max_health) < 0) {
    // Quake III Arena's armour (classic remix): one count every armour adds onto, up to its most,
    // at the one share each takes; refused only by one already at the most.
    const float most = 0 - q.f(me, q.L.f.max_health);
    const float worn = q.f(o, q.L.f.armorvalue);
    if (worn >= most) return;
    q.set_f(o, q.L.f.armortype, q.f(me, q.L.f.armortype));
    const float sum = worn + q.f(me, q.L.f.armorvalue);
    q.set_f(o, q.L.f.armorvalue, sum > most ? most : sum);
    q.set_f(o, q.L.f.items, items - band(items, kItArmorAll) + q.f(me, q.L.f.items));
  } else
#if SE_BUILT_Q2
      if (q.f(me, q.L.f.max_health) > 0) {
    // Quake II's armour (classic remix): its own rule, the new adding onto the worn up to its most.
    const int worn = q.f(o, q.L.f.armorvalue) > 0 ? gc::q2_armour_tier(q.f(o, q.L.f.armortype)) : 0;
    const gc::Q2Armour now = gc::q2_take_armour(worn, static_cast<int>(q.f(o, q.L.f.armorvalue)),
                                                gc::q2_armour_tier(q.f(me, q.L.f.armortype)));
    if (!now.taken) return;
    constexpr float kBits[4] = {0, kItArmor1, kItArmor2, kItArmor3};
    q.set_f(o, q.L.f.armortype, gc::kQ2Armours[now.tier].normal);
    q.set_f(o, q.L.f.armorvalue, static_cast<float>(now.count));
    q.set_f(o, q.L.f.items, items - band(items, kItArmorAll) + kBits[now.tier]);
  } else
#endif
  {
    if (q.f(o, q.L.f.armortype) * q.f(o, q.L.f.armorvalue) >=
        q.f(me, q.L.f.armortype) * q.f(me, q.L.f.armorvalue))
      return;
    q.set_f(o, q.L.f.armortype, q.f(me, q.L.f.armortype));
    q.set_f(o, q.L.f.armorvalue, q.f(me, q.L.f.armorvalue));
    q.set_f(o, q.L.f.items, items - band(items, kItArmorAll) + q.f(me, q.L.f.items));
  }
  if (q.is(name_of(q, q.i(me, q.L.f.classname), 0), "")) {
    say_to(q, o, kPrintLow, {q.s(s_you_got_armor)});
  } else {
    say_to(q, o, kPrintLow,
           {q.s(s_you_got_the), name_of(q, q.i(me, q.L.f.classname), 0), q.s(s_nl)});
  }
  item_taken(q);
}

void item_armor1(A& q) { armour_start(q, 1, kItArmor1); }
void item_armor2(A& q) { armour_start(q, 2, kItArmor2); }
void item_armorInv(A& q) { armour_start(q, 3, kItArmor3); }

void ammo_touch(A& q) {
  if (!can_pick_up(q)) return;
  // Quake's: one holding the best weapon before takes up the new best after.
  const int32_t was = q.self();
  bool best = false;
  if (quake_rules(q)) {
    q.set_self(q.other());
    best = q.f(q.self(), q.L.f.weapon) == quake_best_weapon(q);
    q.set_self(was);
  }
  // The old box (item_weapon) is named by the kind it holds, and says "You got the " even with
  // none.
  const bool old_box = q.is(q.i(q.self(), q.L.f.classname), "item_weapon");
  const bool empty = old_box & q.is(q.i(q.self(), q.L.f.netname), "");
  if (!ammo_give_own(q) & !empty) return;
  if (best) {
    q.set_self(q.other());
    weapon_set(q, quake_best_weapon(q));
    q.set_self(was);
  }
  const int32_t n =
      old_box ? q.i(q.self(), q.L.f.netname) : name_of(q, q.i(q.self(), q.L.f.classname), 0);
  if (q.is(n, "") & !old_box) {
    say_to(q, q.other(), kPrintLow, {q.s(s_you_got_ammunition)});
  } else {
    say_to(q, q.other(), kPrintLow, {q.s(s_you_got_the), n, q.s(s_nl)});
  }
  item_taken(q);
  const int32_t was_self = q.self();
  q.set_self(q.other());
  weapon_show(q);
  q.set_self(was_self);
}

void item_shells(A& q) {
  q.set_f(q.self(), q.L.f.ammo_shells, 20);
  ammo_start(q, q.s(s_b_shell0), q.s(s_b_shell1), q.s(s_arsenal_ammo1));
}
void item_spikes(A& q) {
  q.set_f(q.self(), q.L.f.ammo_nails, 25);
  ammo_start(q, q.s(s_b_nail0), q.s(s_b_nail1), q.s(s_arsenal_ammo2));
}
void item_rockets(A& q) {
  q.set_f(q.self(), q.L.f.ammo_rockets, 5);
  ammo_start(q, q.s(s_b_rock0), q.s(s_b_rock1), q.s(s_arsenal_ammo3));
}
void item_cells(A& q) {
  q.set_f(q.self(), q.L.f.ammo_cells, 6);
  ammo_start(q, q.s(s_b_batt0), q.s(s_b_batt1), q.s(s_arsenal_ammo4));
}

// The old ammunition box kept for old maps: spawnflags 1 shells, 4 nails, 2 rockets (the last of
// these that is set wins), 8 the big box; it lies in deathmatch 4 too. With no kind it gives
// nothing and still says "You got the " In another game's look
// (`cr_items`) it is dressed as that game's box of its kind, as item_shells and the rest are.
void item_weapon(A& q) {
  const int32_t me = q.self();
  const float flags = q.f(me, q.L.f.spawnflags);
  const bool big = on(band(flags, 8));
  int32_t mdl = q.s(s_empty);
  int32_t kind = q.s(s_empty);
  int32_t look = q.s(s_empty);  // the remix's row for its kind ("" for none: no row is read)
  if (on(band(flags, 1))) {
    mdl = q.s(big ? s_b_shell1 : s_b_shell0);
    look = q.s(s_arsenal_ammo1);
    kind = q.s(s_shells);
    q.set_f(me, q.L.f.ammo_shells, big ? 40.0f : 20.0f);
  }
  if (on(band(flags, 4))) {
    mdl = q.s(big ? s_b_nail1 : s_b_nail0);
    look = q.s(s_arsenal_ammo2);
    kind = q.s(s_spikes);
    q.set_f(me, q.L.f.ammo_shells, 0);
    q.set_f(me, q.L.f.ammo_nails, big ? 40.0f : 20.0f);
  }
  if (on(band(flags, 2))) {
    mdl = q.s(big ? s_b_rock1 : s_b_rock0);
    look = q.s(s_arsenal_ammo3);
    kind = q.s(s_rockets);
    q.set_f(me, q.L.f.ammo_shells, 0);
    q.set_f(me, q.L.f.ammo_nails, 0);
    q.set_f(me, q.L.f.ammo_rockets, big ? 10.0f : 5.0f);
  }
  q.set_i(me, q.L.f.netname, kind);  // its name when taken
  q.set_i(me, q.L.f.touch, q.fn(fn_ammo_touch));
  if (q.is(look, "")) {
    item_start(q, mdl, q.s(s_lock4_wav), {0, 0, 0}, {32, 32, 56}, 20);
  } else if (const float own =
                 dressed_start(q, look, mdl, q.s(s_lock4_wav), {0, 0, 0}, {32, 32, 56}, 20);
             own > 0) {  // the other game's own amount, as ammo_start has it
    for (const int f : {q.L.f.ammo_shells, q.L.f.ammo_nails, q.L.f.ammo_rockets})
      if (q.f(me, f) > 0) q.set_f(me, f, big ? own * 2 : own);
  }
}

void weapon_touch(A& q) {
  if (!can_pick_up(q)) return;
  const int32_t me = q.self();
  const int32_t o = q.other();
  const float had = band(q.f(o, q.L.f.items), q.f(me, q.L.f.weapon));
  if (!weapon_may_take(q, on(had))) return;
  ammo_give_own(q);
  q.set_f(o, q.L.f.items, bor(q.f(o, q.L.f.items), q.f(me, q.L.f.weapon)));
  say_to(q, o, kPrintLow,
         {q.s(s_you_got_the), name_of(q, q.i(me, q.L.f.classname), q.i(me, q.L.f.netname)),
          q.s(s_nl)});
  if (weapon_stays(q)) {  // coop: it stays for the others, its targets fired by each taker
    q.sound(o, kChanItem, q.i(me, q.L.f.noise), 1, kAttnNorm);
    q.stuffcmd(o, q.s(s_bf));
    q.set_ge(g_activator, o);
    use_targets(q);
  } else {
    item_taken(q);
  }
  take_in_hand(q, &weapon_better, had);
}

void weapon_supershotgun(A& q) {
  q.set_f(q.self(), q.L.f.ammo_shells, 5);
  weapon_start(q, kWDouble, q.s(s_double_scattergun), q.s(s_g_shot));
}
void weapon_nailgun(A& q) {
  q.set_f(q.self(), q.L.f.ammo_nails, 30);
  weapon_start(q, kWSpiker, q.s(s_spiker), q.s(s_g_nail));
}
void weapon_supernailgun(A& q) {
  q.set_f(q.self(), q.L.f.ammo_nails, 30);
  weapon_start(q, kWHeavySpiker, q.s(s_heavy_spiker), q.s(s_g_nail2));
}
void weapon_grenadelauncher(A& q) {
  q.set_f(q.self(), q.L.f.ammo_rockets, 5);
  weapon_start(q, kWGrenades, q.s(s_grenade_launcher), q.s(s_g_rock));
}
void weapon_rocketlauncher(A& q) {
  q.set_f(q.self(), q.L.f.ammo_rockets, 5);
  weapon_start(q, kWRockets, q.s(s_rocket_launcher), q.s(s_g_rock2));
}
void weapon_lightning(A& q) {
  q.set_f(q.self(), q.L.f.ammo_cells, 15);
  weapon_start(q, kWArc, q.s(s_arc_gun), q.s(s_g_light));
}

// A backpack: what a dead player carried, for a living player who touches it.
void backpack_touch(A& q) {
  if (!can_heal(q)) return;
  if (q.deathmatch() == 4) {  // health, and the bonus powers
    dmm4_pack_take(q);
    q.remove(q.self());
    return;
  }
  const int32_t me = q.self();
  const int32_t o = q.other();
  const float had = band(q.f(o, q.L.f.items), q.f(me, q.L.f.weapon));
  ammo_give_own(q);
  q.set_f(o, q.L.f.items, bor(q.f(o, q.L.f.items), q.f(me, q.L.f.weapon)));
  // Quake's modes 3 and 5: a pack with a launcher brings its taker up to 5 rockets.
  const float pw = q.f(me, q.L.f.weapon);
  if (quake_rules(q) & ((q.deathmatch() == 3) | (q.deathmatch() == 5)) &
      ((pw == kWGrenades) | (pw == kWRockets)) & (q.f(o, q.L.f.ammo_rockets) < 5))
    q.set_f(o, q.L.f.ammo_rockets, 5);
  backpack_say(q, had);
  q.sound(q.other(), kChanItem, q.s(s_lock4_wav), 1, kAttnNorm);
  q.stuffcmd(q.other(), q.s(s_bf));
  take_in_hand(q, &pack_better, had);
  q.remove(q.self());
}

void backpack_gone(A& q) { q.remove(q.self()); }

// The dead player `self` drops his pack where he fell: nothing when he carried no ammunition.
void backpack_drop(A& q) {
  const int32_t me = q.self();
  if (q.f(me, q.L.f.ammo_shells) + q.f(me, q.L.f.ammo_nails) + q.f(me, q.L.f.ammo_rockets) +
          q.f(me, q.L.f.ammo_cells) <=
      0)
    return;
  const int32_t pack = q.spawn();
  q.set_i(pack, q.L.f.classname, q.s(s_backpack));
  q.set_v(pack, q.L.f.origin, q.v(me, q.L.f.origin) - Vec3{0, 0, 24});
  q.set_f(pack, q.L.f.ammo_shells, q.f(me, q.L.f.ammo_shells));
  q.set_f(pack, q.L.f.ammo_nails, q.f(me, q.L.f.ammo_nails));
  q.set_f(pack, q.L.f.ammo_rockets, q.f(me, q.L.f.ammo_rockets));
  q.set_f(pack, q.L.f.ammo_cells, q.f(me, q.L.f.ammo_cells));
  // The weapon in hand, unless it is one every player starts with.
  const float w = q.f(me, q.L.f.weapon);
  if ((w != kWBlade) & (w != kWScatter)) {
    q.set_f(pack, q.L.f.weapon, w);
    q.set_i(pack, q.L.f.netname, pack_weapon_name(q, w));
  }
  Vec3 vel = q.v(pack, q.L.f.velocity);
  vel.z = 300;           // tossed straight up (no draw on the server's generator)
  if (quake_rules(q)) {  // Quake's: up to 100 each way across
    vel.x = -100 + q.random() * 200;
    vel.y = -100 + q.random() * 200;
  }
  q.set_v(pack, q.L.f.velocity, vel);
  q.set_f(pack, q.L.f.flags, kFlItem);
  q.set_f(pack, q.L.f.solid, kSolidTrigger);
  q.set_f(pack, q.L.f.movetype, kMovetypeToss);
  q.setmodel(pack, q.s(s_backpack_mdl));
  q.setsize(pack, {-16, -16, 0}, {16, 16, 56});
  q.setorigin(pack, q.v(pack, q.L.f.origin));
  q.set_i(pack, q.L.f.touch, q.fn(fn_backpack_touch));
  q.set_f(pack, q.L.f.nextthink, q.time() + 120);
  q.set_i(pack, q.L.f.think, q.fn(fn_backpack_gone));
}

void power_touch(A& q) {
  if (!can_pick_up(q)) return;
  const int32_t me = q.self();
  const int32_t o = q.other();
  const float bit = q.f(me, q.L.f.items);
  if ((bit == kItQuad) & (q.deathmatch() == 4)) {  // the OctaPower
    q.set_f(o, f_super_damage_finished, q.time() + kPowerTime);
    clear_bit(q, o, q.own_field(f_power_said), kItQuad);
    say_to(q, o, kPrintLow, {q.s(s_got_octapower)});
    dmm4_octa_taken(q);
  } else if (bit == kItQuad) {
    q.set_f(o, f_super_damage_finished, q.time() + kPowerTime);
    clear_bit(q, o, q.own_field(f_power_said), kItQuad);
    say_to(
        q, o, kPrintLow,
        {q.s(s_you_got_the), name_of(q, q.i(me, q.L.f.classname), q.s(s_quad_damage)), q.s(s_nl)});
  } else if (bit == kItInvisibility) {
    q.set_f(o, f_invisible_finished, q.time() + kPowerTime);
    clear_bit(q, o, q.own_field(f_power_said), kItInvisibility);
    say_to(q, o, kPrintLow,
           {q.s(s_you_got_the), name_of(q, q.i(me, q.L.f.classname), q.s(s_cloak)), q.s(s_nl)});
  } else if (bit == kItSuit) {  // a second suit starts its 30 s again, never adds to them
    q.set_f(o, f_suit_finished, q.time() + kPowerTime);
    clear_bit(q, o, q.own_field(f_power_said), kItSuit);
    say_to(
        q, o, kPrintLow,
        {q.s(s_you_got_the), name_of(q, q.i(me, q.L.f.classname), q.s(s_hazard_suit)), q.s(s_nl)});
  } else {
    q.set_f(o, f_invincible_finished, q.time() + kPowerTime);
    clear_bit(q, o, q.own_field(f_power_said), kItInvulnerability);
    say_to(q, o, kPrintLow,
           {q.s(s_you_got_the), name_of(q, q.i(me, q.L.f.classname), q.s(s_shield)), q.s(s_nl)});
  }
  q.set_f(q.other(), q.L.f.items, bor(q.f(q.other(), q.L.f.items), q.f(q.self(), q.L.f.items)));
  item_taken(q);
}

void item_artifact_super_damage(A& q) {
  power_start(q, q.s(s_quaddama_mdl), q.s(s_damage_wav), kItQuad, q.s(s_arsenal_power1));
}
void item_artifact_invulnerability(A& q) {
  power_start(q, q.s(s_invulner_mdl), q.s(s_protect_wav), kItInvulnerability,
              q.s(s_arsenal_power2));
}
// The ring: its holder is seen only as a pair of eyes for its time.
void item_artifact_invisibility(A& q) {
  q.precache_model(q.s(s_eyes_mdl));
  q.precache_sound(q.s(s_inv2_wav));
  power_start(q, q.s(s_invisibl_mdl), q.s(s_inv1_wav), kItInvisibility, q.s(s_arsenal_power3));
}
// The hazard suit: its wearer breathes under water and takes no harm from slime, and lava burns
// him once a second instead of five times.
void item_artifact_envirosuit(A& q) {
  q.precache_sound(q.s(s_suit2_wav));
  power_start(q, q.s(s_suit_mdl), q.s(s_suit_wav), kItSuit, q.s(s_arsenal_power4));
}

namespace {

// What a power left on the map is: the time field it carries, its class, model, sound and glow,
// and its name in our words.
struct PowerKind {
  Fd field;
  St class_name, model, noise, ours;
  float effects;
};

PowerKind power_kind(float bit) {
  if (bit == kItQuad)
    return {f_super_damage_finished, s_quad_class,         s_quaddama_mdl, s_damage_wav,
            s_quad_damage,           kEfDimlight | kEfBlue};
  if (bit == kItSuit)
    return {f_suit_finished, s_suit_class, s_suit_mdl, s_suit_wav, s_hazard_suit, 0};
  return {f_invisible_finished, s_ring_class, s_invisibl_mdl, s_inv1_wav, s_cloak, 0};
}

}  // namespace

void power_drop(A& q, float bit) {
  const int32_t me = q.self();
  const PowerKind k = power_kind(bit);
  const float until = q.f(me, k.field);
  const bool octa = (bit == kItQuad) & (q.deathmatch() == 4);
  if ((until < q.time() + 1) | (octa & !quake_rules(q))) return;  // the OctaPower stays
  if (quake_rules(q)) {  // Quake's: everyone told what was lost and how long it had left
    St lost = s_lost_a_ring;
    if (bit == kItQuad) lost = octa ? s_lost_an_octa : s_lost_a_quad;
    say_all(q, kPrintLow,
            {q.i(me, q.L.f.netname), q.s(lost), q.ftos(q.rint(until - q.time())),
             q.s(s_seconds_remaining)});
  }
  const int32_t p = q.spawn();
  q.set_i(p, q.L.f.classname, q.s(k.class_name));
  q.set_f(p, q.L.f.items, bit);
  q.set_f(p, k.field, until);
  q.set_i(p, q.L.f.noise, q.s(k.noise));
  q.set_f(p, q.L.f.effects, k.effects);
  q.set_v(p, q.L.f.origin, q.v(me, q.L.f.origin));
  Vec3 vel = q.v(me, q.L.f.velocity);
  vel.z = 300;
  q.set_v(p, q.L.f.velocity, vel);
  q.set_f(p, q.L.f.flags, kFlItem);
  q.set_f(p, q.L.f.solid, kSolidTrigger);
  q.set_f(p, q.L.f.movetype, kMovetypeToss);
  q.setmodel(p, q.s(k.model));
  q.setsize(p, {-16, -16, -24}, {16, 16, 32});
  q.setorigin(p, q.v(p, q.L.f.origin));
  q.set_i(p, q.L.f.touch, q.fn(fn_dropped_power_touch));
  q.set_f(p, q.L.f.nextthink, until);  // gone when its time would have run out
  q.set_i(p, q.L.f.think, q.fn(fn_remove_self));
}

// A dropped power: the one who takes it has what time it had left.
void dropped_power_touch(A& q) {
  if (!can_pick_up(q)) return;
  const int32_t me = q.self();
  const int32_t o = q.other();
  const float bit = q.f(me, q.L.f.items);
  const PowerKind k = power_kind(bit);
  q.set_f(o, k.field, q.f(me, k.field));
  clear_bit(q, o, q.own_field(f_power_said), bit);
  if (quake_rules(q)) {  // Quake's: everyone told who took it up and how long it has left
    St took = s_recovered_a_ring;
    if (bit == kItQuad) took = q.deathmatch() == 4 ? s_recovered_an_octa : s_recovered_a_quad;
    say_all(q, kPrintLow,
            {q.i(o, q.L.f.netname), q.s(took), q.ftos(q.rint(q.f(me, k.field) - q.time())),
             q.s(s_seconds_remaining_bang)});
  } else {
    say_to(q, o, kPrintLow,
           {q.s(s_you_got_the), name_of(q, q.i(me, q.L.f.classname), q.s(k.ours)), q.s(s_nl)});
  }
  q.set_f(o, q.L.f.items, bor(q.f(o, q.L.f.items), bit));
  q.sound(o, kChanItem, q.i(me, q.L.f.noise), 1, kAttnNorm);
  q.stuffcmd(o, q.s(s_bf));
  q.remove(me);
}

// Each frame for a living player: the powers that ran out taken away, the glow of those held.
void power_frame(A& q) {
  if (q.deathmatch() == 4) dmm4_frame(q);
  const bool octa = quake_rules(q) & (q.deathmatch() == 4);  // Quake's mode 4 names it
  power_warn(q, kItQuad, q.f(q.self(), f_super_damage_finished),
             q.s(octa ? s_power_octa_off : s_power_quad_off), q.s(s_damage2_wav));
  power_warn(q, kItInvulnerability, q.f(q.self(), f_invincible_finished), q.s(s_power_pent_off),
             q.s(s_protect2_wav));
  power_warn(q, kItInvisibility, q.f(q.self(), f_invisible_finished), q.s(s_power_ring_off),
             q.s(s_inv2_wav));
  power_warn(q, kItSuit, q.f(q.self(), f_suit_finished), q.s(s_power_suit_off), q.s(s_suit2_wav));
  const int32_t me = q.self();
  const float quad = q.f(me, f_super_damage_finished);
  if ((quad != 0) & (quad < q.time())) {
    q.set_f(me, f_super_damage_finished, 0);
    clear_bit(q, me, q.own_field(f_power_said), kItQuad);
    clear_bit(q, me, q.L.f.items, kItQuad);
    if (q.deathmatch() == 4) dmm4_octa_off(q);
  }
  const float shield = q.f(me, f_invincible_finished);
  if ((shield != 0) & (shield < q.time())) {
    q.set_f(me, f_invincible_finished, 0);
    clear_bit(q, me, q.own_field(f_power_said), kItInvulnerability);
    if (q.f(me, f_shield_finished) <= q.time()) clear_bit(q, me, q.L.f.items, kItInvulnerability);
  }
  const float ring = q.f(me, f_invisible_finished);
  if ((ring != 0) & (ring < q.time())) {
    q.set_f(me, f_invisible_finished, 0);
    clear_bit(q, me, q.own_field(f_power_said), kItInvisibility);
    clear_bit(q, me, q.L.f.items, kItInvisibility);
    q.setmodel(me, q.s(s_player_mdl));
  } else if (ring != 0) {  // seen as the eyes alone, which have one frame
    q.setmodel(me, q.s(s_eyes_mdl));
    q.set_f(me, q.L.f.frame, 0);
  }
  const float suit = q.f(me, f_suit_finished);
  if ((suit != 0) & (suit < q.time())) {
    q.set_f(me, f_suit_finished, 0);
    clear_bit(q, me, q.own_field(f_power_said), kItSuit);
    clear_bit(q, me, q.L.f.items, kItSuit);
  } else if (suit != 0) {  // air for 12 s more every frame it is worn: he never drowns in it
    q.set_f(me, f_air_finished, q.time() + 12);
  }
  clear_bit(q, me, q.L.f.effects, kEfDimlight | kEfBlue | kEfRed);
  if (on(q.f(me, f_super_damage_finished)))
    q.set_f(me, q.L.f.effects, bor(bor(q.f(me, q.L.f.effects), kEfDimlight), kEfBlue));
  if (on(q.f(me, f_invincible_finished)))
    q.set_f(me, q.L.f.effects, bor(bor(q.f(me, q.L.f.effects), kEfDimlight), kEfRed));
}

void item_precache(A& q) {
  const int32_t back = back_sound(q);
  q.precache_sound(back == q.s(s_itembk2_wav) ? back : q.strzone(back));
}

}  // namespace shooters_edge::server::rules::SE_RULES_NS
