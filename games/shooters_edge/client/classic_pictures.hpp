// THE WINDOW'S CLASSIC PICTURES: the classic menu's pictures (menu/classic_art.hpp) and the classic
// status bar's (q1/hud/q1_hud_art.hpp), read by the game's adapter (game_adapter.hpp's `pictures`:
// Quake's from the packs on the search path, a PNG or TGA of a picture's name standing
// in for it) and, when
// `scr_upscale` is on, swapped for classic-enhance's upscaled copies in the packs' cache
// (`cached_picture`, its pictures stage), so the menus, the status bar and the glyph sheet's text
// are drawn from four times the pixels.
//
// The cache is the first pack's, as the world's textures read it (world_draw.cpp); a pack never
// enhanced, or a cache from before the pictures stage, leaves the pack's own pictures. The window
// loads them at start and again when `scr_upscale` flips or a map loads (after an enhance run
// from the menu, the next map shows its pictures).
//
// ge:summary The window's classic menu and status bar pictures, enhanced when cached
// ge:keywords classic-pictures menu hud status-bar glyph-sheet conchars scr_upscale enhanced
// ge:keywords cache cached_picture upgrade density load reload hud_art_of classic-assets-only
// ge:skill classicenhance ui
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "shooters_edge/client/files.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/own_look.hpp"

namespace shooters_edge::client {

// A game's crosshair marks as another game draws them in its own place (classic remix's
// `cr_crosshair`, client/remix_pictures.hpp): each a picture in its own colours on a clear ground,
// in its game's own order (its first the mark the game draws by default), at `density` pixels for
// a pixel of a 640x480 screen as its own game draws it, so it keeps its own size wherever it goes.
struct CrosshairMarks {
  std::string game;  // whose (a game's id); empty with no marks: the played game's own
  std::vector<ge::ui::Image> marks;
  float density = 1;
  bool empty() const { return marks.empty(); }
  // Mark `n`, 1 the first: a number past the game's own count wraps round to its first.
  const ge::ui::Image& mark(int n) const {
    const int count = static_cast<int>(marks.size());
    return marks[static_cast<size_t>(((n - 1) % count + count) % count)];
  }
};

struct ClassicPictures {
  menu::ClassicArt menu;        // empty when the packs lack the menu's pictures
  menu::WornLook menu_look;     // cr_menu's game's own look, of a game whose menu is no classic set
  hud::HudArt hud;              // empty (`bar` empty) when the packs lack the status bar's
  std::string hud_why;          // why `hud` is empty
  std::filesystem::path cache;  // the packs' enhanced cache read from, empty: the packs' own
  bool enhanced = false;        // asked for the enhanced copies (scr_upscale)
  bool letters_swapped = false;  // `menu.glyphs` is another game's (classic remix's cr_charset)
  bool own_things = false;       // the rules play with our own things (`cr_items se`): the bar
                                 // shows ours (classic/own_icons.hpp); `hud` already does
  // The mouse pointers the menu's game offers (menu/pointers.hpp); empty: it offers none.
  std::vector<menu::OfferedPointer> pointers;
  CrosshairMarks crosshair;  // cr_crosshair's game's marks; empty: the played game's own
};

struct GameAdapter;

// The pictures of `files` as `game` (null: the home game's adapter) reads them, enhanced from the
// packs' cache when `enhance` is set and the cache has them (an empty `cache_root` is
// classic-enhance's own folder).
ClassicPictures load_classic_pictures(const SearchPath& files, bool enhance,
                                      const std::filesystem::path& cache_root = {},
                                      const GameAdapter* game = nullptr);

// The HUD's pictures the window draws: with a classic game's folder open (`files.folder` set)
// that game's own (`game`, from its adapter), even when they are missing, never Shooter's Edge's
// own set in their place; Shooter's Edge's own (`own`) only for its own content.
// The status line for the HUD's pictures as loaded: the packs' own (enhanced or not), or why a
// classic game's folder has none (`why`); nothing for Shooter's Edge's own content.
void say_hud_pictures(const hud::HudArt& art, const SearchPath& files, const std::string& why);

const hud::HudArt& hud_art_of(const SearchPath& files, const hud::HudArt& game,
                              const hud::HudArt& own);

}  // namespace shooters_edge::client
