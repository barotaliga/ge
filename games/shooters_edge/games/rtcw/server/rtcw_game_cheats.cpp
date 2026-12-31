// Return to Castle Wolfenstein's cheats, single player (rtcw_game_cheats.hpp).
//
// ge:summary Return to Castle Wolfenstein's cheats on the server: marks, flight, things given
// ge:keywords rtcw cheat god notarget noclip nofatigue give kill where setviewpos entitycount
// ge:skill shooter
// ge:test tests/rtcw_game_cheats_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_cheats.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>

#include "gen3/oob.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_pickup.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_pickup.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bodies.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_round.hpp"

namespace shooters_edge::server {

namespace {

using ge::gen3::same_word;

void tell(RtcwGameRules& r, int32_t slot, std::string_view line) {
  r.out.push_back({slot, "print \"" + std::string(line) + "\n\""});
}

void flip(RtcwGameRules& r, int32_t slot, bool& mark, std::string_view name) {
  mark = !mark;
  tell(r, slot, std::string(name) + (mark ? " ON" : " OFF"));
}

int32_t number_of(const std::vector<std::string_view>& words) {
  int32_t n = 0;
  if (words.size() > 2) std::from_chars(words[2].data(), words[2].data() + words[2].size(), n);
  return n;
}

void give_rounds(gc::RtcwPlayerState& ps, int32_t count) {
  for (int32_t w = gc::kRtcwWeaponNone + 1; w < gc::kRtcwWeaponMonsterAttack1; ++w)
    gc::rtcw_sp_add_rounds(ps, w, count, true);
}

void give_held(gc::RtcwPlayerState& ps) {
  constexpr int32_t kOfEach = 10;
  for (int32_t h = gc::kRtcwHoldWine; h <= gc::kRtcwHoldBook3; ++h) {
    ps.holdable[h] = kOfEach;
    ps.stats[gc::kRtcwStatHoldable] |= 1 << h;
  }
}

// The same out of another game, as it lies in this one's place: whether `row` stands for one.
bool give_worn(RtcwGameRules& r, int32_t slot, int32_t row) {
  const gc::RtcwWorn* worn = gc::rtcw_worn(r.set.wear, r.set.release);
  if (gc::rtcw_worn_item(worn, row) == nullptr) return false;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  if (gc::rtcw_worn_take({.worn = worn, .row = row, .now = r.game.level_time}, ps, r.dice))
    gc::rtcw_add_event(ps, kRtcwSpEventPickup, row);
  return true;
}

// An item by its name on the screen, taken as if it lay underfoot.
void give_item(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words) {
  std::string name;
  for (size_t i = 1; i < words.size(); ++i) name += (i > 1 ? " " : "") + std::string(words[i]);
  const int32_t row = gc::rtcw_sp_find_item_by_pickup(name);
  if (row == 0 || give_worn(r, slot, row)) return;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const gc::RtcwOffer offer{
      .item = &gc::rtcw_sp_items()[size_t(row)], .skill = r.game.skill, .now = r.game.level_time};
  if (!gc::rtcw_sp_wants(offer, ps)) return;
  gc::rtcw_sp_take(offer, ps, r.dice);
  gc::rtcw_add_event(ps, kRtcwSpEventPickup, row);
}

// `count` rounds for `weapon` in a match, its clip filled first. All there are to be had, asked
// for, go past what a player can carry.
void give_match_rounds(gc::RtcwPlayerState& ps, int32_t weapon, int32_t count) {
  constexpr int32_t kNoEnd = 999;
  const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(weapon);
  int32_t& clip = ps.ammo_clip[row.clip_of];
  const int32_t loaded = std::clamp(row.clip_most - clip, 0, count);
  clip += loaded;
  gc::RtcwSpItem box;
  box.kind = gc::kRtcwItemAmmo;
  box.tag = weapon;
  if (count > loaded) gc::rtcw_mp_take({.item = &box, .count = count - loaded}, ps);
  if (count >= kNoEnd) ps.ammo[row.ammo_of] = count;
}

void give_match_item(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words) {
  std::string name(words[1]);
  for (size_t i = 2; i < words.size(); ++i) name.append(" ").append(words[i]);
  const std::span<const gc::RtcwSpItem> rows = gc::rtcw_mp_items();
  const auto row = std::ranges::find_if(rows.subspan(1), [&](const gc::RtcwSpItem& item) {
    return same_word(item.pickup_name, name);
  });
  if (row == rows.end() || row->kind == gc::kRtcwItemTeam) return;
  if (give_worn(r, slot, int32_t(row - rows.begin()))) return;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const gc::RtcwMpOffer offer{.item = &*row, .skill = r.game.skill, .now = r.game.level_time};
  if (!gc::rtcw_mp_wants(offer, ps)) return;
  gc::rtcw_mp_take(offer, ps);
  gc::rtcw_add_event(ps, kRtcwSpEventPickup, int32_t(row - rows.begin()));
}

void give_in_match(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words) {
  static constexpr int32_t kArms[] = {
      gc::kRtcwMpWeaponKnife,        gc::kRtcwMpWeaponLuger,
      gc::kRtcwMpWeaponColt,         gc::kRtcwMpWeaponMp40,
      gc::kRtcwMpWeaponThompson,     gc::kRtcwMpWeaponSten,
      gc::kRtcwMpWeaponMauser,       gc::kRtcwMpWeaponSniperrifle,
      gc::kRtcwMpWeaponPanzerfaust,  gc::kRtcwMpWeaponVenom,
      gc::kRtcwMpWeaponFlamethrower, gc::kRtcwMpWeaponGrenadeLauncher,
      gc::kRtcwMpWeaponDynamite,     gc::kRtcwMpWeaponGrenadePineapple,
      gc::kRtcwMpWeaponSmokeGrenade, gc::kRtcwMpWeaponMedkit,
      gc::kRtcwMpWeaponPliers,       gc::kRtcwMpWeaponMedicSyringe,
      gc::kRtcwMpWeaponAmmo,         gc::kRtcwMpWeaponArty,
      gc::kRtcwMpWeaponSmoketrail};
  constexpr int32_t kPlenty = 9999;
  if (words.size() < 2) return;
  const bool all = same_word(words[1], "all");
  const int32_t count = all ? 0 : number_of(words);
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const auto each_arm = [&](int32_t rounds) {
    for (const int32_t arm : kArms) give_match_rounds(ps, arm, rounds);
  };
  const std::pair<std::string_view, std::function<void()>> gifts[] = {
      {"health",
       [&] {
         int32_t& health = ps.stats[gc::kRtcwStatHealth];
         health = count != 0 ? health + count : ps.stats[gc::kRtcwStatMaxHealth];
       }},
      {"weapons",
       [&] {
         for (const int32_t arm : kArms) ps.weapons[arm / 32] |= int32_t(1U << (arm % 32));
       }},
      {"holdable", [&] { give_held(ps); }},
      {"ammo",
       [&] {
         if (count == 0) each_arm(kPlenty);
         if (count != 0 && ps.weapon != 0) give_match_rounds(ps, ps.weapon, count);
       }},
      {"armor", [] {}},
      {"keys", [&] { ps.stats[gc::kRtcwStatKeys] = (1 << gc::kRtcwKeyCount) - 2; }},
  };
  bool known = same_word(words[1], "allammo") && count != 0;
  if (known) each_arm(count);
  for (const auto& [name, gift] : gifts) {
    if (!all && !same_word(words[1], name)) continue;
    gift();
    known = true;
  }
  if (!known) give_match_item(r, slot, words);
}

void give(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words) {
  constexpr int32_t kPlenty = 999, kFullArmour = 100;
  if (words.size() < 2) return;
  const std::string_view what = words[1];
  const bool all = same_word(what, "all");
  const auto wants = [&](std::string_view name) { return all || same_word(what, name); };
  const int32_t count = all ? 0 : number_of(words);
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  bool known = false;
  if (wants("health")) {
    int32_t& health = ps.stats[gc::kRtcwStatHealth];
    health = count != 0 ? health + count : ps.stats[gc::kRtcwStatMaxHealth];
    known = true;
  }
  if (wants("weapons")) {
    ps.weapons[0] |= (1 << (gc::kRtcwWeaponDynamite + 1)) - 1;
    known = true;
  }
  if (wants("holdable")) {
    give_held(ps);
    known = true;
  }
  if (wants("ammo")) {
    if (count == 0) give_rounds(ps, kPlenty);
    if (count != 0 && ps.weapon != 0) gc::rtcw_sp_add_rounds(ps, ps.weapon, count, true);
    known = true;
  }
  if (same_word(what, "allammo") && count != 0) {
    give_rounds(ps, count);
    known = true;
  }
  if (wants("armor")) {
    int32_t& armour = ps.stats[gc::kRtcwStatArmor];
    armour = count != 0 ? armour + count : kFullArmour;
    known = true;
  }
  if (wants("keys")) {
    ps.stats[gc::kRtcwStatKeys] = (1 << gc::kRtcwKeyCount) - 2;
    known = true;
  }
  if (!known) give_item(r, slot, words);
}

// Stood at the place and turned the way its words say; whoever is in the way there dies.
void move_to(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words) {
  constexpr size_t kMost = 16;
  constexpr int32_t kAll = 100000, kJumped = 0x4;
  if (words.size() != 5) return tell(r, slot, "usage: setviewpos x y z yaw");
  const auto number = [&](size_t n) { return ge::gen3::read_float(words[n]); };
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  RtcwEnt& e = r.game.ents[size_t(slot)];
  e.r.origin = {number(1), number(2), number(3) + 1};
  ps.origin[0] = e.r.origin.x;
  ps.origin[1] = e.r.origin.y;
  ps.origin[2] = e.r.origin.z;
  ps.entity_flags ^= kJumped;
  rtcw_turn_view(r, slot, {0, number(4), 0});
  std::array<int32_t, kMost> met{};
  const int count =
      ge::gen3::space_entities_in_box(r.space, r.game.ents.data(), e.r.origin + e.r.mins,
                                      e.r.origin + e.r.maxs, met.data(), int(kMost));
  for (const int32_t other : std::span(met).first(size_t(count)))
    if (other != slot && rtcw_is_body(r, other))
      rtcw_harm(r, {.target = other,
                    .attacker = slot,
                    .at = e.r.origin,
                    .damage = kAll,
                    .cause = gc::kRtcwDeathTelefrag});
  rtcw_show_player(r, slot, true);
}

// How many things the level has, and of the player's enemies how many are down.
void count_things(RtcwGameRules& r) {
  struct Side {
    int32_t down = 0, all = 0;
    std::string text() const { return std::to_string(down) + "/" + std::to_string(all); }
  };
  Side nazis, monsters;
  for (const RtcwCampaignCast& c : r.campaign.casts) {
    const auto team = gc::RtcwCastTeam(c.setup.team);
    if (c.slot < 0 || team == gc::RtcwCastTeam::kAllies) continue;
    Side& side = team == gc::RtcwCastTeam::kNazi ? nazis : monsters;
    ++side.all;
    if (r.game.clients[size_t(c.slot)].stats[gc::kRtcwStatHealth] <= 0) ++side.down;
  }
  const Side all{.down = nazis.down + monsters.down, .all = nazis.all + monsters.all};
  r.console.push_back("entities: " + std::to_string(r.entity_count));
  r.console.push_back("down: " + all.text() + ", Nazis " + nazis.text() + ", monsters " +
                      monsters.text());
}

}  // namespace

bool rtcw_cheat_typed(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words) {
  if (words.empty() || (!r.game.single() && rtcw_match_at_end(r))) return false;
  const std::string_view what = words[0];
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  RtcwMarks& marks = r.campaign.marks[size_t(slot)];
  const bool lives = ps.stats[gc::kRtcwStatHealth] > 0;
  if (r.game.single() && same_word(what, "kill")) {
    marks.unharmed = false;
    if (lives) rtcw_kill(r, slot, gc::kRtcwDeathSuicide);
    return true;
  }
  if (same_word(what, "where")) {
    const sh::Vec3f& at = r.game.ents[size_t(slot)].r.origin;
    std::array<char, 64> line{};
    std::snprintf(line.data(), line.size(), "(%d %d %d)", int(at.x), int(at.y), int(at.z));
    tell(r, slot, line.data());
    return true;
  }
  const bool pictures = !r.game.single() && same_word(what, "levelshot");
  const bool places = same_word(what, "setviewpos");
  if (places && r.set.cheats) {
    move_to(r, slot, words);
    return true;
  }
  if (same_word(what, "entitycount")) {
    if (r.set.cheats) count_things(r);
    return true;
  }
  const bool cheat =
      places || pictures ||
      std::ranges::any_of(
          std::initializer_list<std::string_view>{"god", "notarget", "noclip", "nofatigue", "give"},
          [&](std::string_view name) { return same_word(what, name); });
  if (!cheat) return false;
  if (!r.set.cheats || !lives) {
    tell(r, slot,
         r.set.cheats ? "You must be alive to use this command."
                      : "Cheats are not enabled on this server.");
    return true;
  }
  if (same_word(what, "god")) flip(r, slot, marks.unharmed, "godmode");
  if (same_word(what, "notarget")) flip(r, slot, marks.not_target, "notarget");
  if (same_word(what, "nofatigue")) flip(r, slot, r.seats[size_t(slot)].tireless, "nofatigue");
  if (same_word(what, "noclip")) {
    bool flies = ps.move_type == gc::kRtcwMoveNoclip;
    flip(r, slot, flies, "noclip");
    ps.move_type = flies ? gc::kRtcwMoveNoclip : gc::kRtcwMoveNormal;
  }
  if (same_word(what, "give")) (r.game.single() ? give : give_in_match)(r, slot, words);
  if (pictures) tell(r, slot, "Must be in g_gametype 0 for levelshot");
  return true;
}

}  // namespace shooters_edge::server
