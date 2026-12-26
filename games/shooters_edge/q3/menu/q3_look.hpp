// QUAKE III ARENA'S MENU LOOK: the main menu drawn in the game's own letters and pictures, read
// from the player's packs (own_look.hpp's hooks, `q3_look`), on a 640 x 480 screen scaled to the
// window's height and centred, the window black beside it:
//
// - the packs' proportional capitals (`menu/art/font1_prop`), their glow and the banner capitals
//   (`font2_prop`) are sheets with no table beside them, so the letters are CUT here: each row of a
//   sheet is a band at a known height holding known letters in order; the band's inked columns are
//   its letters, runs that touch split where the ink is thinnest and a letter in two pieces (a
//   double quote) joined (`cut_letters`). A sheet whose rows do not hold their letters cuts to
//   nothing and the menu keeps the engine's look;
// - THE ROOT: the emblem (`textures/sfx/logo512`) over the whole screen, the flaming banner across
//   its top (q3_banner.hpp, drawn again thirty times a second at 640 x 120 at most), the rows a
//   column of red capitals from row 134, 34 apart, centred, each over its black shadow: the
//   focused row at full red under its glow pulsing, the others at seven tenths, a dimmed one
//   grey; the game's line of rights along row 450 in dark red;
// - A PAGE OF DOORS (nothing on it holds a value: SETUP): the same column over black, between the
//   packs' two frames, the page's title across the top in the banner capitals, and the way back
//   as the packs' own picture in the lower left corner, its lit copy pulsing while it is focused;
// - THE PAGE ESCAPE OPENS IN AN ARENA: the arena left showing, the packs' cut frame in the
//   middle and the rows in the red capitals at three quarters of their size, 28 apart;
// - EVERY OTHER PAGE: rows of the small letters (`gfx/2d/bigchars` at half width) 18 apart: the
//   label ending a letter left of the middle, the value a letter right of it (a switch as the
//   packs' lamp, a slider as their track and knob), orange, the focused row yellow on an orange
//   bar with the blinking arrow in the middle, a dimmed row grey; as many rows as fit round the
//   focus, the focused row's hint along the bottom.
//
// - GAME SERVER and CHOOSE LEVEL (a page with a MAP row): the rows moved to the left half, and
//   to their right four of the maps' pictures (`levelshots/`), two by two, each over its name:
//   the four that hold the picked map, that one under the packs' selection picture, its name
//   yellow.
// - THE SERVER BROWSER (`draw_q3_servers`): ARENA SERVERS in the banner capitals; under it what
//   is asked and shown, a row each, the label ending left of the middle and the value right of
//   it (the source, the game type, the sort, full and empty servers as lamps; the ping's bound
//   to their right), every row pressed to change it; the servers in the small letters, ten
//   rows of name, map, players, game (`q3_server_game`) and ping, the selected one yellow on its
//   bar, the packs' arrows beside them; the selected server's map picture (or the unknown map's)
//   in the top left corner; how the refresh stands and the selected server's address and players;
//   and the packs' round buttons along the bottom: back, refresh and fight.
//
// Nothing here ships: the pictures are the player's.
//
// ge:summary Quake III Arena's menu look: letters cut from the packs' sheets, pages drawn in them
// ge:keywords q3-menu quake-iii-arena menu look own-look proportional letters cut sheet banner
// ge:keywords glow pulse small-letters slider hint 640x480 logo frames back-picture cut-frame
// ge:keywords switch lamp track knob rights-line arena-page server-browser arena-servers buttons
// ge:keywords game-server map-pictures levelshots q3pen q3_screen
// ge:skill ui
// ge:test tests/shooters_edge_q3_look_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include <map>
#include <string>

#include "net/server_list.hpp"
#include "shooters_edge/menu/own_look.hpp"
#include "shooters_edge/q3/menu/q3_banner.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"
#include "ui/menu.hpp"

namespace shooters_edge::menu {

// A sheet of letters of differing widths and where each one sits in it.
struct Q3Letters {
  struct Cell {
    float x = 0, y = 0, w = 0;  // the letter's ink in the sheet, px; w 0: the sheet has none
  };
  ge::ui::Image sheet;
  std::array<Cell, 128> cells{};
  float height = 0;  // a row's height, px
  // How many of the sheet's pixels one px of the cells is: 1 the pack's own, more for
  // classic-enhance's copy in its place.
  float density = 1;

  bool ready() const { return !sheet.empty() && height > 0; }
  // The cell `c` is drawn from (a small letter its capital), or null.
  const Cell* cell(char c) const;
  // Every letter of `text` but its spaces has a cell.
  bool spells(std::string_view text) const;
  // `text`'s width at the sheet's own size, px.
  float width(std::string_view text) const;
};

// One row of a sheet: where its band starts and the letters it holds, left to right.
struct Q3SheetRow {
  int top = 0;
  std::string_view letters;
};

// The letters of `sheet` cut by its rows, each `height` px tall (above). Not ready when a row's
// ink cannot be made into its letters.
Q3Letters cut_letters(ge::ui::Image sheet, std::span<const Q3SheetRow> rows, int height);

// The rows of the packs' capitals and of their banner capitals, and the rows' heights.
std::span<const Q3SheetRow> q3_word_rows();
std::span<const Q3SheetRow> q3_banner_rows();
inline constexpr int kQ3WordHeight = 27, kQ3BannerHeight = 36;

struct Q3MenuArt {
  Q3Letters words;      // the red capitals (white in the sheet, coloured as drawn)
  Q3Letters glow;       // their glow, cell for cell; not ready: no pulse
  Q3Letters banner;     // the banner capitals, A to Z; not ready: titles in `words`
  ge::ui::Image small;  // 16 x 16 cells of 16 px by character code
  // The small letters as the list pages' glyph sheet: white in the codes below 128, the menu's
  // red in the same letters from 128 up, the cursor's cell before the arrow left empty.
  // Its pictures: each list page's title in the banner capitals (`list_servers`, `list_demos`,
  // `list_games`).
  ClassicArt lists;
  ge::ui::Image logo;  // the emblem behind the root; empty: black
  // The packs' menu pictures by name (`frame2_l`, `back_0`, `switch_on`, `slider2`, `cut_frame`
  // ..); one the packs lack is left out and its place drawn plainly.
  std::map<std::string, ge::ui::Image, std::less<>> pictures;
  Q3Banner flames;  // the root's banner; not ready: the game's name in the banner capitals
  // The banner as last drawn, and the moment and size it was drawn for.
  mutable ge::ui::Image flames_shot;
  mutable double flames_t = -1;

  // The maps' pictures (`levelshots/<map>`), read through `files` the first time each is shown;
  // one the files lack is kept empty and drawn as the packs' picture of an unknown map.
  FindFile files;
  mutable std::map<std::string, ge::ui::Image, std::less<>> shots;
  const ge::ui::Image* shot(std::string_view map) const;
  // Any other picture by its path (no extension needed), read and kept the same way: the heads.
  mutable std::map<std::string, ge::ui::Image, std::less<>> loose_pictures;
  const ge::ui::Image* loose(std::string_view path) const;

  bool ready() const { return words.ready() && !small.empty(); }
  const ge::ui::Image* find(std::string_view name) const {
    const auto at = pictures.find(name);
    return at != pictures.end() ? &at->second : nullptr;
  }
};

// WHAT CHOOSE LEVEL SHOWS BEYOND ITS ROWS, kept by its fill (q3_pages.cpp) from the ladder's
// record for the look to draw: the skill each arena picture was won at, and the medals' counts.
struct Q3LevelsShown {
  std::vector<int> won_at;      // by the ARENA row's choice: the skill it was won at, 0 not won
  std::array<int, 6> medals{};  // g_spAwards' counts, the frags rounded down to a hundred
  // The picked arena's bots: each one's head picture (no extension; "" none known) and name.
  std::vector<std::pair<std::string, std::string>> opponents;
  std::string player_head;  // the player's head picture by `model`, no extension
  std::string title;        // the picked arena as "MAP: LONG NAME"; "" none picked
  int set = 0;              // the tier shown: -1 the training, the tiers' count the final
  bool shut = false;        // the tier is past the ladder's reach (ACCESS DENIED)
};
Q3LevelsShown& q3_levels_shown();
// GAME SERVER's first step as the pages keep it for the look: the maps the hosting page offers,
// the one it picked and the first of the four shown.
struct Q3HostMapsShown {
  std::vector<std::string> maps;
  std::string player;  // the player's name, its colour marks dropped (the rules step's own place)
  int picked = 0;
  int first = 0;
};
Q3HostMapsShown& q3_host_maps_shown();
// SELECT BOT's grid (and PLAYER MODEL's, q3_model_page.hpp, apart) as the pages fill it, for the
// look: each shown bot's head picture (no extension; "" none known) and name, by the page's
// `pick<n>` rows; the bot picked for the place and the names already seated in the other places
// (drawn red).
struct Q3BotsShown {
  std::vector<std::pair<std::string, std::string>> heads;
  std::string picked;
  std::vector<std::string> seated;
  bool names = true;   // each head's name under it (PLAYER MODEL shows the worn one's apart)
  std::string player;  // PLAYER MODEL's player name, its colours dropped
};
Q3BotsShown& q3_bots_shown();
// PLAYER MODEL's grid, kept apart from SELECT BOT's (each page is filled on every refresh).
Q3BotsShown& q3_models_shown();
// A medal's count as the level page writes it under its picture: "" for one, thousands as `k`
// and millions as `m`.
std::string q3_medal_count(int n);

// A picture of the packs by its path through `find`: one named as a .tga may be a .jpg, and one
// named with no ending either; none when the files lack it or it does not read.
std::optional<ge::ui::Image> q3_picture(const FindFile& find, std::string_view path);

// The look's pictures through `find`, the letters and the menu's pictures as `upgrade` has them;
// null when the capitals or the small letters are missing or do not cut. The letters are always cut
// from the pack's own sheets, so they stand at the same places whatever `upgrade` has.
std::shared_ptr<const Q3MenuArt> load_q3_menu_art(const FindFile& find,
                                                  const PictureUpgrade& upgrade = {});

struct Q3Layout {
  float scale = 1;     // window px a screen px
  float x = 0, y = 0;  // the 640 x 480 screen's top left in the window
  // How the page is drawn: the root, a page of doors, the page over an arena, or rows of values.
  enum class Kind : uint8_t { root, doors, arena, rows } kind = Kind::rows;
  float size = 1;         // the capitals' size on a column (the arena's page three quarters)
  float middle = 320;     // rows: the screen column the labels end left of and the values start at
  int back = -1;          // the item drawn as the way back's picture; -1: none
  int player = -1;        // CHOOSE LEVEL's item drawn as the player's head and name; -1: none
  int fight = -1;         // DIFFICULTY's FIGHT, drawn as the packs' picture; -1: none
  bool bots = false;      // SELECT BOT: the `pick<n>` rows a grid of heads, the arrows and ACCEPT
  bool configs = false;   // LOAD CONFIG: the files in the game's three columns
  bool controls = false;  // the controls' tabs: rows about the middle, the figure and name beside
  bool save_config = false;  // SAVE CONFIG: the name's field in the cut frame, SAVE a picture
  bool confirm = false;     // a question asked first: YES/NO in the cut frame, the warning under it
  bool levels = false;      // CHOOSE LEVEL: the game's own layout (q3_levels_look.cpp)
  bool host_maps = false;   // GAME SERVER's first step: the maps four at a time (q3_host_look)
  bool host_rules = false;  // GAME SERVER's rules step: the places left, the map's picture right
  bool player_settings = false;     // PLAYER SETTINGS: the big labels, the name along the bottom
  std::vector<ge::ui::Rect> items;  // index for index with the page's items; empty: not shown
};
Q3Layout layout_q3(const ge::ui::Menu& menu, const Q3MenuArt& art, const OwnLookFrame& frame);

// The 640 x 480 screen in the window `frame` names: as tall as the window fits, centred.
Q3Layout q3_screen(const OwnLookFrame& frame);
inline constexpr float kQ3SmallW = 8, kQ3SmallH = 16;  // a small letter on the 640 x 480 screen

// Drawing on a layout's 640 x 480 screen, in screen px, in the look's letters and pictures.
struct Q3Pen {
  ge::ui::DrawList& dl;
  const Q3Layout& l;

  ge::ui::Rect at(float x, float y, float w, float h) const;  // a screen box in window px
  void cut(const ge::ui::Image& img, const ge::ui::Rect& from, const ge::ui::Rect& to,
           ge::ui::Color c) const;
  // `text` in a sheet's letters from (x, y), `size` screen px a sheet px.
  void words(const Q3Letters& f, std::string_view text, float x, float y, float size,
             ge::ui::Color c) const;
  void picture(const ge::ui::Image* img, const ge::ui::Rect& to,
               ge::ui::Color c = ge::ui::hex(0xffffff)) const;
  // One small letter by its code, and a line of them, each kQ3SmallW wide.
  void sign(const ge::ui::Image& small, int code, float x, float y, ge::ui::Color c) const;
  void small(const ge::ui::Image& img, std::string_view text, float x, float y,
             ge::ui::Color c) const;
};
// CHOOSE LEVEL as the game lays it out: the items' places on `l`, then the page drawn over them.
void layout_q3_levels(const ge::ui::Page& page, Q3Layout& l);
void draw_q3_levels(const Q3Pen& pen, const ge::ui::Page& page, const Q3MenuArt& art, float pulse);
// GAME SERVER's first step as the game lays it out (q3_host_look.cpp).
void layout_q3_host_maps(const ge::ui::Page& page, Q3Layout& l);
void draw_q3_host_maps(const Q3Pen& pen, const ge::ui::Page& page, const Q3MenuArt& art,
                       float pulse);
// GAME SERVER's rules step (q3_host_rules_look.cpp).
void layout_q3_host_rules(const ge::ui::Page& page, Q3Layout& l);
void draw_q3_host_rules(const Q3Pen& pen, const ge::ui::Page& page, const Q3MenuArt& art,
                        float pulse, bool blink);
// PLAYER SETTINGS (q3_player_look.cpp).
void layout_q3_player(const ge::ui::Page& page, const Q3MenuArt& art, Q3Layout& l);
void draw_q3_player(const Q3Pen& pen, const ge::ui::Page& page, const Q3MenuArt& art, float pulse,
                    bool blink);
void draw_q3(ge::ui::DrawList& list, const ge::ui::Menu& menu, const Q3MenuArt& art,
             const Q3Layout& layout, const OwnLookFrame& frame);

// ARENA SERVERS' game column: the mod a server names, else its game type's short name.
std::string q3_server_game(const ge::net::ServerInfo& info);

// The server browser on the 640 x 480 screen (above), its boxes handed to `page`.
void draw_q3_servers(ge::ui::DrawList& list, ServersPage& page, const Q3MenuArt& art,
                     const OwnLookFrame& frame);

// SELECT GAME on the 640 x 480 screen (q3_games_look.cpp), its rows' boxes handed to `page`.
void draw_q3_games(ge::ui::DrawList& list, GamesPage& page, const Q3MenuArt& art,
                   const OwnLookFrame& frame);
// DEMOS on the 640 x 480 screen (q3_demos_look.cpp), its boxes handed to `page`.
void draw_q3_demos(ge::ui::DrawList& list, DemosPage& page, const Q3MenuArt& art,
                   const OwnLookFrame& frame);

// The labs' and the tests' stand-in: the three sheets and the small letters painted in code as
// plain blocks in the packs' formats (every letter a block of its own width in its row), as path
// and bytes. No frames, emblem or banner model: the look draws without them.
std::map<std::string, std::vector<uint8_t>, std::less<>> q3_look_fixture();

// The hooks Quake III Arena's menu table carries.
const OwnLook& q3_look();

}  // namespace shooters_edge::menu
