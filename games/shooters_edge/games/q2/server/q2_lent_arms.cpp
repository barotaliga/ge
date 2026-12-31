// Another game's lent things in Quake II's rules (q2_lent_arms.hpp).
//
// ge:summary Lent weapons, armour and health in Quake II's places: the places, clock, shots, items
// ge:keywords cr_items rtcw lent-arms sq_lent lent_fire lent_arms_frame blade arc flamethrower q2
// ge:skill shooter
// ge:test tests/shooters_edge_remix_q2_lent_arms_test.cpp
#include "shooters_edge/games/q2/server/q2_lent_arms.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <utility>

#include "shooters_edge/classic/lent_shots.hpp"
#include "shooters_edge/games/q2/server/q2_combat.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_fight_internal.hpp"
#include "shooters_edge/games/q2/server/q2_items.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_round_host.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_stats.hpp"
#include "shooters_edge/profiles/lent_remix.hpp"
#include "shooters_edge/profiles/own_remix.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/server/lent_fire.hpp"

namespace shooters_edge::server {

namespace {

using ge::classic::LentArm;
using ge::classic::LentShot;
namespace fight = detail::q2_fight;

// Which of a lender's things each of Quake II's places takes, by the lender's words.
struct ArmPlace {
  SqWeapon weapon;
  std::string_view arm;
};
struct AmmoPlace {
  SqAmmo ammo;
  std::string_view box;
};
struct ItemPlace {
  std::string_view item, thing;
};
struct Places {
  std::string_view items;  // the lender's content profile id
  std::span<const ArmPlace> arms;
  std::span<const AmmoPlace> ammo;
  std::span<const ItemPlace> armour, health;
};

// Return to Castle Wolfenstein's: the pistol and the submachine gun share the shells (9 mm), the
// automatic rifle and the minigun the bullets (7.92 mm). Grenades and rockets keep the game's
// boxes: a grenade is the game's own hand grenade too.
constexpr ArmPlace kRtcwArms[] = {
    {SqWeapon::blaster, "knife"},
    {SqWeapon::shotgun, "luger"},
    {SqWeapon::super_shotgun, "mp40"},
    {SqWeapon::machinegun, "fg42"},
    {SqWeapon::chaingun, "venom"},
    {SqWeapon::grenade_launcher, "grenade"},
    {SqWeapon::rocket_launcher, "panzerfaust"},
    {SqWeapon::hyperblaster, profiles::kArcSlotTakes},
};
constexpr AmmoPlace kRtcwAmmo[] = {
    {SqAmmo::shells, "9mm"}, {SqAmmo::bullets, "7.92mm"}, {SqAmmo::cells, "cells"}};
constexpr ItemPlace kRtcwArmour[] = {{"item_armor_jacket", "helmet"},
                                     {"item_armor_combat", "flak_jacket"},
                                     {"item_armor_body", "flak_jacket"}};
constexpr ItemPlace kRtcwHealth[] = {{"item_health_small", "health_small"},
                                     {"item_health", "health_medium"},
                                     {"item_health_large", "health_large"}};
constexpr Places kPlaces[] = {{"rtcw", kRtcwArms, kRtcwAmmo, kRtcwArmour, kRtcwHealth}};

// The game's items' boxes reach 15 below their origin.
constexpr int kOwnLift = 15;
constexpr float kRoarEvery = 0.6f;  // s between two sounds of an arc or a fire held
constexpr int kLongestRun = 24;     // steps

int at(SqAmmo a) { return static_cast<int>(a); }

// The run of a weapon that fires each `refire` seconds: the shortest whose shots, spread evenly
// over its steps, keep the pace within a fiftieth of a shot.
void clock_of(SqLentArm& a, float refire, int most) {
  most = std::min(most, kLongestRun);
  float best = 1e9f;
  for (int n = 2; n <= most; n++) {
    const float shots = static_cast<float>(n) * 0.1f / std::max(refire, 0.01f);
    const float whole = std::max(std::floor(shots + 0.5f), 1.0f);
    const float off = std::fabs(shots - whole);
    if (off < best - 1e-4f) {
      best = off;
      a.run = n;
      a.rounds = static_cast<int>(whole);
    }
    if (off < 0.02f) return;
  }
}

std::unique_ptr<SqLent> make(const Places& places, const ge::classic::LentThings& things) {
  auto out = std::make_unique<SqLent>();
  out->items = places.items;
  out->things = &things;
  std::vector<profiles::Look> held;
  const float raised = static_cast<float>(things.lift - kOwnLift);
  const auto look = [&](std::vector<profiles::Look>& to, std::string_view from,
                        std::string_view name, float lift) {
    if (name.empty() || name == from) return;
    for (const profiles::Look& l : to)
      if (l.from == from) return;  // the first place that names it has it
    to.push_back({.from = from, .to = name, .offset = {0, 0, lift}});
  };
  const auto item_look = [&](int item, std::string_view model, std::string_view sound) {
    look(out->looks, kSqItems[item].model, model, raised);
    look(out->looks, kSqItems[item].sound, sound, 0);
  };
  for (const ArmPlace& p : places.arms) {
    const LentArm* arm = ge::classic::lent_named(things.arms, p.arm);
    if (arm == nullptr) continue;
    const auto w = static_cast<size_t>(p.weapon);
    const SqWeaponRow& row = kSqWeapons[w];
    SqLentArm& a = out->arms[w];
    a.row = arm;
    clock_of(a, arm->refire_s, row.last_idle - row.last_activate - 3);
    a.fire = arm->fire_sound;
    a.land = arm->land_sound;
    look(held, row.view_model, arm->held, 0);
    if (row.item != nullptr) item_look(sq_item(row.item), arm->lies, things.weapon_sound);
    if (arm->shot == LentShot::grenade || arm->shot == LentShot::rocket) {
      look(out->looks, kSqShotModels[static_cast<int>(row.shot)], arm->missile, 0);
      if (row.shot == SqShot::grenade) look(out->looks, fight::kBounce, arm->land_sound, 0);
    }
  }
  for (const AmmoPlace& p : places.ammo)
    if (const auto* box = ge::classic::lent_named(things.ammo, p.box)) {
      out->box[static_cast<size_t>(p.ammo)] = box->box;
      out->most[static_cast<size_t>(p.ammo)] = box->most;
      for (int i = 0; i < kSqItemCount; i++)
        if (kSqItems[i].kind == SqKind::ammo && kSqItems[i].ammo == p.ammo)
          item_look(i, box->model, things.ammo_sound);
    }
  // The heaviest first: the armours share one pickup sound of the game's.
  for (size_t k = places.armour.size(); k-- > 0;) {
    const ItemPlace& p = places.armour[k];
    const int item = sq_item(p.item);
    if (const auto* a = ge::classic::lent_named(things.armour, p.thing)) {
      out->armour[static_cast<size_t>(kSqItems[item].amount)] = a;
      item_look(item, a->model, a->sound);
    }
  }
  for (const ItemPlace& p : places.health) {
    const int item = sq_item(p.item);
    if (const auto* h = ge::classic::lent_named(things.health, p.thing)) {
      out->health[static_cast<size_t>(item)] = h;
      item_look(item, h->model, h->sound);
    }
  }
  out->told = out->looks.size();
  out->looks.insert(out->looks.end(), held.begin(), held.end());
  return out;
}

bool add_rounds(SqBody& b, SqAmmo kind, int rounds) {
  if (kind == SqAmmo::none) return false;
  int& have = b.ammo[at(kind)];
  const int most = b.max_ammo[at(kind)];
  if (have >= most) return false;
  have = std::min(have + rounds, most);
  return true;
}

// The most armour of the lender's a player wears.
int most_armour(const SqLent& lent) {
  int most = 0;
  for (const auto* a : lent.armour)
    if (a != nullptr) most = std::max(most, a->most);
  return most;
}

}  // namespace

const SqLent* sq_lent(std::string_view wear) {
  const auto places = std::find_if(std::begin(kPlaces), std::end(kPlaces),
                                   [&](const Places& p) { return p.items == wear; });
  const ge::classic::LentThings* things = places != std::end(kPlaces) ? lent_things(wear) : nullptr;
  if (things == nullptr) return nullptr;
  static std::mutex one;
  static std::map<const ge::classic::LentThings*, std::unique_ptr<SqLent>> made;
  const std::scoped_lock lock(one);
  std::unique_ptr<SqLent>& own = made[things];
  if (own == nullptr) own = make(*places, *things);
  return own.get();
}

int sq_lent_shots_seen(const SqLent& lent, int w, int before, int now) {
  const SqLentArm* a = sq_lent_arm(&lent, w);
  if (a == nullptr || before == now) return 0;
  // The steps of the run done as each frame is seen.
  const int first = kSqWeapons[w].last_activate + 1;
  const int done = now - first, was = before - first;
  if (done < 1 || done > a->run) return 0;
  const bool inside = was >= 1 && was <= a->run;
  int shots = 0;
  if (inside && was > done)
    for (int f = was; f < a->run; f++) shots += sq_lent_shots(*a, f);
  for (int f = inside && was < done ? was : 0; f < done; f++) shots += sq_lent_shots(*a, f);
  return shots;
}

void sq_lent_step(const SqLentArm& a, SqHand& h, SqBody& body, bool attack, bool infinite,
                  SqStep& out) {
  const SqWeaponRow& r = kSqWeapons[h.weapon];
  const int first = r.last_activate + 1;
  const bool again = attack && h.pending < 0 && (infinite || sq_can_fire(body, h.weapon));
  int f = h.frame - first;
  if (f >= a.run) {  // the run is over: round again while held, else ready
    if (!again) {
      h.state = SqHandState::ready;
      return;
    }
    f = 0;
  }
  int shots = sq_lent_shots(a, f);
  if (shots > 0 && f > 0 && !again) {  // let go or empty between two shots
    h.state = SqHandState::ready;
    h.frame = first + a.run + 1;  // past the run's end, so no shot is read off the frame
    return;
  }
  if (!infinite && a.row->cost > 0) {
    shots = std::min(shots, body.ammo[at(r.ammo)] / a.row->cost);
    body.ammo[at(r.ammo)] -= shots * a.row->cost;
  }
  out.shots = shots;
  h.frame = first + f + 1;
}

void sq_lent_body(SqBody& b, const SqLent& lent) {
  b.lent = &lent;
  for (size_t k = 0; k < lent.most.size(); k++)
    if (lent.most[k] > 0) b.max_ammo[k] = lent.most[k];
  const auto shotgun = static_cast<int>(SqWeapon::shotgun);
  if (sq_lent_arm(&lent, shotgun) == nullptr) return;
  b.counts[sq_item(kSqWeapons[shotgun].item)] = 1;
  const SqAmmo rounds = kSqWeapons[shotgun].ammo;
  b.ammo[at(rounds)] = lent.box[static_cast<size_t>(rounds)];
}

std::optional<bool> sq_lent_pick_up(int item, SqBody& b, int count) {
  if (b.lent == nullptr) return std::nullopt;
  const SqLent& lent = *b.lent;
  const SqItem& it = kSqItems[item];
  switch (it.kind) {
    case SqKind::armour: {
      const auto* a = lent.armour[static_cast<size_t>(it.amount)];
      const bool shard = it.amount == 0;
      if (a == nullptr && !shard) return std::nullopt;
      const int points = shard ? ge::classic::kQ2ArmourShard : a->points;
      const int most = shard ? most_armour(lent) : a->most;
      if (b.armour_count >= most) return false;
      b.armour_count = std::min(b.armour_count + points, most);
      b.armour = static_cast<SqArmour>(
          std::max({static_cast<int>(b.armour), static_cast<int>(SqArmour::jacket), it.amount}));
      return true;
    }
    case SqKind::health: {
      const auto* h = lent.health[static_cast<size_t>(item)];
      if (h == nullptr) return std::nullopt;
      const int limit = std::max(h->limit, b.max_health);
      if (b.health >= limit) return false;
      b.health = std::min(b.health + h->points, limit);
      b.counts[item]++;
      return true;
    }
    case SqKind::weapon:
      for (int w = 0; w < kSqWeaponCount; w++) {
        const SqLentArm* a = sq_lent_arm(&lent, w);
        if (a == nullptr || kSqWeapons[w].item == nullptr ||
            std::string_view(kSqWeapons[w].item) != it.classname)
          continue;
        add_rounds(b, it.ammo, a->row->holds);  // a weapon is always taken
        b.counts[item]++;
        return true;
      }
      return std::nullopt;
    case SqKind::ammo: {
      const int box = lent.box[static_cast<size_t>(it.ammo)];
      if (box <= 0) return std::nullopt;
      return add_rounds(b, it.ammo, count > 0 ? count : box);
    }
    default:
      return std::nullopt;
  }
}

float sq_lent_share(const SqBody& b) {
  const ge::classic::LentArmour* a =
      b.lent != nullptr ? b.lent->armour[static_cast<size_t>(b.armour)] : nullptr;
  return a != nullptr ? a->takes : kSqArmours[static_cast<int>(b.armour)].normal;
}

std::string sq_lent_told(const SqLent* lent, int w, ge::classic::ShotEnd end) {
  const SqLentArm* a = sq_lent_arm(lent, w);
  return a != nullptr ? ge::classic::told_name(lent->items, end, a->row->told) : std::string();
}

void lent_arms_precache(Q2Server& s) {
  if (s.lent == nullptr) return;
  for (const SqLentArm& a : s.lent->arms)
    for (const std::string* name : {&a.fire, &a.land})
      if (!name->empty() && std::find(s.sounds.begin(), s.sounds.end(), *name) == s.sounds.end())
        s.sounds.push_back(*name);
}

namespace {

constexpr int32_t kFireStops = sh::kSqSolid | sh::kSqWindow;

sh::Vec3f eye_of(const Q2Player& p) {
  return fight::unpack(p.move.origin) + sh::Vec3f{0, 0, p.view_height};
}
bool under(const Q2Player& p) { return p.water_level > 2; }

// A map entity's number among the bodies a shot meets, past the players' slots.
constexpr int kMapBodies = sh::kMaxClients;

// These rules' world as a host of a lent weapon's shot (classic/lent_shots.hpp): player `slot`'s,
// of `arm` in weapon `weapon`'s place, `quad` its damage's multiplier. A round splashes where it
// enters a liquid and leaves bubbles.
struct LentShots : fight::PlayerRounds {
  const LentArm& arm;
  const SqLentArm& own;
  int quad;
  // Where a missile leaves: the player's middle, the muzzle and the aim's axes.
  sh::Vec3f middle{}, muzzle{};
  sh::ViewAxes ax{};

  LentShots(Q2Server& server, int player, int held, const SqLentArm& lent, int times)
      : PlayerRounds(server, player, 0, 0, held, gc::kQ2HitBullet),
        arm(*lent.row),
        own(lent),
        quad(times) {}

  Q2Player& me() { return s.players[slot]; }
  Line line(sh::Vec3f from, sh::Vec3f to) {
    const Line l = PlayerRounds::line(from, to);
    if (arm.shot != LentShot::rounds) return l;
    if (liquid(from)) {
      bubbles(from, l.end);
    } else if (const auto in = surface(from, l.end); in.liquid != gc::Q2Liquid::none) {
      splash(in);
      bubbles(in.at, l.end);
    }
    return l;
  }
  static bool clear(const Line& l) { return l.fraction >= 1 || l.sky; }
  int body(const Line& l) const {
    if (l.player >= 0) return l.player;
    const bool harms =
        l.mover >= 0 && (monster_index(s, l.mover) >= 0 || fight::breaks(s, l.mover));
    return harms ? kMapBodies + l.mover : -1;
  }
  void lands(LentShot kind, const Line& l, bool harmed) {
    const bool monster = l.player < 0 && l.mover >= 0 && monster_index(s, l.mover) >= 0;
    if (l.player >= 0 || monster) {
      leave(gc::ShotEnd::flesh, monster ? fight::blood_of(s, l.mover) : gc::kQ2HitBlood, l);
      return;
    }
    // A wall that takes no blow rings out: a noise a monster with no enemy may hear.
    if (!harmed) monster_noise(s, slot, l.end, true);
    if (kind == LentShot::arc) return;
    if (kind == LentShot::blade && !own.land.empty())
      fight::sound(s, slot + 1, l.end, own.land.c_str());
    leave(gc::ShotEnd::wall, harmed ? sparks : mark, l);
  }
  void blow(LentShot kind, int body, const Line& l, sh::Vec3f dir, float points) {
    const int harm = static_cast<int>(points) * quad;
    const int push = kind == LentShot::rounds ? harm : 0;
    if (body < kMapBodies)
      fight::hurt(s, body, slot, dir, harm, push, false, weapon);
    else
      map_damage(s, body - kMapBodies, slot, harm, dir, false, &l.end);
  }
  void bolt(sh::Vec3f from, sh::Vec3f to) {
    fight::line_effect(s, "te_heatbeam", from, to, slot + 1);
  }
  void swings(float after) {
    me().lent_cut_at = s.level_time + static_cast<double>(after);
    me().lent_cut_with = weapon;
  }
  void throws(LentShot kind, const gc::LentThrow<sh::Vec3f>& t) {
    const SqShot flies = kind == LentShot::grenade ? SqShot::grenade : SqShot::rocket;
    fight::launch(s, slot, flies, middle, muzzle, ax, 0, quad, weapon, 0, 0, 0, &t);
  }
  void burns() { lent_fire_shot(s.lent_flames, arm, slot, s.level_time); }
  bool wet() { return me().water_level > 1; }
  bool under() { return me().water_level > 2; }
  int empties() { return std::exchange(me().body.ammo[at(kSqWeapons[weapon].ammo)], 0); }
  void discharge(float points) {
    const float blast = points * static_cast<float>(quad);
    fight::blast(s, fight::unpack(me().move.origin), slot, static_cast<int>(blast),
                 gc::lent_blast_reach(blast), -1, weapon);
  }
};

// Ours by the place each stands in, as the shared shots read them: the rows every game has.
constexpr LentArm kOwnShots[] = {
    profiles::lent_detail::shot_of(profiles::own_detail::own_in_slot(1, gc::kOwnInQ2[0])),
    profiles::lent_detail::shot_of(profiles::own_detail::own_in_slot(2, gc::kOwnInQ2[1])),
    profiles::lent_detail::shot_of(profiles::own_detail::own_in_slot(3, gc::kOwnInQ2[2])),
    profiles::lent_detail::shot_of(profiles::own_detail::own_in_slot(4, gc::kOwnInQ2[3])),
    profiles::lent_detail::shot_of(profiles::own_detail::own_in_slot(5, gc::kOwnInQ2[4])),
    profiles::lent_detail::shot_of(profiles::own_detail::own_in_slot(6, gc::kOwnInQ2[5])),
    profiles::lent_detail::shot_of(profiles::own_detail::own_in_slot(7, gc::kOwnInQ2[6])),
    profiles::lent_detail::shot_of(profiles::own_detail::own_in_slot(8, gc::kOwnInQ2[7])),
    profiles::lent_detail::shot_of(profiles::own_detail::own_in_slot(9, gc::kOwnInQ2[8])),
    profiles::lent_detail::shot_of(profiles::own_detail::own_in_slot(10, gc::kOwnInQ2[9])),
};

// One of ours: what flies is the missile of the weapon it stands for.
struct OwnShots : LentShots {
  using LentShots::LentShots;
  void throws(LentShot, const gc::LentThrow<sh::Vec3f>& t) {
    fight::launch(s, slot, kSqWeapons[weapon].shot, middle, muzzle, ax, 0, quad, weapon, 0, 0, 0,
                  &t);
  }
};

}  // namespace

void fight::own_shoot(Q2Server& s, int slot, int shots, const OwnMuzzle& at) {
  const int w = s.players[slot].hand.weapon;
  SqLentArm own;
  own.row = &kOwnShots[w];
  OwnShots host(s, slot, w, own, fight_multiplier(s, s.players[slot]));
  host.middle = at.middle;
  host.muzzle = at.muzzle;
  host.ax = at.ax;
  const Line out = shoot_line(s, at.eye, at.muzzle, 1u << slot);
  const sh::Vec3f from = LentShots::clear(out) ? at.muzzle : at.eye;
  const LagScope lag(s, slot);  // the others where he saw them
  for (int i = 0; i < shots; i++) gc::lent_shoot(host, *own.row, from, axes_of(at.ax));
}

void lent_fire(Q2Server& s, int slot, int shots) {
  Q2Player& p = s.players[slot];
  const int w = p.hand.weapon;
  const SqLentArm* own = sq_lent_arm(s.lent, w);
  if (own == nullptr || shots <= 0) return;
  const LentArm& a = *own->row;
  const SqWeaponRow& r = kSqWeapons[w];
  LentShots host(s, slot, w, *own, fight_multiplier(s, p));
  if (a.shot == LentShot::flame && host.under()) return;  // no fire under water
  if (p.silencer_shots <= 0) monster_noise(s, slot);
  p.hostile_until = s.level_time + 1;
  p.pose.shot = true;
  const sh::Vec3f origin = fight::unpack(p.move.origin);
  sh::ViewAxes ax = sh::angle_vectors(p.view_angles);
  const sh::Vec3f view_forward = ax.forward;
  const sh::Vec3f eye = origin + sh::Vec3f{0, 0, p.view_height - 8};
  if (a.shot == LentShot::rounds || a.shot == LentShot::arc)
    ax.forward = fight::helped_forward(s, slot, w, eye, ax.forward);
  const sh::Vec3f start = eye + ax.forward * r.forward + ax.right * r.right;
  ax.forward = fight::muzzle_aim(s, slot, start, ax.forward);
  if (sq_lent_heard(a) || s.level_time + 0.001 >= p.lent_roar_at) {
    if (!own->fire.empty())
      fight::sound(s, slot + 1, origin, own->fire.c_str(), p.silencer_shots > 0 ? 0.2f : 1.0f);
    p.lent_roar_at = s.level_time + static_cast<double>(kRoarEvery);
    if (host.quad > 1)
      fight::body_sound(s, slot, fight::kItemChannel, fight_multiplier_sound(host.quad));
  }
  if (p.silencer_shots > 0) p.silencer_shots--;
  stats_shot(s, slot, w, a.shot == LentShot::rounds ? shots * std::max(a.count, 1) : shots);
  if (a.shot == LentShot::rounds) {
    p.view.weapon_angles = {-1, 0, 0};
    p.view.weapon_origin = view_forward * -1.0f;
  } else if (a.shot == LentShot::grenade || a.shot == LentShot::rocket) {
    fight::weapon_kick(s, slot, w, view_forward);
  }
  host.middle = origin;
  host.muzzle = start;
  host.ax = ax;
  // A muzzle past a wall or a body fires from the eye; a missile sees to its own (`launch`).
  const sh::Vec3f from =
      LentShots::clear(fight::shoot_line(s, eye, start, 1u << slot)) ? start : eye;
  const fight::LagScope lag(s, slot);  // the others where he saw them
  for (int i = 0; i < shots; i++) gc::lent_shoot(host, a, from, fight::axes_of(ax));
}

namespace {

// A blade's cut lands: along the view as it is now.
void cut(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  const int w = p.lent_cut_with;
  p.lent_cut_at = 0;
  const SqLentArm* own = sq_lent_arm(s.lent, w);
  if (own == nullptr || !p.alive) return;
  LentShots host(s, slot, w, *own, fight_multiplier(s, p));
  const fight::LagScope lag(s, slot);  // the others where he saw them
  gc::lent_cut(host, *own->row, eye_of(p), fight::axes_of(sh::angle_vectors(p.view_angles)));
}

// The fire the players throw with weapon `w`.
void flames(Q2Server& s, const LentArm& a, int w) {
  LentFlames how;
  how.nozzle = [&](int32_t holder, sh::Vec3f& at_nozzle, sh::Vec3f& way) {
    const Q2Player& p = s.players[holder];
    if (!fight::fightable(s, holder) || under(p)) return false;
    const sh::ViewAxes ax = sh::angle_vectors(p.view_angles);
    const sh::Vec3f eye = eye_of(p);
    way = ax.forward;
    at_nozzle = eye + ax.forward * kLentNozzleAhead + ax.right * kLentNozzleBeside -
                ax.up * kLentNozzleBelow;
    if (map_trace(s, eye, {}, {}, at_nozzle, kFireStops).fraction < 1) at_nozzle = eye;
    return true;
  };
  how.harm = [&](int32_t body, int32_t by, int points) {
    points *= fight_multiplier(s, s.players[by]);
    if (body >= kLentFireMonsters)
      map_damage(s, body - kLentFireMonsters, by, points);
    else
      fight::hurt(s, body, by, {}, points, 0, false, w);
  };
  lent_flames(s, s.lent_flames, a, how);
}

}  // namespace

void lent_flames(Q2Server& s, LentFire& fire, const LentArm& arm, const LentFlames& how) {
  std::vector<FireBody> bodies;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (fight::fightable(s, i))
      bodies.push_back({i, fight::centre_of(s.players[i]), s.players[i].water_level > 1});
  if (!fire.stream.jets.empty() || !fire.scorched.empty())
    for (size_t e = 0; e < s.entities.size(); e++) {
      const Q2Entity& m = s.entities[e];
      if (m.gone || m.health <= 0 || monster_index(s, static_cast<int>(e)) < 0) continue;
      const sh::Vec3f middle = m.origin + (m.mins + m.maxs) * 0.5f;
      const bool wet = (map_contents(s, middle) & sh::kSqWater) != 0;
      bodies.push_back({kLentFireMonsters + static_cast<int>(e), middle, wet});
    }
  lent_fire_step(
      fire, arm, s.level_time,
      [&](int32_t holder, sh::Vec3f& at_nozzle, sh::Vec3f& way) {
        if (!how.nozzle(holder, at_nozzle, way)) return false;
        const int row =
            holder >= kLentFireMonsters ? map_row(holder - kLentFireMonsters) : holder + 1;
        fight::line_effect(s, "ge_flame", at_nozzle, at_nozzle + way * arm.reach, row);
        return true;
      },
      [&](int32_t, sh::Vec3f from, sh::Vec3f to, float box) {
        const gc::Q2Trace t = map_trace(s, from, {}, {}, to, kFireStops);
        sh::FlameHit hit = sh::flame_stop(from, to, t.fraction, t.normal, box);
        const bool drowned = (map_contents(s, to) & (sh::kSqWater | sh::kSqSlime)) != 0;
        hit.solid = t.start_solid || drowned;
        hit.sky = t.fraction < 1 && (t.surface_flags & fight::kSurfSky) != 0;
        return hit;
      },
      bodies,
      [&](sh::Vec3f from, const FireBody& b) {
        return map_trace(s, from, {}, {}, b.middle, kFireStops).fraction >= 1;
      },
      how.harm, [&](const FireBody& b) { fight::effect(s, "ge_burning", b.middle); });
}

void lent_arms_frame(Q2Server& s) {
  if (s.lent == nullptr) return;
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.players[i].lent_cut_at > 0 && s.level_time + 0.001 >= s.players[i].lent_cut_at) cut(s, i);
  for (int w = 0; w < kSqWeaponCount; w++)
    if (const SqLentArm* a = sq_lent_arm(s.lent, w);
        a != nullptr && a->row->shot == LentShot::flame)
      return flames(s, *a->row, w);
}

}  // namespace shooters_edge::server
