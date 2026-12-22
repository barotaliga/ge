// Return to Castle Wolfenstein's cheats, single player (rtcw_game_cheats.hpp).
//
// ge:summary Return to Castle Wolfenstein's cheats on the server: marks, flight, things given
// ge:keywords rtcw cheat god notarget noclip nofatigue give kill
// ge:skill shooter
// ge:test tests/rtcw_game_cheats_test.cpp
#include "shooters_edge/rtcw/server/rtcw_game_cheats.hpp"

#include <algorithm>
#include <charconv>
#include <initializer_list>
#include <string>

#include "gen3/oob.hpp"
#include "shooters_edge/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_pickup.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_rules.hpp"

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

// An item by its name on the screen, taken as if it lay underfoot.
void give_item(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words) {
  std::string name;
  for (size_t i = 1; i < words.size(); ++i) name += (i > 1 ? " " : "") + std::string(words[i]);
  const int32_t row = gc::rtcw_sp_find_item_by_pickup(name);
  if (row == 0) return;
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  const gc::RtcwOffer offer{
      .item = &gc::rtcw_sp_items()[size_t(row)], .skill = r.game.skill, .now = r.game.level_time};
  if (!gc::rtcw_sp_wants(offer, ps)) return;
  gc::rtcw_sp_take(offer, ps, r.dice);
  gc::rtcw_add_event(ps, kRtcwSpEventPickup, row);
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

}  // namespace

bool rtcw_cheat_typed(RtcwGameRules& r, int32_t slot, const std::vector<std::string_view>& words) {
  if (words.empty() || !r.game.single()) return false;
  const std::string_view what = words[0];
  gc::RtcwPlayerState& ps = r.game.clients[size_t(slot)];
  RtcwMarks& marks = r.campaign.marks[size_t(slot)];
  const bool lives = ps.stats[gc::kRtcwStatHealth] > 0;
  if (same_word(what, "kill")) {
    marks.unharmed = false;
    if (lives) rtcw_kill(r, slot, gc::kRtcwDeathSuicide);
    return true;
  }
  const bool cheat = std::ranges::any_of(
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
  if (same_word(what, "give")) give(r, slot, words);
  return true;
}

}  // namespace shooters_edge::server
