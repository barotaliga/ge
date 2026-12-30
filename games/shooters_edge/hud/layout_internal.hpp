// What the HUD's files share and nothing else reads: the elements' ids in table order, a table
// row, the strip shapes and the words and sizes the table and the fill both use (layout.cpp,
// layout_table.cpp, layout_fill.cpp).
//
// ge:summary The HUD's element ids, table row and shared words and sizes, for its table and its
// ge:summary fill
// ge:keywords hud layout internal element-ids row strip words sizes
// ge:skill ui console
// ge:test tests/shooters_edge_hud_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "shooters_edge/hud/layout.hpp"

namespace shooters_edge::hud::detail::layout {

inline constexpr std::array<std::string_view, kAmmoKinds> kAmmoWords = {"SHELLS", "NAILS",
                                                                        "ROCKETS", "CELLS"};
inline constexpr std::string_view kFragsWord = "FRAGS";
inline constexpr std::string_view kHealthWord = "HEALTH";
inline constexpr std::string_view kArmourWord = "ARMOR";
inline constexpr std::string_view kMeleeWord =
    "AXE";  // the weapon group's melee weapon (no picture)

inline uint8_t bit(Look l) { return static_cast<uint8_t>(1 << static_cast<int>(l)); }

// The elements, in table order; `kIds` names each and its looks.
enum Id : uint8_t {
  crosshair,
  sbar,
  sbar_armour_icon,
  sbar_armour,
  sbar_face,
  sbar_health,
  sbar_ammo_icon,
  sbar_ammo,
  sbar_keys,
  sbar_team,
  sbar_team_frags,
  ibar,
  ibar_ammo,
  ibar_guns,
  ibar_items,
  ibar_runes,
  ibar_frags,
  sbar_column,
  sbar_column_left,
  health_icon,
  health,
  health_bar,
  armour_icon,
  armour,
  armour_bar,
  keys,
  ammo_icon,
  ammo,
  stock,
  guns,
  powers,
  ring_health,
  ring_armour,
  ring_health_value,
  ring_armour_value,
  ring_ammo,
  ring_keys,
  ring_powers,
  ring_guns,
  arena_face,
  arena_health,
  arena_armour,
  arena_armour_icon,
  arena_health_bar,
  arena_armour_bar,
  arena_keys,
  arena_ammo,
  arena_ammo_icon,
  arena_guns,
  arena_stock,
  arena_powers,
  tac_health,
  tac_health_bar,
  tac_armour_bar,
  tac_armour,
  tac_armour_icon,
  tac_keys,
  tac_ammo,
  tac_gun,
  tac_stock,
  tac_guns,
  tac_powers,
  min_health,
  min_armour,
  min_armour_icon,
  min_keys,
  min_ammo,
  min_powers,
  frags,
  notify,
  fragfeed,
  chat,
  centre,
  classic_centre,
  wgroup,
  team,
  teamscores,
  watching,
  place,
  kIdCount,
};

struct Row {
  ge::hud::ElementSpec spec;
  uint8_t looks;
};

// The table's rows, built once.
const std::vector<Row>& rows();

inline ge::hud::StripShape strip(float cw, float ch, float gap = 0) {
  ge::hud::StripShape s;
  s.cell_w = cw, s.cell_h = ch, s.gap = gap;
  return s;
}

// The frag feed's and the team overlay's type, art px (a glyph sheet's cell).
inline constexpr float kOverlayType = 8;
// The counts' type, art px (`lined`'s), and the least a count cell takes: three figures of a
// charset; a glyph sheet's are wider (layout_fill.cpp's count_width).
inline constexpr float kCountType = 9;
inline constexpr float kCountW = 20;
// The see-through bar's column: a gun's slot and an ammunition's box (cut from the inventory bar),
// art px.
inline constexpr float kColumnGunW = 24, kColumnGunH = 16, kColumnBoxW = 42, kColumnBoxH = 11;

}  // namespace shooters_edge::hud::detail::layout
