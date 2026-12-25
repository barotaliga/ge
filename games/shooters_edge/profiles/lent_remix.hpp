// ANOTHER GAME'S THINGS FROM ITS OWN MODULE IN A CLASSIC GAME'S SLOTS (classic remix's `cr_items`):
// the arsenal a game's rules wear when the other game hands its numbers over at run time
// (classic/lent_things.hpp) and has no row in the tables of profiles/remix_arsenal.hpp.
//
// - **The places** (`LentPlaces`): which of the lent things each of the played game's slots takes,
//   by the lender's own words, and which of the played game's four ammunitions it spends. A name
//   the module does not lend leaves the played game's own thing in that place.
// - **The numbers are the lender's**: its rows are fired as they stand (`arsenal_by_row`, the code
//   that reads a weapon's whole shot from its row), as our own weapons are (own_remix.hpp).
// - **One ammunition, one limit**: weapons that spend the same ammunition of the played game carry
//   up to the limit of the lent box that stands for it.
//
// ge:summary A game's lent weapons, armour, ammunition and health in a classic game's slots
// ge:keywords lent-remix lent_remix lent-places cr_items rtcw classic-remix slot-mapping
// ge:keywords arc-slot tesla flamethrower lightning-gun-slot arsenal_by_row
// ge:skill shooter classic
// ge:test tests/shooters_edge_lent_remix_test.cpp
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/lent_things.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"

namespace shooters_edge::profiles {

struct LentPlaces {
  struct Slot {
    std::string_view arm;    // a `LentArm`'s name
    Ammo spends;             // the played game's ammunition it spends
    bool lies = true;        // whether the played game has it lying on its maps
    std::string_view own{};  // the played game's own view model, held when nothing is lent
  };
  std::string_view played, items;          // content profile ids
  std::array<Slot, 8> slots;               // by slot, 1 first
  std::array<std::string_view, 4> ammo;    // the box each of the four ammunitions becomes
  std::array<std::string_view, 3> armour;  // weakest first
  std::array<std::string_view, 3> health;  // the small, the plain, the mega
};

// What Return to Castle Wolfenstein lends for the lightning gun of Quake and Quake III Arena and
// for Quake II's hyperblaster: its arc of lightning. Its "flamethrower" fits the places as well
// (cells, a stream of fire): this word is the whole choice, for every game.
inline constexpr std::string_view kArcSlotTakes = "tesla";

#if SE_BUILT_Q1
// Return to Castle Wolfenstein's in Quake's slots. The weapons that share an ammunition of Quake's
// share one of their own too: the pistol and the submachine gun fire 9 mm rounds (the shells), the
// automatic rifle and the minigun 7.92 mm (the nails); the hand grenade and the rocket are each
// thrown by a rocket's worth, and the arc runs on cells.
inline constexpr LentPlaces kQ1TakesRtcw{
    "q1",
    "rtcw",
    {{{"knife", Ammo::none, false, ge::classic::kQ1ArmViews[0]},
      {"luger", Ammo::shells, false, ge::classic::kQ1ArmViews[1]},
      {"mp40", Ammo::shells, true, ge::classic::kQ1ArmViews[2]},
      {"fg42", Ammo::nails, true, ge::classic::kQ1ArmViews[3]},
      {"venom", Ammo::nails, true, ge::classic::kQ1ArmViews[4]},
      {"grenade", Ammo::rockets, true, ge::classic::kQ1ArmViews[5]},
      {"panzerfaust", Ammo::rockets, true, ge::classic::kQ1ArmViews[6]},
      {kArcSlotTakes, Ammo::cells, true, ge::classic::kQ1ArmViews[7]}}},
    {"9mm", "7.92mm", "grenades", "cells"},
    {"helmet", "flak_jacket", "flak_jacket"},
    {"health_small", "health_medium", "health_large"}};
#endif

// The places `played` has for `items`'s lent things, or null.
constexpr const LentPlaces* lent_places([[maybe_unused]] std::string_view played,
                                        [[maybe_unused]] std::string_view items) {
#if SE_BUILT_Q1
  if (played == kQ1TakesRtcw.played && items == kQ1TakesRtcw.items) return &kQ1TakesRtcw;
#endif
  return nullptr;
}

// An arsenal made from lent rows, and the rows it is made of (`row`'s spans read them, so it stays
// where it was made).
struct LentRemix {
  std::vector<WeaponRow> weapons;
  std::vector<ArmourRow> armour;
  std::vector<ItemLook> looks;
  std::array<std::string_view, 8> held;
  RemixArsenal row;
  LentRemix() = default;
  LentRemix(const LentRemix&) = delete;
  LentRemix& operator=(const LentRemix&) = delete;
};

namespace lent_detail {

constexpr std::string_view named(std::string_view file) {
  return file.empty() ? std::string_view("-") : file;
}

constexpr Fire fire_of(ge::classic::LentShot s) {
  switch (s) {
    case ge::classic::LentShot::blade:
      return Fire::melee;
    case ge::classic::LentShot::rounds:
      return Fire::pellets;
    case ge::classic::LentShot::grenade:
      return Fire::grenade;
    case ge::classic::LentShot::rocket:
      return Fire::rocket;
    case ge::classic::LentShot::arc:
      return Fire::beam;
    case ge::classic::LentShot::flame:
      return Fire::flame;
  }
  return Fire::melee;
}

constexpr WeaponRow weapon(int32_t slot, const LentPlaces::Slot& place,
                           const ge::classic::LentArm& a, int32_t most, int32_t lift,
                           std::string_view lender) {
  const bool lies = place.lies && !a.lies.empty();
  return {.slot = slot,
          .fire = fire_of(a.shot),
          .ammo = place.spends,
          .cost = a.cost,
          .refire = a.refire_s,
          .count = a.count,
          .damage = a.damage,
          .spread = a.spread,
          .reach = a.speed > 0 ? a.speed : a.reach,
          .life = a.life_s,
          .splash = a.splash,
          .view = a.held,
          .fire_sound = named(a.fire_sound),
          .missile = named(a.missile),
          .land_sound = named(a.land_sound),
          .blast_sound = named(a.blast_sound),
          .pickup = lies ? a.lies : std::string_view("-"),
          .pickup_ammo = lies ? a.holds : 0,
          .ammo_most = place.spends == Ammo::none ? 0 : most,
          .lift = lift,
          .told = a.told,
          .told_by = lender,
          .rise = a.rise};
}

// The row back as the shared shots read it (classic/lent_shots.hpp): the numbers, no names.
constexpr ge::classic::LentArm shot_of(const WeaponRow& r) {
  using ge::classic::LentShot;
  const bool flies = r.fire == Fire::grenade || r.fire == Fire::rocket;
  ge::classic::LentArm a;
  a.shot = r.fire == Fire::pellets   ? LentShot::rounds
           : r.fire == Fire::grenade ? LentShot::grenade
           : r.fire == Fire::rocket  ? LentShot::rocket
           : r.fire == Fire::beam    ? LentShot::arc
           : r.fire == Fire::flame   ? LentShot::flame
                                     : LentShot::blade;
  a.told = r.told;
  a.cost = r.cost;
  a.refire_s = r.refire;
  a.count = r.count;
  a.damage = r.damage;
  a.spread = r.spread;
  (flies ? a.speed : a.reach) = r.reach;
  a.rise = r.rise;
  a.life_s = r.life;
  a.splash = r.splash;
  return a;
}

}  // namespace lent_detail

// `lent` in the places `at` gives it.
inline std::unique_ptr<LentRemix> lent_remix(const LentPlaces& at,
                                             const ge::classic::LentThings& lent) {
  constexpr std::string_view kAmmoSettings[] = {"arsenal_ammo1", "arsenal_ammo2", "arsenal_ammo3",
                                                "arsenal_ammo4"};
  constexpr std::string_view kHealthSettings[] = {"arsenal_health1", "arsenal_health2",
                                                  "arsenal_health3"};
  auto out = std::make_unique<LentRemix>();
  std::array<int32_t, 4> most{};
  for (size_t k = 0; k < at.ammo.size(); ++k) {
    const ge::classic::LentAmmo* box = ge::classic::lent_named(lent.ammo, at.ammo[k]);
    if (box == nullptr) continue;
    most[k] = box->most;
    out->looks.push_back(
        {kAmmoSettings[k], box->model, lent_detail::named(lent.ammo_sound), lent.lift, box->box});
  }
  for (size_t k = 0; k < at.slots.size(); ++k) {
    const LentPlaces::Slot& place = at.slots[k];
    const ge::classic::LentArm* arm = ge::classic::lent_named(lent.arms, place.arm);
    out->held[k] = arm != nullptr ? arm->held : place.own;
    if (arm == nullptr) continue;
    const int32_t carried =
        place.spends == Ammo::none ? 0 : most[static_cast<size_t>(place.spends) - 1];
    out->weapons.push_back(lent_detail::weapon(static_cast<int32_t>(k) + 1, place, *arm, carried,
                                               lent.lift, at.items));
  }
  for (size_t k = 0; k < at.armour.size(); ++k)
    if (const ge::classic::LentArmour* a = ge::classic::lent_named(lent.armour, at.armour[k]))
      out->armour.push_back({static_cast<int32_t>(k) + 1, a->takes, a->points, 0, a->model,
                             lent_detail::named(a->sound), -a->most, lent.lift});
  for (size_t k = 0; k < at.health.size(); ++k)
    if (const ge::classic::LentHealth* h = ge::classic::lent_named(lent.health, at.health[k]))
      out->looks.push_back({kHealthSettings[k], h->model, lent_detail::named(h->sound), lent.lift,
                            h->points, h->limit});
  out->row = {.played = at.played,
              .items = at.items,
              .arsenal = {out->weapons, out->armour, out->looks, lent.weapon_sound},
              .held = out->held,
              .by_row = true};
  return out;
}

}  // namespace shooters_edge::profiles
