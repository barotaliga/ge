// The arena's weapons: eight slots, each a bit in .items when carried and in .weapon when held,
// filled by the ARSENAL, one row of words a slot (games/shooters_edge/profiles/arsenal.hpp) that
// says how the slot fires and with what numbers, models and sounds. The game puts its rows in the
// server's settings (`arsenal_weapon1` .. `arsenal_weapon8`); a slot with none keeps our own row.
// A row's words: 0 fire, 1 ammo, 2 cost, 3 refire, 4 count, 5 damage, 6 spread, 7 reach or speed,
// 8 life, 9 splash, 10 view model, 11 fire sound, 12 missile model, 13 land sound, 14 blast
// sound, 15 pickup model, 16 pickup ammunition ("-" is none).
//
// ge:summary The arena's arsenal, weapon choice and firing (pellets, blade, spikes, grenades,
// ge:summary rockets, the arc) in C++
// ge:keywords arena native-arena arsenal weapon_frame fire_pellets fire_rocket fire_arc
// ge:keywords weapon_select_best weapon_impulse weapon_precache
// ge:skill quakec shooter
// ge:test tests/shooters_edge_arena_rules_test.cpp
#include <cstdint>
#include <iterator>
#include <string_view>

#include "shooters_edge/classic/lent_shots.hpp"
#include "shooters_edge/games/q1/defs/q1_arms.hpp"
#include "shooters_edge/games/q1/defs/q1_shots.hpp"
#include "shooters_edge/games/q1/server/rules_variant.hpp"

namespace shooters_edge::server::rules::SE_RULES_NS {

namespace gc = ge::classic;

namespace {

// Added to a hitscan trace's kind: the server rewinds it to what the shooter saw under
// sv_antilag 1 as well as 2 (genres/shooter/antilag.hpp's sh::kAntilagMarked).
constexpr float kLagged = 64;

// Our own rows: what a slot holds when the game gives none.
int32_t weapon_own_row(A& q, float slot) {
  if (slot == 1) return q.s(s_row1);
  if (slot == 2) return q.s(s_row2);
  if (slot == 3) return q.s(s_row3);
  if (slot == 4) return q.s(s_row4);
  if (slot == 5) return q.s(s_row5);
  if (slot == 6) return q.s(s_row6);
  if (slot == 7) return q.s(s_row7);
  return q.s(s_row8);
}

// The setting that holds slot `slot`'s row.
int32_t arsenal_key(A& q, float slot) {
  if (slot == 1) return q.s(s_arsenal_weapon1);
  if (slot == 2) return q.s(s_arsenal_weapon2);
  if (slot == 3) return q.s(s_arsenal_weapon3);
  if (slot == 4) return q.s(s_arsenal_weapon4);
  if (slot == 5) return q.s(s_arsenal_weapon5);
  if (slot == 6) return q.s(s_arsenal_weapon6);
  if (slot == 7) return q.s(s_arsenal_weapon7);
  return q.s(s_arsenal_weapon8);
}

// The slot's three kept strings (row, view model, missile model) are globals in slot order.
Gl row_global(int slot) { return static_cast<Gl>(g_arsenal_row1 + slot - 1); }
Gl view_global(int slot) { return static_cast<Gl>(g_arsenal_view1 + slot - 1); }
Gl missile_global(int slot) { return static_cast<Gl>(g_arsenal_missile1 + slot - 1); }

// Slot `slot`'s row from the game's setting, else ours, kept (with its two models).
void arsenal_keep(A& q, float slot) {
  int32_t row = q.cvar_string(arsenal_key(q, slot));
  if (q.is(row, "")) row = weapon_own_row(q, slot);
  row = q.strzone(row);
  const float words = q.tokenize(row);
  const int32_t view = q.strzone(q.argv(10));
  // Another game's weapon (classic remix) carries its ammunition to that game's own limit, kept
  // in the world's own ammunition fields, which nothing else uses (0: Quake's own limit).
  if (words > 17) {
    const int32_t kind = q.argv(1);
    const float most = number_of(q, q.argv(17));
    const int32_t w = q.world();
    if (q.is(kind, "shells")) q.set_f(w, q.L.f.ammo_shells, most);
    if (q.is(kind, "nails")) q.set_f(w, q.L.f.ammo_nails, most);
    if (q.is(kind, "rockets")) q.set_f(w, q.L.f.ammo_rockets, most);
    if (q.is(kind, "cells")) q.set_f(w, q.L.f.ammo_cells, most);
  }
  const int32_t missile = q.strzone(q.argv(12));
  for (int k = 1; k <= 8; k++) {
    if (slot != static_cast<float>(k)) continue;
    q.set_ge(row_global(k), row);
    q.set_ge(view_global(k), view);
    q.set_ge(missile_global(k), missile);
  }
}

}  // namespace

namespace {

// THE WEAPONS BY NUMBER KEY: key k (1 to 8) is entry k - 1.
constexpr float kWeaponOfKey[] = {kWBlade,       kWScatter,  kWDouble,  kWSpiker,
                                  kWHeavySpiker, kWGrenades, kWRockets, kWArc};
constexpr int kWeaponKeys = static_cast<int>(std::size(kWeaponOfKey));

}  // namespace

float weapon_of_rank(float rank) {
  for (int key = 1; key <= kWeaponKeys; key++)
    if (rank == static_cast<float>(key)) return kWeaponOfKey[key - 1];
  return 0;
}

namespace {

// The slot (1..8) a weapon bit's strings are kept in; 8 for any other value, as the rows read.
int kept_slot(float w) {
  const float r = weapon_rank(w);
  for (int k = 1; k <= 7; k++)
    if (r == static_cast<float>(k)) return k;
  return 8;
}

int32_t weapon_row(A& q, float w) { return q.ge(row_global(kept_slot(w))); }
int32_t weapon_model(A& q, float w) { return q.ge(view_global(kept_slot(w))); }

}  // namespace

int32_t weapon_missile(A& q, float w) { return q.ge(missile_global(kept_slot(w))); }

namespace {

float weapon_cost(A& q, float w) { return weapon_number(q, w, 2); }
float weapon_delay(A& q, float w) { return weapon_number(q, w, 3); }

// A sound of weapon `w` (word `i`) played on `e`, when its row has one.
void weapon_sound(A& q, int32_t e, float w, float i) {
  const int32_t snd = weapon_word(q, w, i);
  if (!q.is(snd, "-")) q.sound(e, kChanWeapon, snd, 1, kAttnNorm);
}

// THE FOUR AMMUNITIONS: the word a weapon's row names each by, its bit on the status bar and
// the field that counts it.
struct Ammunition {
  std::string_view word;
  float bit;
  int pg::LayoutFields::*count;
};
constexpr Ammunition kAmmunitions[] = {
    {"shells", kItShells, &pg::LayoutFields::ammo_shells},
    {"nails", kItNails, &pg::LayoutFields::ammo_nails},
    {"rockets", kItRockets, &pg::LayoutFields::ammo_rockets},
    {"cells", kItCells, &pg::LayoutFields::ammo_cells},
};

// The ammunition weapon `w` fires (its row's second word); null for a weapon that fires none.
const Ammunition* ammunition_of(A& q, float w) {
  const int32_t word = weapon_word(q, w, 1);
  for (const Ammunition& a : kAmmunitions)
    if (q.is(word, a.word)) return &a;
  return nullptr;
}

float ammo_bit(A& q, float w) {
  const Ammunition* a = ammunition_of(q, w);
  return a != nullptr ? a->bit : 0;
}

}  // namespace

void ammo_spend(A& q, float w, float n) {
  if ((q.deathmatch() == 4) | midair_on(q)) return;  // never used up in deathmatch 4 or midair
  const Ammunition* a = ammunition_of(q, w);
  if (a == nullptr) return;
  const int32_t me = q.self();
  const int count = q.L.f.*a->count;
  q.set_f(me, count, q.f(me, count) - n);
}

namespace {

// Carried and loaded: both halves asked, as the bytecode's && asks them.
bool carried_and_loaded(A& q, float w) {
  const bool carried = band(q.f(q.self(), q.L.f.items), w) != 0;
  const bool loaded = ammo_for(q, w) >= weapon_cost(q, w);
  return carried & loaded;
}

}  // namespace

namespace {

// The words of a weapon's row that name its hits (profiles/arsenal.hpp's `weapon_text`).
constexpr float kFaceAhead = 32;  // units past a burst missile its wall is looked for
constexpr float kToldWall = 19, kToldFlesh = 20, kToldBurst = 21;
constexpr float kRiseWord = 22;  // a grenade's rise, none: the usual

// The named effect weapon `w`'s row tells its hits of `end` by; 0: they are told as Quake's own.
float told_by_row(A& q, float w, float end) {
  if (w == 0 || !on(q.g(g_arsenal_by_row))) return 0;
  const int32_t name = weapon_word(q, w, end);
  return q.is(name, "") ? 0 : q.particleeffectnum(name);
}

// Where weapon `w`'s line ended, on a body or a wall (the trace just made).
void line_ended(A& q, float w, float count, bool bleeds) {
  const Vec3 at = q.gv(q.L.g.trace_endpos);
  if (const float told = told_by_row(q, w, bleeds ? kToldFlesh : kToldWall); told > 0) {
    q.pointparticles(told, at, q.gv(q.L.g.trace_plane_normal), 1);  // facing off what it struck
#if defined(SE_RULES_CAMPAIGN)
    if (!bleeds) sq_note_impact(q, q.self(), at);  // Quake II's monsters may hear where it landed
#endif
    return;
  }
  effect_impact(q, at, count, bleeds ? 1.0f : 0.0f);
}

}  // namespace

// A hitscan line from `from` along v_forward with a spread, `reach` long, per pellet, of weapon
// `w` (0: a monster's).
void fire_pellets_from(A& q, Vec3 from, float pellets, float points, float spread, float reach,
                       float w) {
  const int32_t me = q.self();
  int32_t struck = q.world();
  float summed = 0;
  for (int i = 0; static_cast<float>(i) < pellets; i++) {  // the QC counts in floats
    const float r1 = crandom(q);
    const Vec3 a = q.v_forward() + q.v_right() * (r1 * spread);
    const float r2 = crandom(q);
    const Vec3 dir = a + q.v_up() * (r2 * spread);
    const Vec3 to = from + dir * reach;
    q.traceline(from, to, kLagged, me);
    if (q.gf(q.L.g.trace_fraction) < 1) {
      const int32_t hit = q.gi(q.L.g.trace_ent);
      if (on(q.f(hit, q.L.f.takedamage))) {
        line_ended(q, w, 1, true);
        if (!pellets_as_one_blow()) {
          q.set_i(q.gi(q.L.g.trace_ent), f_deathtype, q.s(s_shot));
          damage(q, q.gi(q.L.g.trace_ent), me, me, points);
        } else {
          // (Not the trace's own global: a death in `damage` traces too, and left the world in it.)
          if (hit != struck) {
            if (summed > 0) damage(q, struck, me, me, summed);
            struck = hit;
            q.set_i(struck, f_deathtype, q.s(s_shot));
            summed = 0;
          }
          summed = summed + points;
        }
      } else {
        line_ended(q, w, 1, false);
      }
    }
  }
  if (summed > 0) damage(q, struck, me, me, summed);
}

// The same from the eye.
void fire_pellets_far(A& q, float pellets, float points, float spread, float reach, float w) {
  const int32_t me = q.self();
  fire_pellets_from(q, q.v(me, q.L.f.origin) + q.v(me, q.L.f.view_ofs), pellets, points, spread,
                    reach, w);
}

namespace {

// A cut `reach` in front: `points` to what bleeds, the weapon's land sound on a wall.
void fire_blade(A& q, float w) {
  const int32_t me = q.self();
  const Vec3 from = q.v(me, q.L.f.origin) + q.v(me, q.L.f.view_ofs);
  q.traceline(from, from + q.v_forward() * weapon_number(q, w, 7), kLagged, me);
  if (q.gf(q.L.g.trace_fraction) == 1) return;
  if (on(q.f(q.gi(q.L.g.trace_ent), q.L.f.takedamage))) {
    q.set_i(q.gi(q.L.g.trace_ent), f_deathtype, q.s(s_cut_down));
    if (q.deathmatch() == 4) {
      damage(q, q.gi(q.L.g.trace_ent), me, me, 75);  // deathmatch 4's blade
    } else {
      damage(q, q.gi(q.L.g.trace_ent), me, me, weapon_number(q, w, 5));
    }
    line_ended(q, w, 3, true);
  } else {
    weapon_sound(q, me, w, 13);
    line_ended(q, w, 3, false);
  }
}

}  // namespace

// fire_pellets(pellets, points, spread): fire_pellets_far's to 2048 units.
void fire_pellets(A& q, float pellets, float points, float spread) {
  fire_pellets_far(q, pellets, points, spread, 2048);
}

// A missile spawned at `from`, flying along v_forward at `spd`, removed after `life` seconds.
int32_t launch_from(A& q, Vec3 from, int32_t mdl, float mtype, float spd, float life) {
  const int32_t me = q.self();
  const int32_t m = q.spawn();
  q.set_i(m, q.L.f.owner, me);
  q.set_f(m, q.L.f.movetype, mtype);
  q.set_f(m, q.L.f.solid, kSolidBbox);
  q.set_v(m, q.L.f.velocity, q.v_forward() * spd);
  q.set_v(m, q.L.f.angles, q.vectoangles(q.v(m, q.L.f.velocity)));
  q.set_f(m, q.L.f.nextthink, q.time() + life);
  q.set_i(m, q.L.f.think, q.fn(fn_remove_self));
  q.setmodel(m, mdl);
  q.setsize(m, {0, 0, 0}, {0, 0, 0});
  q.setorigin(m, from);
  missile_now(q, m);
  return m;
}

// The same from the eye, a little ahead and below it.
int32_t launch(A& q, int32_t mdl, float mtype, float spd, float life) {
  const int32_t me = q.self();
  const Vec3 eye = q.v(me, q.L.f.origin) + q.v(me, q.L.f.view_ofs);
  return launch_from(q, eye + q.v_forward() * 8 - Vec3{0, 0, 8}, mdl, mtype, spd, life);
}

namespace {

// Weapon `w`'s missile at its row's speed and life, carrying `w` for its touch and blast.
int32_t launch_weapon(A& q, float w, float mtype) {
  const int32_t mdl = weapon_missile(q, w);
  const float spd = weapon_number(q, w, 7);
  const float life = weapon_number(q, w, 8);
  const int32_t m = launch(q, mdl, mtype, spd, life);
  q.set_f(m, q.L.f.weapon, w);
#if defined(SE_RULES_CAMPAIGN)
  if (mtype == kMovetypeFlymissile) sq_offer_dodge(q, m);  // a nail or a rocket: Quake II's dodge
#endif
  return m;
}

void fire_spike(A& q, float w) {
  const int32_t m = launch_weapon(q, w, kMovetypeFlymissile);
  q.set_i(m, q.L.f.classname, q.s(s_spike));
  q.set_f(m, f_dmg, weapon_number(q, w, 5));
  q.set_i(m, q.L.f.touch, q.fn(fn_spike_touch));
}

// Which way `self`'s blast at `at` faces: off the wall just ahead of it, or up when it went off by
// its clock; nowhere (0) on a body.
Vec3 burst_facing(A& q, Vec3 at, int32_t spare) {
  if (spare != q.world() && on(q.f(spare, q.L.f.takedamage))) return {};
  const Vec3 flies = q.normalize(q.v(q.self(), q.L.f.velocity));
  if (same_vec(flies, {0, 0, 0})) return {0, 0, 1};
  q.traceline(at, at + flies * kFaceAhead, 1, q.self());
  return q.gf(q.L.g.trace_fraction) < 1 ? q.gv(q.L.g.trace_plane_normal) : Vec3{0, 0, 1};
}

// A missile's blast where it is: its row's splash to everything near but `spare`, its sound.
void blast_at(A& q, int32_t spare) {
  const int32_t me = q.self();
  radius_damage(q, me, q.i(me, q.L.f.owner), weapon_number(q, q.f(me, q.L.f.weapon), 9), spare,
                q.i(me, f_deathtype));
  const int32_t snd = weapon_word(q, q.f(q.self(), q.L.f.weapon), 14);
  if (!q.is(snd, "-")) q.sound(q.self(), kChanVoice, snd, 1, kAttnNorm);
#if defined(SE_RULES_CAMPAIGN)
  sq_note_impact(q, me, q.v(me, q.L.f.origin));  // Quake II's monsters may hear where it blew
#endif
  const Vec3 at = q.v(me, q.L.f.origin);
  if (const float told = told_by_row(q, q.f(me, q.L.f.weapon), kToldBurst); told > 0)
    q.pointparticles(told, at, burst_facing(q, at, spare), 1);
  else
    effect_explosion(q, at);
  q.remove(q.self());
}

int32_t fire_grenade(A& q, float w) {
  const int32_t m = launch_weapon(q, w, kMovetypeBounce);
  q.set_i(m, q.L.f.classname, q.s(s_grenade));
  q.set_v(m, q.L.f.velocity, q.v(m, q.L.f.velocity) + Vec3{0, 0, 200});
  q.set_v(m, q.L.f.avelocity, {300, 300, 300});
  q.set_v(m, q.L.f.angles, q.vectoangles(q.v(m, q.L.f.velocity)));
  q.set_i(m, q.L.f.touch, q.fn(fn_grenade_touch));
  q.set_i(m, q.L.f.think, q.fn(fn_blast));
  q.set_i(m, f_deathtype, q.s(s_gibbed_by_a_grenade));
  return m;
}

int32_t fire_rocket(A& q, float w) {
  const int32_t m = launch_weapon(q, w, kMovetypeFlymissile);
  q.set_i(m, q.L.f.classname, q.s(s_rocket));
  q.set_i(m, q.L.f.touch, q.fn(fn_rocket_touch));
  midair_fired(q, m);
  return m;
}

// A beam its reach long; in water it discharges its splash a cell to everything near.
void fire_arc(A& q, float w) {
  const int32_t me = q.self();
  const float reach = weapon_number(q, w, 7);
  const Vec3 from = q.v(me, q.L.f.origin) + q.v(me, q.L.f.view_ofs);
  q.traceline(from, from + q.v_forward() * reach, 1, me);
  effect_beam(q, from, q.gv(q.L.g.trace_endpos));
  const bool lets_go = weapon_number(q, w, 9) > 0;  // an arc with no splash is one under water too
  if ((q.f(me, q.L.f.waterlevel) > 1) & lets_go) {
    // Deathmatch 4: one time in two it kills the firer outright (the draw made either way).
    const bool dm4 = q.deathmatch() == 4;
    const bool half = q.random() < 0.5f;
    if (dm4 & half) {
      q.set_i(me, f_deathtype, q.s(s_discharged));
      damage(q, me, me, me, 4000);
      return;
    }
    q.set_i(me, f_deathtype, q.s(s_discharged));
    const float splash = weapon_number(q, w, 9);
    radius_damage(q, me, me, splash * ammo_for(q, w), q.world(), q.s(s_electrocuted));
    ammo_spend(q, w, ammo_for(q, w));
    weapon_select_best(q);
    return;
  }
  q.traceline(from, from + q.v_forward() * reach, kLagged, me);
  if (on(q.f(q.gi(q.L.g.trace_ent), q.L.f.takedamage))) {
    effect_impact(q, q.gv(q.L.g.trace_endpos), 3, 1);
    q.set_i(q.gi(q.L.g.trace_ent), f_deathtype, q.s(s_shafted));
    damage(q, q.gi(q.L.g.trace_ent), me, me, weapon_number(q, w, 5));
  }
}

}  // namespace

// Word `i` of weapon `w`'s row (good until the next row is read), and as a number.
int32_t weapon_word(A& q, float w, float i) {
  q.tokenize(weapon_row(q, w));
  return q.argv(i);
}
float weapon_number(A& q, float w, float i) { return number_of(q, weapon_word(q, w, i)); }

// The number key of weapon bit `w` (1..8), the order the best-weapon choice prefers.
float weapon_rank(float w) {
  for (int key = kWeaponKeys; key >= 1; key--)
    if (w == kWeaponOfKey[key - 1]) return static_cast<float>(key);
  return 0;
}

// The ammunition `self` has for weapon `w`; a weapon that fires none always has its one.
float ammo_for(A& q, float w) {
  const Ammunition* a = ammunition_of(q, w);
  return a != nullptr ? q.f(q.self(), q.L.f.*a->count) : 1.0f;
}

// The status bar's ammunition and the view model for the held weapon.
void weapon_show(A& q) {
  const int32_t me = q.self();
  q.set_f(me, q.L.f.currentammo, ammo_for(q, q.f(me, q.L.f.weapon)));
  const float items = q.f(me, q.L.f.items);
  q.set_f(me, q.L.f.items, items - band(items, kItShells | kItNails | kItRockets | kItCells));
  q.set_f(me, q.L.f.items, bor(q.f(me, q.L.f.items), ammo_bit(q, q.f(me, q.L.f.weapon))));
  q.set_i(me, q.L.f.weaponmodel, weapon_model(q, q.f(me, q.L.f.weapon)));
  q.set_f(me, q.L.f.weaponframe, q2_hand_frame(q, q.f(me, q.L.f.weapon)));
}

// Weapon `w` in `self`'s hand: at once, or once Quake II's hand has put its own away.
void weapon_set(A& q, float w) {
  if (!q2_hand_asks(q, w)) q.set_f(q.self(), q.L.f.weapon, w);
  weapon_show(q);
}

// The best carried weapon with ammunition: the highest rank, the arc only out of water.
void weapon_select_best(A& q) {
  if (quake_rules(q)) {
    weapon_set(q, quake_best_weapon(q));
    return;
  }
  for (int rank = 8; rank > 1; rank--) {
    const float w = weapon_of_rank(static_cast<float>(rank));
    if (carried_and_loaded(q, w)) {
      const bool not_beam = !q.is(weapon_word(q, w, 0), "beam");
      const bool dry = q.f(q.self(), q.L.f.waterlevel) <= 1;
      if (not_beam | dry) {
        weapon_set(q, w);
        return;
      }
    }
  }
  weapon_set(q, kWBlade);
}

// Impulses 1..8 pick that weapon when carried and loaded; 10 the next carried one.
void weapon_impulse(A& q) {
  const int32_t me = q.self();
  const float impulse = q.f(me, q.L.f.impulse);
  if ((impulse >= 1) & (impulse <= 8)) {
    const float w = weapon_of_rank(impulse);
    if (band(q.f(me, q.L.f.items), w) == 0) {
      say_to(q, me, kPrintHigh, {q.s(s_no_weapon)});
    } else if (ammo_for(q, w) < weapon_cost(q, w)) {
      say_to(q, me, kPrintHigh, {q.s(s_not_enough_ammo)});
    } else {
      weapon_set(q, w);
    }
  } else if ((impulse == 10) | ((impulse == 12) & quake_rules(q))) {
    // 10 the next carried one; under Quake's rules 12 the one before.
    const float step = impulse == 12 ? -1.0f : 1.0f;
    const float wanted = q.f(me, f_q2_wanted);  // one on its way up already: on from it
    float rank = weapon_rank(wanted > 0 ? wanted : q.f(me, q.L.f.weapon));
    for (int tries = 0; tries < 8; tries++) {
      rank = rank + step;
      if (rank > 8) rank = 1;
      if (rank < 1) rank = 8;
      const float w = weapon_of_rank(rank);
      if (carried_and_loaded(q, w)) {
        weapon_set(q, w);
        break;
      }
    }
  }
  q.set_f(q.self(), q.L.f.impulse, 0);
}

// void() spike_touch.
void spike_touch(A& q) {
  const int32_t me = q.self();
  if (q.other() == q.i(me, q.L.f.owner)) return;
  if (q.pointcontents(q.v(me, q.L.f.origin)) == kContentSky) {
    q.remove(me);
    return;
  }
  if (on(q.f(q.other(), q.L.f.takedamage))) {
    effect_impact(q, q.v(me, q.L.f.origin), 1, 1);
    q.set_i(q.other(), f_deathtype, q.s(s_nailed));
    damage(q, q.other(), me, q.i(me, q.L.f.owner), q.f(me, f_dmg));
  } else {
#if defined(SE_RULES_CAMPAIGN)
    sq_note_impact(q, me, q.v(me, q.L.f.origin));  // Quake II's monsters may hear where it landed
#endif
    effect_head(q, kTeSpike);
    write_vec(q, q.v(q.self(), q.L.f.origin));
    effect_send(q, q.v(q.self(), q.L.f.origin), kMulticastPhs);
  }
  q.remove(q.self());
}

// void() blast: blast_at(world).
void blast(A& q) { blast_at(q, q.world()); }

// void() rocket_touch.
void rocket_touch(A& q) {
  const int32_t me = q.self();
  if (q.other() == q.i(me, q.L.f.owner)) return;
  if (q.pointcontents(q.v(me, q.L.f.origin)) == kContentSky) {
    q.remove(me);
    return;
  }
  if (on(q.f(q.other(), q.L.f.takedamage))) {
    q.set_i(q.other(), f_deathtype, q.s(s_blown_apart));
    const bool drawn = quake_rules(q) && !on(q.g(g_arsenal_by_row));
    const float hit =
        drawn ? gc::q1_rocket_hit(q.random()) : weapon_number(q, q.f(me, q.L.f.weapon), 5);
    damage(q, q.other(), me, q.i(me, q.L.f.owner), hit);
  }
  // Back the blast off the wall so its centre is in the open.
  q.set_v(me, q.L.f.origin, q.v(me, q.L.f.origin) - q.normalize(q.v(me, q.L.f.velocity)) * 8);
  q.set_i(me, f_deathtype, q.s(s_blown_apart));
  blast_at(q, q.other());
}

// void() grenade_touch.
void grenade_touch(A& q) {
  const int32_t me = q.self();
  if (q.other() == q.i(me, q.L.f.owner)) return;
  if (q.f(q.other(), q.L.f.takedamage) == kDamageAim) {
    blast(q);
    return;
  }
  const int32_t snd = weapon_word(q, q.f(me, q.L.f.weapon), 13);
  if (!q.is(snd, "-")) q.sound(me, kChanVoice, snd, 1, kAttnNorm);
  if (same_vec(q.v(me, q.L.f.velocity), {0, 0, 0})) q.set_v(me, q.L.f.avelocity, {0, 0, 0});
}

namespace {

// QUAKE'S OWN FIRING (`quake_rules`): each weapon's frames on the body, the blade's hit a fifth of
// a second after the swing, the double's single barrel and the heavy spiker's single nail when
// one is left, the spiker's nails from either side in turn, the grenade's scatter when the view is
// pitched, the rocket's hit of 100 to 120, the arc gun's start and hit sounds and its three damage
// lines, the quad heard, and the switch to the best weapon when the held one runs dry
// (porting/shooters-edge/qw-dm-rules.md § 16, 17).

using Axes = gc::ShotAxes<Vec3>;

// The aim as the view's axes stand (`makevectors` made them).
Axes aim_of(A& q) { return {q.v_forward(), q.v_right(), q.v_up()}; }

// These rules' world as a host of Quake's shots (games/q1/defs/q1_shots.hpp).
struct Shots {
  A& q;
  int32_t me = q.self();

  struct Met {
    float fraction = 1;
    int32_t ent = 0;
    Vec3 end{};
  };
  Met line(Vec3 from, Vec3 to) {
    q.traceline(from, to, kLagged, me);
    return {q.gf(q.L.g.trace_fraction), q.gi(q.L.g.trace_ent), q.gv(q.L.g.trace_endpos)};
  }
  static bool clear(const Met& m) { return m.fraction == 1; }
  int body(const Met& m) const { return on(q.f(m.ent, q.L.f.takedamage)) ? m.ent : -1; }
  float crandom() { return SE_RULES_NS::crandom(q); }
  void pellet(const Met& m, bool harmed) { effect_impact(q, m.end, 1, harmed ? 1.0f : 0.0f); }
  void blow(int32_t body, const Met&, Vec3, float points) {
    q.set_i(body, f_deathtype, q.s(s_shot));
    damage(q, body, me, me, points);
  }
  void strike(gc::Q1Strike by, const Met& m, int32_t body, Vec3, float points) {
    if (by == gc::Q1Strike::lightning) {
      effect_impact(q, m.end, 3, 1);
      q.set_i(body, f_deathtype, q.s(s_shafted));
      damage(q, body, me, me, points);
      return;
    }
    q.set_i(body, f_deathtype, q.s(s_cut_down));
    const float dm = q.deathmatch();  // modes 4 and 5 cut deeper
    damage(q, body, me, me, ((dm == 4) | (dm == 5)) ? 75.0f : points);
    effect_impact(q, m.end, 3, 1);
  }
  void rings(const Met& m) {
    weapon_sound(q, me, kWBlade, 13);
    effect_impact(q, m.end, 3, 0);
  }
  Vec3 wall(Vec3 from, Vec3 to) {
    q.traceline(from, to, 1, me);
    return q.gv(q.L.g.trace_endpos);
  }
  void beam(Vec3 from, Vec3 to) { effect_beam(q, from, to); }
};

// The arc gun under water: every cell let go at once round the firer, or in modes 4 and 5 one
// time in two the firer alone killed.
void quake_discharge(A& q, float w) {
  const int32_t me = q.self();
  const float dm = q.deathmatch();
  q.set_i(me, f_deathtype, q.s(s_discharged));
  if (((dm == 4) | (dm == 5)) & (q.random() < 0.5f)) {
    damage(q, me, me, me, 4000);
    return;
  }
  radius_damage(q, me, me, gc::kQ1DischargePerCell * ammo_for(q, w), q.world(),
                q.s(s_electrocuted));
  ammo_spend(q, w, ammo_for(q, w));
}

// The arc gun heard: its start once a hold, its hum every so often while the beam is on.
void arc_started(A& q) {
  const int32_t me = q.self();
  if (q.f(me, f_beam_held) != 0) return;
  q.sound(me, kChanAuto, q.s(s_lstart_wav), 1, kAttnNorm);
  q.set_f(me, f_beam_held, 1);
}
void arc_hums(A& q, int32_t hum) {
  const int32_t me = q.self();
  if (q.time() < q.f(me, f_beam_next)) return;
  q.sound(me, kChanWeapon, hum, 1, kAttnNorm);
  q.set_f(me, f_beam_next, q.time() + gc::kQ1BeamSoundEvery);
}

void quake_weapon_frame(A& q) {
  const int32_t me = q.self();
  if ((q.f(me, f_blade_at) != 0) & (q.time() >= q.f(me, f_blade_at))) {
    q.set_f(me, f_blade_at, 0);
    if (q.f(me, q.L.f.deadflag) == kDeadNo) {
      q.makevectors(q.v(me, q.L.f.v_angle));
      Shots cut{q};
      gc::q1_axe(cut, q.v(me, q.L.f.origin), aim_of(q));
    }
  }
  if (q.f(me, q.L.f.button0) == 0) {
    q.set_f(me, f_beam_held, 0);
    q.set_f(me, f_run_of, 0);
  }
  if (q.time() < q.f(me, f_attack_finished)) return;
  if (q.f(me, q.L.f.deadflag) != kDeadNo) return;
  const float w = q.f(me, q.L.f.weapon);
  const float have = ammo_for(q, w);
  // A weapon showing none switches to the best one, pressed or not.
  if ((w != kWBlade) & (have == 0)) {
    weapon_set(q, quake_best_weapon(q));
    q.set_f(me, f_beam_held, 0);
    return;
  }
  if (q.f(me, q.L.f.button0) == 0) return;
  const bool single = ((w == kWDouble) | (w == kWHeavySpiker)) & (have == 1);
  if ((have < weapon_cost(q, w)) & !single) {
    weapon_set(q, quake_best_weapon(q));
    return;
  }
  q.makevectors(q.v(me, q.L.f.v_angle));
  // Held, the spikers and the arc gun fire every tenth of a second whatever the steps' length: a
  // shot that waited for its step gives the wait back to the next.
  const bool runs = (w == kWSpiker) | (w == kWHeavySpiker) | (w == kWArc);
  const float due = q.f(me, f_attack_finished);
  const bool on_time = runs & (q.f(me, f_run_of) == w) & (q.time() - due < gc::kQ1RunSlack);
  q.set_f(me, f_attack_finished, (on_time ? due : q.time()) + weapon_delay(q, w));
  q.set_f(me, f_run_of, runs ? w : 0);
  q.set_f(me, f_show_hostile, q.time() + 1);
  q.set_f(me, q.L.f.effects, bor(q.f(me, q.L.f.effects), kEfMuzzleflash));
  quake_fire_frames(q, w, true);
  quake_quad_heard(q);
  Shots shots{q};
  const Vec3 origin = q.v(me, q.L.f.origin);
  const Axes aim = aim_of(q);
  if (w == kWBlade) {
    weapon_sound(q, me, w, 11);
    q.set_f(me, f_blade_at, q.time() + gc::kQ1AxeDelay);
  } else if ((w == kWScatter) | ((w == kWDouble) & single)) {
    ammo_spend(q, w, 1);
    weapon_sound(q, me, kWScatter, 11);
    gc::q1_pellets(shots, origin, aim, false);
  } else if (w == kWDouble) {
    ammo_spend(q, w, 2);
    weapon_sound(q, me, w, 11);
    gc::q1_pellets(shots, origin, aim, true);
  } else if ((w == kWSpiker) | (w == kWHeavySpiker)) {
    const bool heavy = (w == kWHeavySpiker) & !single;
    ammo_spend(q, w, heavy ? 2.0f : 1.0f);
    weapon_sound(q, me, heavy ? w : kWSpiker, 11);
    const int32_t m = launch_weapon(q, heavy ? w : kWSpiker, kMovetypeFlymissile);
    q.set_i(m, q.L.f.classname, q.s(s_spike));
    q.set_f(m, f_dmg, heavy ? gc::kQ1SuperSpikeDamage : gc::kQ1SpikeDamage);
    q.set_i(m, q.L.f.touch, q.fn(fn_spike_touch));
    const bool left = q.f(me, f_nail_side) != 0;
    if (!heavy) q.set_f(me, f_nail_side, left ? 0.0f : 1.0f);
    q.setorigin(m, gc::q1_nail_from(origin, aim, heavy, left));
  } else if (w == kWGrenades) {
    ammo_spend(q, w, 1);
    if (q.deathmatch() == 4) {  // mode 4: slower, and each shot costs the firer 10
      q.set_f(me, f_attack_finished, q.time() + 1.1f);
      q.set_i(me, f_deathtype, q.s(s_gibbed_by_a_grenade));
      damage(q, me, me, me, 10);
    }
    weapon_sound(q, me, w, 11);
    const int32_t m = fire_grenade(q, w);
    const Vec3 v = gc::q1_grenade_throw(shots, aim, q.v(me, q.L.f.v_angle).x == 0);
    q.set_v(m, q.L.f.velocity, v);
    q.set_v(m, q.L.f.angles, q.vectoangles(v));
    q.setorigin(m, origin);  // thrown from the player's middle, not the eye
  } else if (w == kWRockets) {
    ammo_spend(q, w, 1);
    weapon_sound(q, me, w, 11);
    const int32_t m = fire_rocket(q, w);
    q.setorigin(m, gc::q1_rocket_from(origin, aim));
  } else if (w == kWArc) {
    arc_started(q);
    if (q.f(me, q.L.f.waterlevel) > 1) {
      quake_discharge(q, w);
    } else {
      ammo_spend(q, w, 1);
      arc_hums(q, q.s(s_lhit_wav));
      gc::q1_lightning(shots, origin, aim);
    }
  }
  weapon_show(q);
}

}  // namespace

namespace {

// Which of the figure's firing runs a row's way of firing plays (`quake_fire_frames` reads the
// weapon it is given): the blade swings, the spikers alternate, the launchers kick, the arc gun
// flickers; pellets, and any way not named here, the shotgun's.
struct BodyRun {
  std::string_view fire;
  float as;
};
constexpr BodyRun kBodyRuns[] = {{"melee", kWBlade},
                                 {"spike", kWSpiker},
                                 {"grenade", kWGrenades},
                                 {"rocket", kWRockets},
                                 {"beam", kWArc}};

float body_weapon_of(A& q, int32_t fire) {
  const std::string_view way = q.text(fire);
  for (const BodyRun& r : kBodyRuns)
    if (r.fire == way) return r.as;
  return kWScatter;
}

}  // namespace

namespace {

// Weapon `w`'s row as the shared shots read it (classic/lent_shots.hpp).
gc::LentArm row_arm(A& q, float w) {
  using gc::LentShot;
  const std::string_view fire = q.text(weapon_word(q, w, 0));
  gc::LentArm a;
  a.shot = fire == "pellets"   ? LentShot::rounds
           : fire == "grenade" ? LentShot::grenade
           : fire == "rocket"  ? LentShot::rocket
           : fire == "beam"    ? LentShot::arc
                               : LentShot::blade;
  a.cost = static_cast<int32_t>(weapon_number(q, w, 2));
  a.count = static_cast<int32_t>(weapon_number(q, w, 4));
  a.damage = weapon_number(q, w, 5);
  a.spread = weapon_number(q, w, 6);
  a.reach = a.speed = weapon_number(q, w, 7);
  a.life_s = weapon_number(q, w, 8);
  a.splash = weapon_number(q, w, 9);
  if (const float rise = weapon_number(q, w, kRiseWord); rise != 0) a.rise = rise;
  return a;
}

// These rules' world as a host of a shot its row says whole, weapon `w`'s.
struct RowShots : Shots {
  float w = 0;

  Vec3 eye() const { return q.v(me, q.L.f.origin) + q.v(me, q.L.f.view_ofs); }
  static Vec3 end(const Met& m) { return m.end; }
  void lands(gc::LentShot kind, const Met&, bool harmed) {
    if (kind == gc::LentShot::arc && !harmed) return;
    if (kind == gc::LentShot::blade && !harmed) weapon_sound(q, me, w, 13);
    line_ended(q, w, kind == gc::LentShot::rounds ? 1.0f : 3.0f, harmed);
  }
  void blow(gc::LentShot kind, int32_t body, const Met&, Vec3, float points) {
    const bool cut = kind == gc::LentShot::blade;
    q.set_i(body, f_deathtype,
            q.s(cut                         ? s_cut_down
                : kind == gc::LentShot::arc ? s_shafted
                                            : s_shot));
    damage(q, body, me, me, cut && q.deathmatch() == 4 ? 75.0f : points);  // mode 4's blade
  }
  void bolt(Vec3 from, Vec3 to) { effect_beam(q, from, to); }
  void swings(float after) { q.set_f(me, f_blade_at, q.time() + after); }
  void throws(gc::LentShot kind, const gc::LentThrow<Vec3>& t) {
    const bool lobbed = kind == gc::LentShot::grenade;
    const int32_t m = lobbed ? fire_grenade(q, w) : fire_rocket(q, w);
    q.set_v(m, q.L.f.velocity, t.velocity);
    q.set_v(m, q.L.f.angles, q.vectoangles(t.velocity));
  }
  void burns() {}  // the flamethrower's frame is its own (rules_common_flames.cpp)
  bool wet() const { return q.f(me, q.L.f.waterlevel) > 1; }
  bool under() const { return q.f(me, q.L.f.waterlevel) > 2; }
  int empties() {
    const float all = ammo_for(q, w);
    ammo_spend(q, w, all);
    return static_cast<int>(all);
  }
  void discharge(float points) {
    // Deathmatch 4: one time in two it kills the firer outright (the draw made either way).
    const bool dm4 = q.deathmatch() == 4;
    const bool half = q.random() < 0.5f;
    q.set_i(me, f_deathtype, q.s(s_discharged));
    if (dm4 & half)
      damage(q, me, me, me, 4000);
    else
      radius_damage(q, me, me, points, q.world(), q.s(s_electrocuted));
  }
};

// A WEAPON FIRED BY ITS ROW UNDER QUAKE'S RULES (`arsenal_by_row`: profiles/own_remix.hpp's lines):
// what the row alone does not say. A blade lands its row's `life` after the swing; a nail or a beam
// held keeps its pace whatever the steps' length, as Quake's own do.
void row_between_shots(A& q) {
  const int32_t me = q.self();
  if ((q.f(me, f_blade_at) != 0) & (q.time() >= q.f(me, f_blade_at))) {
    q.set_f(me, f_blade_at, 0);
    if (q.f(me, q.L.f.deadflag) == kDeadNo) {
      q.makevectors(q.v(me, q.L.f.v_angle));
      RowShots host{{q}, kWBlade};
      gc::lent_cut(host, row_arm(q, kWBlade), host.eye(), aim_of(q));
    }
  }
  if (q.f(me, q.L.f.button0) == 0) {
    q.set_f(me, f_beam_held, 0);
    q.set_f(me, f_run_of, 0);
  }
}

// When the next shot of `w` counts from: now, or for a held one when this was due.
float row_shot_from(A& q, float w) {
  const int32_t me = q.self();
  const int32_t fire = weapon_word(q, w, 0);
  const bool runs = q.is(fire, "spike") || q.is(fire, "beam");
  const float due = q.f(me, f_attack_finished);
  const bool on_time = runs & (q.f(me, f_run_of) == w) & (q.time() - due < gc::kQ1RunSlack);
  q.set_f(me, f_run_of, runs ? w : 0);
  return on_time ? due : q.time();
}

}  // namespace

// Fires the held weapon when attack is down and it is ready: its row says how.
void weapon_frame(A& q) {
  const int32_t me = q.self();
  if (q2_weapon_frame(q)) return;     // a Quake II weapon steps its own hand
  if (q3_weapon_frame(q)) return;     // a Quake III Arena weapon runs its own clock
  if (flame_weapon_frame(q)) return;  // the flamethrower's, by any rules
  const bool by_row = on(q.g(g_arsenal_by_row));
  if (quake_rules(q) & !by_row) {
    quake_weapon_frame(q);
    return;
  }
  if (by_row) row_between_shots(q);
  if (q.time() < q.f(me, f_attack_finished)) return;
  if (q.f(me, q.L.f.deadflag) != kDeadNo) return;
  if (q.f(me, q.L.f.button0) == 0) return;
  const float w = q.f(me, q.L.f.weapon);
  if (ammo_for(q, w) < weapon_cost(q, w)) {
    weapon_select_best(q);
    return;
  }
  q.makevectors(q.v(me, q.L.f.v_angle));
  const float from = by_row ? row_shot_from(q, w) : q.time();
  q.set_f(me, f_attack_finished, from + weapon_delay(q, w));
  q.set_f(me, f_show_hostile, q.time() + 1);  // the noise wakes monsters that hear it
  ammo_spend(q, w, weapon_cost(q, w));
  q.set_f(me, q.L.f.effects, bor(q.f(me, q.L.f.effects), kEfMuzzleflash));
  if (by_row && q.is(weapon_word(q, w, 0), "beam")) {
    const int32_t hum = weapon_word(q, w, 11);  // another game's arc has no start of Quake's
    if (q.is(hum, "weapons/lhit.wav")) arc_started(q);
    arc_hums(q, hum);
  } else {
    weapon_sound(q, me, w, 11);
  }
  if (quake_rules(q)) quake_quad_heard(q);
  const int32_t fire = weapon_word(q, w, 0);
  quake_fire_frames(q, body_weapon_of(q, fire), quake_rules(q));  // the body's shot, by its way
  if (by_row && !q.is(fire, "spike")) {
    RowShots host{{q}, w};
    gc::lent_shoot(host, row_arm(q, w), host.eye(), aim_of(q));
  } else if (q.is(fire, "melee")) {
    fire_blade(q, w);
  } else if (q.is(fire, "pellets")) {
    const float n = weapon_number(q, w, 4);
    const float points = weapon_number(q, w, 5);
    const float spread = weapon_number(q, w, 6);
    const float reach = weapon_number(q, w, 7);
    fire_pellets_far(q, n, points, spread, reach, w);
  } else if (q.is(fire, "spike")) {
    fire_spike(q, w);
  } else if (q.is(fire, "grenade")) {
    fire_grenade(q, w);
  } else if (q.is(fire, "rocket")) {
    fire_rocket(q, w);
  } else if (q.is(fire, "beam")) {
    fire_arc(q, w);
  }
  weapon_show(q);
  if (ammo_for(q, w) < weapon_cost(q, w)) weapon_select_best(q);
}

// Reads the arsenal and loads what its rows name: every view model, every missile, every sound.
void weapon_precache(A& q) {
  // The QC counts its slots and words in floats; small whole numbers, the same in ints.
  for (int slot = 1; slot <= 8; slot++) arsenal_keep(q, static_cast<float>(slot));
  for (int slot = 1; slot <= 8; slot++)
    q.precache_model(weapon_model(q, weapon_of_rank(static_cast<float>(slot))));
  for (int slot = 1; slot <= 8; slot++) {
    const int32_t name = weapon_missile(q, weapon_of_rank(static_cast<float>(slot)));
    if (!q.is(name, "-")) q.precache_model(name);
  }
  for (int slot = 1; slot <= 8; slot++) {
    for (int i = 11; i <= 14; i++) {
      if (i != 12) {
        const int32_t name =
            weapon_word(q, weapon_of_rank(static_cast<float>(slot)), static_cast<float>(i));
        if (!q.is(name, "-")) q.precache_sound(name);
      }
    }
  }
  q.set_g(g_arsenal_by_row, q.cvar(q.s(s_arsenal_by_row)));  // read once: every shot asks it
  q2_weapon_precache(q);
  q3_weapon_precache(q);
}

}  // namespace shooters_edge::server::rules::SE_RULES_NS
