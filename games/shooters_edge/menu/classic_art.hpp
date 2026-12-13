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

#include "shooters_edge/hud/art.hpp"
#include "ui/console.hpp"
#include "ui/image.hpp"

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
  ge::ui::Image glyphs;  // the 128 x 128 glyph sheet, 16 x 16 cells of 8 px; index 0 see-through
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
  // The menus' size the game sets (Quake II's `ui_scale`): 0 by the window, the largest whole
  // number of screen px a classic px that fits; 1..10 that many (a fraction too).
  float scale = 0;
  // The lobby's and the scoreboard's sizes (`menu_lobby_scale`, `hud_scores_scale`): 0 by the
  // window (the lobby a quarter smaller than the menu, the scores as large as fits), else that many
  // screen px a classic px.
  float lobby_scale = 0, scores_scale = 0;
  // FNV-1a (64-bit) over the palette indices of the pictures words are cut from, as the pack has
  // them (`mainmenu` then `sp_menu`; Quake II's five main plates, its adapter): which pictures
  // these are, so a word cut from their letters (classic_view.cpp) is cut only from the pictures it
  // was measured on. 0 when any is missing.
  uint64_t strip_print = 0;
  // The strips' carved letters, each its own picture cut from them (carved_letters.hpp), or the
  // Quake II's tag letters with its tags' ends and space (plate_letters.hpp), when the pictures are
  // the ones the cuts were measured on.
  std::map<char, ge::ui::Image> letters;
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
  float width_of(const ge::ui::Image& img) const { return static_cast<float>(img.width) / density; }
  float height_of(const ge::ui::Image& img) const {
    return static_cast<float>(img.height) / density;
  }

  // Quake's menu pictures (its strips): the menu, the lobby and the scoreboard drawn in
  // them.
  bool loaded() const { return !glyphs.empty() && find("mainmenu") != nullptr; }
  // Quake II's menu pictures (its main menu's plates, `m_main_game` ..; its adapter reads them):
  // the menu drawn in them on a 320 x 240 screen, the lobby and the scoreboard staying modern.
  bool plates() const {
    return !glyphs.empty() && find("m_main_game") != nullptr && find("mainmenu") == nullptr;
  }
  // The menu has a classic look to draw (either set).
  bool menu_ready() const { return loaded() || plates(); }
  // The classic screen's height, classic px: 200, or Quake II's 240.
  float screen_height() const { return plates() ? 240.0f : 200.0f; }
  const ge::ui::Image* find(std::string_view name) const;
  // The palette's colour `index` (0..255), opaque.
  ge::ui::Color colour(int index) const;
};

// HOW MUCH COLOUR A CARVED WORD KEEPS: all of it, half (its grey mixed in), or none (grey).
// SELECT GAME's names: the game playing in colour, one classic remix plays with half, the rest
// grey.
enum class Tone : uint8_t { full, half, grey };

// `set`'s letters at `tone`: `set` itself when full, else copies made the first time and kept
// (made again when the letters are cut again).
const std::map<char, ge::ui::Image>& toned(const std::map<char, ge::ui::Image>& set, Tone tone);

// A picture's enhanced copy by classic-enhance's name for it (`conchars`, `num_0`, `gfx/qplaque`):
// the HUD's hook (q1/hud/q1_hud_art.hpp).
using PictureUpgrade = hud::PictureUpgrade;

// Every picture the classic menu draws, read through `find`, each upgraded through `upgrade` when
// it is set (above). False with the reason when the files lack the palette, the glyph sheet or the
// main menu's strip; a picture missing past those is left out (its page falls back to the glyphs).
bool load_classic_art(const FindFile& find, ClassicArt* out, std::string* error,
                      const PictureUpgrade& upgrade = {});

// The pictures' names the view reads (without the folder and the extension).
std::span<const std::string_view> classic_picture_names();

// The labs' and the tests' stand-in: the palette, a `gfx.wad` holding a glyph sheet and every
// menu picture, painted in code in the pack's formats, as path and bytes.
std::map<std::string, std::vector<uint8_t>, std::less<>> fixture_files();

}  // namespace shooters_edge::menu
