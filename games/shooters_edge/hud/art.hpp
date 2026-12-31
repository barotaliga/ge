// THE HUD'S PICTURES: every picture Shooter's Edge's HUDs draw, by what it shows, in one set the
// layouts read (layout.hpp). Two sets fill it:
//
//   - the game's own FREE ART (`free_art`), painted in code on the 2D layer's CPU raster at four
//     picture pixels per art pixel, so it is sharp at any size and needs no file;
//   - a player's own classic content, read from its packs (or classic-enhance's cache) by the
//     game's adapter into the same set (Quake's games/q1/hud/q1_hud_art.hpp), at one picture pixel
//     per art pixel and drawn nearest, so the classic status bar looks as it did. `pick_art` is a
//     lab's choice between the two.
//
// Every size below is in ART PIXELS, the classic status bar's: the bar and the inventory bar are
// 320 x 24, an icon on the bar 24 x 24, a weapon on the inventory bar 24 x 16 (the beam gun 48 x
// 16), a key or a powerup 16 x 16, a rune 8 x 16, a digit 24 x 24. A set's `density` is its
// pictures' pixels per art pixel.
//
// THE PORTRAIT has five health bands (0 near death .. 4 healthy), each calm and wincing, and four
// powered faces.
//
// A GAME'S ITEMS WORD: a set read off a game's packs may carry that game's fill for the items word
// (`items_bar`, items_bar.hpp), with its own extra pictures inside it (Quake's mission packs:
// games/q1/hud/q1_hud_items.hpp).
//
// ge:summary Shooter's Edge's HUD pictures by what they show, and the free set painted in code
// ge:keywords hud art pictures icons free-art portrait face digits status-bar inventory-bar
// ge:keywords weapons ammo armour keys powerups runes crosshair density glyph-sheet
// ge:keywords items-word items_bar
// ge:skill ui
// ge:test tests/shooters_edge_hud_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "hud/face.hpp"
#include "hud/pictures.hpp"
#include "shooters_edge/hud/items_bar.hpp"
#include "shooters_edge/hud/status.hpp"
#include "ui/image.hpp"

namespace shooters_edge::hud {

inline constexpr int kFaceBands = 5;

struct HudArt {
  float density = 1;  // picture pixels per art pixel

  ge::ui::Image bar;            // 320 x 24: the status bar's panel
  ge::ui::Image inventory_bar;  // 320 x 24: the inventory bar's, above it
  ge::ui::Image health;         // a health icon for the looks that show one; empty: the portrait
  std::array<ge::ui::Image, 3> armour;  // light, medium, heavy
  ge::ui::Image armour_shield;          // the armour's icon while the shield runs
  std::array<ge::ui::Image, kAmmoKinds> ammo;
  // The words under the ammunition's count and in the melee weapon's place, in capitals, while the
  // rules wear another game's things (client/remix/remix_names.hpp); empty: the HUD's own.
  std::array<std::string, kAmmoKinds> ammo_word;
  std::string melee_word;
  std::array<std::array<ge::ui::Image, 2>, kFaceBands> face;  // [band][0 calm, 1 wincing]
  ge::ui::Image face_cloak, face_shield, face_cloak_shield, face_damage;
  // The guns on the inventory bar: as held, lit (the one in hand), and the pickup's flash frames.
  std::array<ge::ui::Image, kGuns> gun, gun_lit;
  std::array<std::array<ge::ui::Image, kFlashFrames>, kGuns> gun_flash;
  std::array<ge::ui::Image, 2> key;  // silver, gold
  std::array<ge::ui::Image, kPowers> power;
  std::array<ge::ui::Image, 4> rune;
  std::array<ge::ui::Image, 11> digit, digit_low;  // 0..9 and the minus; low: the alarm colour
  float digit_density = 0;                         // the digits' own, when it differs; 0: `density`
  ge::ui::Image crosshair;
  float crosshair_density = 0;  // the crosshair's own, when it differs; 0: `density`
  ge::ui::Image turtle, net;    // the slow-frame and the silent-server icons; empty: none drawn
  ge::ui::Image backtile;       // the tile beside the status bar (Hud::sbar_fill); empty: none

  // The game's fill for its items word (items_bar.hpp); empty: the status drawn as it is.
  ItemsBarFill items_bar;
  // The same with its own pictures changed (own_art.hpp); empty: it has none.
  ItemsBarDressed items_bar_dressed;
  // The classic palette's 256 colours (768 bytes) when the set came from the packs; empty for the
  // free set (crosshair.hpp's colours by index).
  std::vector<uint8_t> palette;
  // The type the counts on the inventory bar and the board are drawn in: a glyph sheet when the
  // set has one (`glyphs` not empty, its figures at `digits_at`), else a charset.
  ge::ui::Image glyphs;
  uint8_t digits_at = '0';
  ge::charset::FontId count_font = ge::charset::FontId::terminal;
  ge::ui::Color count_color{1, 1, 1, 1};  // the counts' tint (a sheet's figures carry their own)

  // Filled by `finish` from the pictures above; the layouts point at them.
  ge::hud::DigitSheet sheet;
  ge::hud::Face count_face;
  ge::ui::Image figures;     // the sheet with the cells at `digits_at` alone (count_face's)
  ge::hud::Face plain_face;  // the sheet's white figures (the team border's frags)

  // Points `sheet` and `count_face` at this set's pictures: call once the pictures are in, and
  // again after the set is moved.
  void finish();
};

// The free set, painted in code: the same every run and on every platform.
HudArt free_art();

// --- where a game's own set comes from (each game's HUD pictures: Quake's
// games/q1/hud/q1_hud_art.hpp)
// ---

// A picture by the pack's name (`sbar`, `num_0`, `conchars`) into `*out`; false when there is
// none.
using PictureFind = std::function<bool(std::string_view name, ge::ui::Image* out)>;

// A file by its path in the game ("gfx.wad"): a view into `store` or into a pack, empty when no
// place has it (the client's `find_file`).
using FileFind =
    std::function<std::span<const uint8_t>(std::string_view path, std::vector<uint8_t>& store)>;

// A picture's enhanced copy by the pack's name (`sbar`, `conchars`) for the pack's `w` x `h`
// into `*out`: the multiple of `w` x `h` it is at, or 0 to keep the pack's own (the window binds
// classic-enhance's `cached_picture` over the packs' cache).
using PictureUpgrade =
    std::function<uint32_t(std::string_view name, int w, int h, ge::ui::Image* out)>;

// The art a lab draws by `hud_art` (`auto`, `classic`, `free`) given the packs' set (`classic`
// empty when the packs did not carry one): the packs' set or the free one. The window never
// chooses: a classic game's HUD is its own (client/content/classic_pictures.hpp's hud_art_of).
const HudArt& pick_art(std::string_view hud_art, const HudArt& classic, const HudArt& free);

}  // namespace shooters_edge::hud
