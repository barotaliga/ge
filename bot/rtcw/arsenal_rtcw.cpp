// ge:summary Return to Castle Wolfenstein's guns by the job they do: how each is aimed and scored
// ge:keywords sebot-rtcw rtcw-arsenal weapon-curve item-rows rtcw_arsenal
// ge:skill bots shooter
// ge:test tests/rtcw_sebot_test.cpp
#include "bot/rtcw/arsenal_rtcw.hpp"

#include <vector>

#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/bots/talk.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/profiles/items.hpp"

namespace shooters_edge::bots {

namespace {

namespace gc = ge::classic;
namespace sb = ge::shooterbots;
using profiles::ItemKind;
using sb::WeaponCurve;

constexpr int kKnife = 1, kPanzerfaust = 7, kVenom = 8, kFlames = 9, kJobs = 9;

constexpr RtcwBotGun kGuns[kJobs] = {
    {kKnife, "Knife", {gc::kRtcwMpWeaponKnife, gc::kRtcwMpWeaponKnife2}},
    {2, "Pistol", {gc::kRtcwMpWeaponLuger, gc::kRtcwMpWeaponColt}},
    {3, "MP40", {gc::kRtcwMpWeaponMp40, 0}},
    {4, "Thompson", {gc::kRtcwMpWeaponThompson, 0}},
    {5, "Sten", {gc::kRtcwMpWeaponSten, 0}},
    {6, "Mauser", {gc::kRtcwMpWeaponMauser, gc::kRtcwMpWeaponSniperrifle}},
    {kPanzerfaust, "Panzerfaust", {gc::kRtcwMpWeaponPanzerfaust, 0}},
    {kVenom, "Venom", {gc::kRtcwMpWeaponVenom, 0}},
    {kFlames, "Flamethrower", {gc::kRtcwMpWeaponFlamethrower, 0}},
};

// How a job's gun is played: beside kGuns, row by row.
struct Play {
  float flight = 0;  // units a second; 0: it hits at once
  float under = 0;   // aimed this much under the middle
  float width = 24, range = 1500;
  bool held = false, blasts = false;
  WeaponCurve curve = WeaponCurve::hitscan;
  ItemKind rounds = ItemKind::shells;
  float worth = 30, arms = 1;
  int trait = 0;     // whose aim it is held with (`BotWeapon::aim_slot`)
  float enough = 0;  // rounds under which it runs short
};
constexpr Play kPlays[kJobs] = {
    {.width = 32, .range = 56, .held = true, .curve = WeaponCurve::blade, .worth = 0},
    {.range = 900, .curve = WeaponCurve::pistol, .worth = 10, .arms = 1.05f, .enough = 8},
    {.held = true, .rounds = ItemKind::nails, .worth = 55, .arms = 1.6f, .trait = 1, .enough = 30},
    {.held = true,
     .rounds = ItemKind::ammo_more1,
     .worth = 55,
     .arms = 1.6f,
     .trait = 1,
     .enough = 30},
    {.held = true,
     .rounds = ItemKind::ammo_more2,
     .worth = 50,
     .arms = 1.5f,
     .trait = 1,
     .enough = 32},
    {.width = 14,
     .range = 4000,
     .curve = WeaponCurve::rail,
     .rounds = ItemKind::slugs,
     .worth = 60,
     .arms = 1.5f,
     .enough = 5},
    {.flight = 2000,
     .under = -20,
     .width = 72,
     .range = 2000,
     .held = true,
     .blasts = true,
     .curve = WeaponCurve::big_blast,
     .rounds = ItemKind::rockets,
     .worth = 80,
     .arms = 1.8f,
     .trait = 3,
     .enough = 1},
    {.width = 32,
     .range = 1200,
     .held = true,
     .rounds = ItemKind::cells,
     .worth = 90,
     .arms = 2,
     .trait = 1,
     .enough = 60},
    {.width = 40,
     .range = 450,
     .held = true,
     .curve = WeaponCurve::beam,
     .rounds = ItemKind::grenades,
     .worth = 60,
     .arms = 1.7f,
     .trait = 4,
     .enough = 30},
};

constexpr int32_t bit_of(int number) { return int32_t{1} << number; }
constexpr int pile_of(int number) { return number - 1; }  // its rounds' place in `Stats::ammo`

int pile_filled(ItemKind kind) {
  for (int n = 2; n <= kJobs; ++n)
    if (kPlays[n - 1].rounds == kind) return pile_of(n);
  return -1;
}

void take_numbers(const ge::shooter::PlayerNumbers& n, sb::Stats& st) {
  st.items = n.carried;
  st.weapon = n.held;
  for (int k = 0; k < kJobs; ++k) st.ammo[k] = n.stock[k];
}

// The map's things a bot fetches. A match's maps hold little: what lies there fell from the dead or
// was handed out, and the snapshots show that.
std::vector<profiles::ItemRow> things() {
  constexpr float kBack_s = 30;
  std::vector<profiles::ItemRow> rows;
  for (const gc::RtcwSpItem& item : gc::rtcw_mp_items()) {
    if (item.class_name.empty()) continue;
    profiles::ItemRow row{.class_name = item.class_name,
                          .amount = float(item.quantity),
                          .respawn_s = kBack_s,
                          .name = item.pickup_name};
    if (item.kind == gc::kRtcwItemHealth) {
      row.kind = ItemKind::health;
    } else if (item.kind == gc::kRtcwItemArmor) {
      row.kind = ItemKind::armor1;
    } else if (const int job =
                   rtcw_job_of(item.kind == gc::kRtcwItemAmmo ? item.ammo_of : item.tag);
               job > kKnife &&
               (item.kind == gc::kRtcwItemAmmo || item.kind == gc::kRtcwItemWeapon)) {
      const bool gun = item.kind == gc::kRtcwItemWeapon;
      row.kind = gun ? ItemKind::weapon : kPlays[job - 1].rounds;
      if (gun) row.weapon = bit_of(job);
    } else {
      continue;
    }
    rows.push_back(row);
  }
  return rows;
}

struct Arms {
  std::vector<sb::BotWeapon> guns;
  std::vector<profiles::ItemRow> rows = things();
  profiles::ItemTables tables{rows, {}, {}, {}};
  sb::BotArsenal all;

  Arms() {
    for (const RtcwBotGun& g : kGuns) {
      const Play& p = kPlays[g.number - 1];
      const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(g.ids[0]);
      const bool blade = g.number == kKnife;
      guns.push_back(make_weapon_row(
          bit_of(g.number), g.number, g.name, blade ? -1 : pile_of(g.number),
          blade ? 0.f : float(row.uses), p.flight, p.under, p.width, p.range,
          float(row.next_shot_ms) / 1000, p.held, p.blasts, p.curve, p.worth, p.arms));
      guns.back().aim_slot = p.trait;
      all.short_of[pile_of(g.number)] = p.enough;
      all.ammo_max[pile_of(g.number)] = blade ? 0.f : float(row.ammo_most);
    }
    all.weapons = guns;
    all.ammo_count = kJobs;
    all.item_ammo = &pile_filled;
    all.beam = bit_of(kFlames);
    all.heavy = bit_of(kVenom);
    all.tables = &tables;
    all.heard = &profiles::kQ1Tables;
    all.fire_sounds = built_fire_sounds();
    all.read = &take_numbers;
    all.monster = [](std::string_view) { return 0; };
    all.maps = &built_map_book();
    all.talk = &team_words();
  }
  Arms(const Arms&) = delete;  // `all` points into it
  Arms& operator=(const Arms&) = delete;
};

}  // namespace

std::span<const RtcwBotGun> rtcw_bot_guns() { return kGuns; }

bool rtcw_bot_has(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return weapon > 0 && weapon < gc::kRtcwMaxWeapons &&
         (uint32_t(ps.weapons[weapon / 32]) >> (weapon % 32) & 1) != 0;
}

int32_t rtcw_bot_rounds(const gc::RtcwPlayerState& ps, int32_t weapon, int32_t charge_ms) {
  const bool charging =
      weapon == gc::kRtcwMpWeaponPanzerfaust && ps.command_time - ps.class_weapon_time < charge_ms;
  if (charging || !rtcw_bot_has(ps, weapon)) return 0;
  const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(weapon);
  return ps.ammo[row.ammo_of] + ps.ammo_clip[row.clip_of];
}

int32_t rtcw_gun_for(const gc::RtcwPlayerState& ps, int number) {
  if (number < 1 || number > kJobs) return 0;
  for (const int32_t id : kGuns[number - 1].ids)
    if (rtcw_bot_has(ps, id)) return id;
  return 0;
}

int rtcw_job_of(int32_t weapon) {
  for (const RtcwBotGun& g : kGuns)
    if (weapon > 0 && (weapon == g.ids[0] || weapon == g.ids[1])) return g.number;
  return 0;
}

const sb::BotArsenal& rtcw_arsenal() {
  static const Arms arms;
  return arms.all;
}

}  // namespace shooters_edge::bots
