// THE CLASSIC MENU'S PICTURES: the menu art the player's own classic pack carries (`gfx/*.lmp`:
// the plaque down the left, each page's title, the strips of a page's rows, the spinning cursor,
// the help pages, the text box's pieces, the console's background `conback`) and the console's
// glyph sheet from its `gfx.wad`, read
// off the game's search path and coloured by the pack's palette (`gfx/palette.lmp`), so
// classic_view.hpp draws the menu as the pack's own.
//
// ENHANCED (`scr_upscale`): given an `upgrade`, every picture and the glyph sheet are swapped for
// classic-enhance's upscaled copies (`cached_picture`), and `density` is their scale: the view
// draws each picture at its classic size, filtered, from `density` times the pixels. A picture
// the cache lacks is the pack's scaled up nearest to the same density.
//
// Nothing here ships: the pictures are read at run time from the packs the player put in the game
// folder. A pack without the menu's pictures (no palette, no glyph sheet, no main strip) loads
// nothing and the menu keeps its modern look. The labs and the tests use `fixture_files`, pictures
// in the same formats painted in code.
//
// ge:summary The classic menu's pictures (gfx/*.lmp, the glyph sheet) read from the player's pack
// ge:keywords menu classic pictures lmp palette conchars glyph-sheet plaque title strip cursor
// ge:keywords help box pack search-path fixture shooters-edge ranking scorebar palette-colour
// ge:keywords enhanced upgrade scr_upscale density upscaled
// ge:skill ui vfs
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/classic/palette_picture.hpp"
#include "shooters_edge/hud/art.hpp"
#include "ui/console.hpp"
#include "ui/image.hpp"
#include "ui/menu_size.hpp"
#include "vfs/wad.hpp"

namespace shooters_edge::menu {

// A file by its path in the game ("gfx/palette.lmp"): a view into `store` or into a pack, empty
// when no place has it (the client's `find_file`).
using FindFile =
    std::function<std::span<const uint8_t>(std::string_view path, std::vector<uint8_t>& store)>;

struct ClassicPages;

struct ClassicArt {
  // By the picture's name without its folder and extension: `qplaque`, `ttl_main`, `mainmenu`,
  // `menudot1` .. `menudot6`, `help0` ..; index 255 drawn see-through.
  std::map<std::string, ge::ui::Image, std::less<>> pictures;
  // Another game's set, worn in the played game's place (classic remix's `cr_menu`): the played
  // game's own look, when it has one, stands aside for it.
  bool worn = false;
  // The tree up is the modern menu's (`menu_modern`, modern/modern_menu.hpp): its titles and rows
  // are set in the look's own letters word for word, its headings apart, its hints at the foot.
  bool modern = false;
  ge::ui::Image glyphs;  // the 128 x 128 glyph sheet, 16 x 16 cells of 8 px; index 0 see-through
  // The sheet text is written in while the menu wears another game's letters: `glyphs` with the
  // played game's gold figures (client/remix/remix_pictures.hpp). Empty: `glyphs`.
  ge::ui::Image text_glyphs;
  const ge::ui::Image& text_sheet() const { return text_glyphs.empty() ? glyphs : text_glyphs; }
  // A game that draws its own menus and screen (Quake III) still writes its console in its own
  // letters: their sheet (16 x 16 square cells) and the console's colours, its background the
  // picture `conback`. Empty: the console takes `glyphs` in the classic colours.
  ge::ui::Image console_glyphs;
  std::optional<ge::ui::ConsoleStyle> console_style;
  float console_glyph_width = 1;  // a console letter's width, a share of its cell's height
  // A console background that moves (Quake III's, whose layers slide and ripple): `conback` drawn
  // anew for a moment of the wall clock, in seconds, into an image of its size. Null: it stands.
  std::function<void(double time_s, ge::ui::Image& out)> console_back_at;
  std::array<uint8_t, 768> palette{};  // the pack's palette, RGB a colour (the scoreboard's fills)
  float density = 1;  // picture pixels a classic pixel: 1 the pack's own, 4 enhanced
  // Classic px a glyph is wide on the screen (each is 8 tall): 8, or less for a look whose
  // letters are narrower than tall. The recordings' list and SELECT GAME lay their text out by
  // it; every other page takes it for 8.
  float glyph_width = 8;
  // The menus' size in px the game sets (Quake II's `ui_scale`): 0 by the window, the largest whole
  // number of screen px a classic px that fits; 1..10 that many (a fraction too).
  float scale = 0;
  // The player's `menu_scale` and `menu_fill`, a share of the largest that fits; `scale` wins.
  ge::ui::MenuSize size{.whole_pixels = true};
  // The lobby's and the scoreboard's sizes (`menu_lobby_scale`, `hud_scores_scale`): 0 by the
  // window (the lobby a quarter smaller than the menu, the scores as large as fits), else that many
  // screen px a classic px.
  float lobby_scale = 0, scores_scale = 0;
  // FNV-1a (64-bit) over the palette indices of the pictures words are cut from, as the pack has
  // them (`mainmenu` then `sp_menu`; Quake II's five main plates, its adapter): which pictures
  // these are, so a word cut from their letters (classic_view.cpp) is cut only from the pictures it
  // was measured on. 0 when any is missing.
  uint64_t strip_print = 0;
  // The strips' carved letters, each its own picture cut from them (q1_carved_letters.hpp), or the
  // Quake II's tag letters with its tags' ends and space (q2_plate_letters.hpp), when the pictures
  // are the ones the cuts were measured on.
  std::map<char, ge::ui::Image> letters;
  // Picture pixels a classic pixel in `letters` and `letters_lit`: drawn from the pack's own
  // pixels, so finer than an enhanced set's pictures where the menu is larger than those.
  float letter_density() const { return density > 1 ? 2 * density : 1; }
  float letter_width(const ge::ui::Image& img) const {
    return static_cast<float>(img.width) / letter_density();
  }
  // The tag letters cut from the lit tags (`_sel`), each as wide as its plain one.
  std::map<char, ge::ui::Image> letters_lit;

  // A look's own dressing of a list page (classic_pages.hpp): the picture `picture` laid at
  // classic (x, y) behind the rows of the page `page` (`servers`, `demos`, `games`).
  struct Decor {
    std::string page, picture;
    float x = 0, y = 0;
  };
  std::vector<Decor> decor;

  // The game's own classic pages (`OwnLook::classic`, classic_view.hpp), set by the menu from the
  // table it shows: what draws each page's plaque and title in the game's own places. Null: the
  // shell's own titles.
  const ClassicPages* pages = nullptr;

  // The setup page's figure (`menuplyr`) as the pack's palette indices, to be dressed in a
  // player's colours; empty when the pack has none.
  std::vector<uint8_t> player_indices;
  int player_width = 0, player_height = 0;
  // `player_indices` dressed: the shirt's range (16..31) in row `top`'s colours and the pants'
  // (96..111) in row `bottom`'s (rows 0..13; a row from 128 up runs the other way), at the set's
  // density; null without the picture. The last one dressed is kept.
  const ge::ui::Image* player_in(int top, int bottom) const;
  mutable ge::ui::Image player_dressed;
  mutable int player_colours = -1;

  // A picture's size in classic pixels.
  // A glyph sheet's cell, its texels across: the sheet tells its own scale, which an enhanced set's
  // is finer than its pictures' `density`.
  static float cell_of(const ge::ui::Image& sheet) { return static_cast<float>(sheet.width) / 16; }
  // The density of a set whose sheet's copy is `sheet` times the pack's: the sheet's own up to 4,
  // what the other pictures are enhanced to. 0 (no copy): the first picture's says.
  static uint32_t density_beside(uint32_t sheet) { return sheet < 4 ? sheet : 4; }
  float width_of(const ge::ui::Image& img) const { return static_cast<float>(img.width) / density; }
  float height_of(const ge::ui::Image& img) const {
    return static_cast<float>(img.height) / density;
  }

  // WHAT THE SET IS, said by the game that read it (its adapter or its menu's art loader), never
  // guessed here from its pictures' names: the game's id (`q1`, `q2`; empty: no menu set), the
  // classic screen's height its pictures are made for (200, or 240), and whether the lobby and the
  // scoreboard are drawn in it too (else they stay modern).
  std::string game;
  float screen = 200;
  bool lobby = false;

  // The menu, the lobby and the scoreboard drawn in the set.
  bool loaded() const { return !glyphs.empty() && !game.empty() && lobby; }
  // The menu has a classic look to draw.
  bool menu_ready() const { return !glyphs.empty() && !game.empty(); }
  // Whether the set is game `id`'s own pictures.
  bool of(std::string_view id) const { return menu_ready() && game == id; }
  // The classic screen's height, classic px.
  float screen_height() const { return screen; }
  const ge::ui::Image* find(std::string_view name) const;
  // The palette's colour `index` (0..255), opaque.
  ge::ui::Color colour(int index) const;
};

// A picture's enhanced copy by classic-enhance's name for it (`conchars`, `num_0`, `gfx/qplaque`):
// the HUD's hook (games/q1/hud/q1_hud_art.hpp).
using PictureUpgrade = hud::PictureUpgrade;

// A pack's indexed picture coloured by its palette: the classic layer's (palette_picture.hpp).
using ge::classic::palette_picture;

}  // namespace shooters_edge::menu
