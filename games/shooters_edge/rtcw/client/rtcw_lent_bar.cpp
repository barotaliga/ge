// This game's status bar under another game's rules (rtcw_lent_bar.hpp).
//
// ge:summary A classic status made this game's player state, its moments found, its extras placed
// ge:keywords rtcw classic-remix cr_items rtcw_lent_bar lent-bar rtcw_lent_weapon rtcw_lent_name
// ge:skill ui classic
// ge:test tests/rtcw_lent_bar_test.cpp
#include "shooters_edge/rtcw/client/rtcw_lent_bar.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "shooters_edge/rtcw/client/rtcw_select.hpp"
#include "shooters_edge/rtcw/defs/rtcw_player_entity.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;

namespace {

// A model by its name alone: the tables and the packs give one file two endings.
std::string_view stem(std::string_view file) { return file.substr(0, file.rfind('.')); }

bool shows(const gc::RtcwSpItem& item, std::string_view model) {
  return std::ranges::any_of(
      item.models, [&](std::string_view m) { return !m.empty() && stem(m) == stem(model); });
}

template <class Wanted>
const gc::RtcwSpItem* item_shown_as(std::string_view model, const Wanted& wanted) {
  if (model.empty()) return nullptr;
  const auto items = gc::rtcw_sp_items();
  const auto at = std::ranges::find_if(
      items, [&](const gc::RtcwSpItem& item) { return wanted(item) && shows(item, model); });
  return at == items.end() ? nullptr : &*at;
}

}  // namespace

int32_t rtcw_lent_weapon(std::string_view model) {
  const gc::RtcwSpItem* item = item_shown_as(
      model, [](const gc::RtcwSpItem& row) { return row.kind == gc::kRtcwItemWeapon; });
  return item != nullptr ? item->tag : 0;
}

std::string_view rtcw_lent_name(std::string_view model) {
  const gc::RtcwSpItem* item =
      item_shown_as(model, [](const gc::RtcwSpItem& row) { return !row.pickup_name.empty(); });
  return item != nullptr ? item->pickup_name : std::string_view{};
}

RtcwLentLying rtcw_lent_lying(std::string_view model) {
  const gc::RtcwSpItem* item = item_shown_as(
      model, [](const gc::RtcwSpItem& row) { return row.kind == gc::kRtcwItemWeapon; });
  if (item == nullptr) return {};
  const bool held = stem(item->models[0]) == stem(model);
  return {.stand = std::string(stem(item->models[0])) + "_stand.md3",
          .size = 1.5F,
          .roll = held ? 90.0F : 0.0F};
}

void RtcwLentBar::step(const hud::Status& st, std::span<const std::string_view> held,
                       std::string_view centre, double t) {
  const auto now = 1 + static_cast<int32_t>(std::lround(t * 1000));  // 0 is "never" to the HUD
  if (now < time) *this = {};                                        // another level's clock
  time = now;
  const int32_t before = player.weapon;
  player.stats[gc::kRtcwStatHealth] = st.dead ? std::min(st.health, 0) : st.health;
  player.stats[gc::kRtcwStatArmor] = st.armour;
  player.weapon = gc::kRtcwWeaponNone;
  std::ranges::fill(player.weapons, 0);
  std::ranges::fill(player.ammo, 0);
  worn = {};
  constexpr int32_t kBits = 32;
  for (size_t slot = 0; slot < held.size(); ++slot) {  // in hud::Weapon's order
    const auto gun = static_cast<hud::Weapon>(slot);
    const int32_t weapon = rtcw_lent_weapon(held[slot]);
    if (weapon <= 0 || !st.has(gun)) continue;
    const int32_t rounds = hud::ammo_of(gun) == hud::Ammo::none ? -1 : st.ammo_for(gun);
    player.weapons[weapon / kBits] |= 1 << weapon % kBits;
    player.ammo[gc::rtcw_sp_ammo_slot(weapon)] = std::max(rounds, 0);
    // The count takes its colour from how full a clip of that many would be.
    player.ammo_clip[gc::rtcw_sp_clip_slot(weapon)] = std::max(rounds, 0);
    if (gun != st.weapon) continue;
    player.weapon = weapon;
    worn.rounds = rounds;
  }
  hud::rtcw_hud_watch(player, time, memory);
  memory.chosen = player.weapon;
  if (player.weapon != before && begun_) memory.bar_since = time;
  RtcwSelect select;
  select.chosen = player.weapon;
  select.chosen_at = memory.bar_since;
  memory.bar = rtcw_weapon_bar(select, player);
  if (st.picked_at_s != picked_) {
    picked_ = st.picked_at_s;
    if (const std::string_view name = rtcw_lent_name(st.picked_model); begun_ && !name.empty()) {
      memory.taken = name;
      memory.taken_since = time;
    }
  }
  if (centre != memory.centre) {
    constexpr float kLine = 144;
    memory.centre = centre;
    memory.centre_since = time;
    memory.centre_y = kLine;
  }
  begun_ = true;
}

void rtcw_lent_extras(const hud::Status& st, const hud::HudArt& pictures, bool match,
                      ge::gen3::PictureBook& book, hud::RtcwHudOps& ops) {
  constexpr float kRight = 640, kSide = 24, kRune = 12, kGap = 4, kLetter = 10;
  float top = 60;
  const auto letters = [&](const std::string& text, float right, float y) {
    hud::RtcwHudOp& op = ops.emplace_back();
    op.kind = hud::RtcwHudOp::Kind::letters;
    op.side = hud::RtcwHudOp::Side::right;
    op.at = {right - kLetter * static_cast<float>(text.size()), y, kLetter, kLetter};
    op.tint = {1, 1, 1, 1};
    op.text = text;
  };
  const auto show = [&](const std::string& name, const ge::ui::Image& image, float side) {
    if (image.empty()) return false;
    if (!book.pictures.contains(name)) book.pictures[name].image = image;
    hud::RtcwHudOp& op = ops.emplace_back();
    op.side = hud::RtcwHudOp::Side::right;
    op.at = {kRight - side - kGap, top, side, side};
    op.tint = {1, 1, 1, 1};
    op.name = name;
    top += side + kGap;
    return true;
  };
  if (match) {
    letters(std::to_string(st.frags), kRight - kGap, top);
    top += kLetter + kGap;
  }
  for (size_t p = 0; p < st.power_s.size(); ++p) {
    if (st.power_s[p] <= 0) continue;
    const float y = top + (kSide - kLetter) / 2;
    if (show("lent-bar/power" + std::to_string(p), pictures.power[p], kSide))
      letters(std::to_string(static_cast<int>(std::ceil(st.power_s[p]))), kRight - kSide - 2 * kGap,
              y);
  }
  if (st.key_silver) show("lent-bar/key-silver", pictures.key[0], kSide);
  if (st.key_gold) show("lent-bar/key-gold", pictures.key[1], kSide);
  for (size_t k = 0; k < pictures.rune.size(); ++k)
    if ((st.runes >> k & 1) != 0)
      show("lent-bar/rune" + std::to_string(k), pictures.rune[k], kRune);
}

}  // namespace shooters_edge::client
