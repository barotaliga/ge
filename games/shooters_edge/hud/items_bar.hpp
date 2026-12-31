// WHAT A GAME'S ITEMS WORD CHANGES ON THE CLASSIC BAR: the seam a game's own HUD fills when its
// program keeps the items word (status.hpp's `items`, `in_hand`). The shared classic look draws
// the bar from the status alone; a game whose program says more in its items word (Quake and its
// mission packs: games/q1/hud/q1_hud_items.hpp) hands the HUD's set an `ItemsBarFill` with its
// pictures (art.hpp's `HudArt::items_bar`), and the fill changes what the word says: a gun's slot,
// the guns after the row, the item row's last two cells, the keys moved onto the bar, the armour's
// and the ammunition's icons, the inventory bar, the runes, a team border over the portrait. A set
// with no fill (the free set, a game with no items word) draws the status as it is.
//
// ge:summary The classic bar's seam for a game's items word: the slots and icons it changes
// ge:keywords hud items-word items_bar items-bar-fill in_hand classic-bar team-border
// ge:keywords mission-pack inventory-bar runes keys-on-bar flash_frame bar_cell
// ge:skill ui
// ge:test tests/shooters_edge_hud_test.cpp
#pragma once

#include <array>
#include <functional>
#include <string_view>
#include <vector>

#include "hud/pictures.hpp"
#include "shooters_edge/hud/status.hpp"
#include "ui/image.hpp"

namespace shooters_edge::hud {

inline constexpr int kFlashFrames = 5;  // a picked-up weapon's flash, 10 frames a second

struct Hud;
struct HudArt;

// What the fill may change, set to the status's own answer before it runs.
struct ItemsBar {
  std::array<const ge::ui::Image*, kGuns> gun{};  // each slot's picture
  std::array<bool, kGuns> gun_shown{};
  std::vector<ge::hud::Cell> extra_guns;  // after the seven
  std::array<ge::hud::Cell, 2> items;     // the item row's two cells after the powerups
  bool keys_on_bar = false;               // the keys stacked on the main bar
  const ge::ui::Image* armour = nullptr;
  const ge::ui::Image* ammo = nullptr;
  const ge::ui::Image* inventory_bar = nullptr;
  const ge::ui::Image* team_border = nullptr;  // over the portrait: the team's frame, frags in it
  uint8_t runes = 0;
};

// A game's fill: called once a frame while the status carries an items word, with the set it came
// in (its base pictures); `hud.rose_at` times each bit's rise (its pickup flash).
using ItemsBarFill =
    std::function<void(const Status& s, const HudArt& art, const Hud& hud, ItemsBar& bar)>;

// A picture of the set changed for another of its size, by its name in the game's files.
using PictureDress = std::function<void(ge::ui::Image& picture, std::string_view name)>;
// A game's fill with the pictures it holds of its own changed by `dress`.
using ItemsBarDressed = std::function<ItemsBarFill(const PictureDress& dress)>;

// A cell of `image`, shown or not.
inline ge::hud::Cell bar_cell(const ge::ui::Image* image, bool show = true) {
  ge::hud::Cell c;
  c.image = image;
  c.show = show;
  return c;
}

// The flash frame a pickup `since` seconds ago shows (ten a second, twice through), or -1 once
// the second is over.
inline int flash_frame(double since) {
  return since >= 0 && since < 1 ? static_cast<int>(since * 10) % kFlashFrames : -1;
}

}  // namespace shooters_edge::hud
