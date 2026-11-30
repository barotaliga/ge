// THE MENU OVER THE GAME: what the window holds to open the main menu with ESCAPE, drive it with
// the player's presses, and draw it over the world each frame, in one of two looks:
//
// - **classic**: the pack's own pictures (classic_view.hpp), when the packs on the search path
//   carry the classic menu's art (classic_art.hpp) and `menu_look` is `auto` or `classic`;
// - **modern**: the engine's menu view (ui/menu_view.hpp) over the darkened game, the game's name
//   at the top of the column, the dimmed rows' reason in the footer.
//
// OPTIONS ▸ CLASSIC ENHANCED holds the game the player loads and its enhancing:
//
// - **LOAD GAME** asks the window for the desktop's folder chooser (`take_load`); the window
//   checks the folder, opens the install (client/game_folder.hpp), says which one with `set_game`,
//   and starts its enhancing with `enhance_game` when `fs_enhance_auto` is on (the default).
// - **ENHANCE** shows the enhancing, starting a run of the loaded install when none is running
//   (each stage skipped when it is current): classic-enhance's own page (plugins/classicenhance/
//   menu.hpp) in the main menu's place, its progress panel beside CANCEL and PLAY (which closes
//   the menu: the window draws the world again from the cache when a run ends, `take_ended`). BACK
//   returns to CLASSIC ENHANCED. It keeps the modern look in both looks, since its progress panel
//   is drawn for that view. The run goes on in the background with the menu closed.
//
// OPTIONS ▸ SCREENSHOTS shows the screenshots F12 took (gallery_page.hpp over the engine's
// gallery, capture/gallery.hpp): the window names their folder with `set_screenshots`; the arrows
// and the pointer move through them, ENTER views one, DELETE (or BACKSPACE, a Mac's delete) asks
// to delete it, ESCAPE goes back to OPTIONS. It keeps the modern look in both looks.
//
// MULTIPLAYER ▸ JOIN A GAME shows the server browser (servers_page.hpp over the engine's server
// list, net/server_list.hpp): the window hands it the game's protocol with `servers().set_query`
// and the loaded install's masters with `servers().set_masters`; ENTER on a server runs
// `connect <address>` and closes the menu, R or F5 refreshes, ESCAPE goes back to MULTIPLAYER. In
// the classic look it is drawn in the game's own glyph sheet (classic_pages.hpp).
//
// DEMOS (on the root) shows the demos page (demos_page.hpp over the engine's folder browser,
// vfs/browse.hpp): the window hands it the game's recording extensions, the game's folder and its
// check of a picked file (`demos()`); a demo that passes the check is handed back by `take_demo`
// and the menu closes, the window playing it as `playdemo` does. In the classic look it is drawn in
// the game's own glyph sheet (classic_pages.hpp).
//
// SELECT GAME (the root's first row) shows the games page (games_page.hpp): the window hands it the
// games and their installs (`games().set_lister`); a game picked comes back by `take_game`, its
// install to open or the folder chooser to show, and a folder that did not load comes back to its
// footer through `load_refused`. In the classic look it is drawn in the game's own glyph sheet.
// THE SOUNDS: each frame's presses leave one cue (ui/menu.hpp's `MenuCue`) the window plays from
// the game's own recordings (client/menu_sound.hpp): the menu opened (Escape, `togglemenu`) or a
// page or item entered is `enter`; the focus moved, or a page of the screenshots, servers, demos
// or help flipped, is `move`; a value changed or a key bound is `change`; back out of a page and
// the menu closed is `back`.
//
// The commands it registers: `togglemenu` (what ESCAPE does), `menu_main`, `menu_options`,
// `menu_quit`, `menu_screenshots`, `menu_servers`, `menu_demos`, `menu_games` (the menu opened on
// that page); the cvars `menu_look` (auto, classic, modern) and `fs_enhance_auto` (1: a game loaded
// is enhanced in the background at once). The game runs on under the menu; the keys go to it.
//
// ge:summary The main menu over the game: ESCAPE, the presses, the classic or modern look, enhance
// ge:keywords menu main-menu escape togglemenu menu_look classic modern look overlay pointer
// ge:keywords classic-enhance enhance job switches help-pages window shooters-edge press_key
// ge:keywords waiting-key rebind controls load-game take_load enhance_game fs_enhance_auto
// ge:keywords background-enhance take_ended screenshots gallery menu_screenshots set_screenshots
// ge:keywords server-browser join-a-game menu_servers servers demos menu_demos take_demo recipe
// ge:keywords select-game menu_games take_game games-page menu-sound menu-cue take_cue click
// ge:skill ui console classicenhance
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <deque>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "capture/gallery.hpp"
#include "classic/enhance_switches.hpp"
#if SE_CLASSIC_ENHANCE
#include "classicenhance/menu.hpp"
#include "classicenhance/progress.hpp"
#endif
#include "console/console.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/demos_page.hpp"
#include "shooters_edge/menu/gallery_page.hpp"
#include "shooters_edge/menu/games_page.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/menu_script.hpp"
#include "shooters_edge/menu/player_view.hpp"
#include "shooters_edge/menu/server_page.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"
#include "ui/menu_view.hpp"

namespace shooters_edge::menu {

// A run of classic enhance that ended (GameMenu::take_ended).
struct RunEnded {
  std::string said;    // "classic enhance: <game> enhanced", or stopped with the reason
  bool wrote = false;  // a stage ran and wrote to the cache
};

class GameMenu {  // NOLINT(clang-analyzer-optin.performance.Padding): fields by subject
 public:
  GameMenu();
  GameMenu(const GameMenu&) = delete;
  GameMenu& operator=(const GameMenu&) = delete;
  ~GameMenu();

  // Registers `menu_look`, the menu's commands, the classic-enhance switches and `r_quality`
  // (quality.hpp) on `con`, which must outlive the menu. `recipes` (the window's -recipes): a
  // recipe's commands too, `menu_press`, `menu_select`, `menu_list` and the console's `sleep`
  // (docs/console.md § Recipes); a player's window has none.
  void add_cvars(ge::console::Console& con, bool recipes = false);
  // A page that draws and reads its own rows is up (the server browser, the gallery, the demos,
  // the games, classic enhance). A recipe's `menu_select` and `menu_list` refuse it, except
  // classic enhance's pages, which are a menu of rows of their own (`recipe_menu`).
  bool on_own_page() const {
    return in_gallery_ || in_servers_ || in_demos_ || in_games_ || in_enhance_;
  }
  // `menu_attract`: the recordings a classic game plays behind its main menu ("auto" the game's
  // own, "" none).
  const std::string& attract() const { return attract_; }
  // The classic pictures (empty: the classic look is not offered).
  void set_art(ClassicArt art);
  // The menus' size the loaded game sets (ClassicArt::scale, kept across set_art).
  float& menu_scale() { return art_.scale; }
  const ClassicArt& art() const { return art_; }
  // LOAD GAME was pressed since the last call: the window shows the desktop's folder chooser.
  bool take_load() { return std::exchange(load_asked_, false); }
  // The folder picked was not loaded: `why` shown as LOAD GAME's hint until a game loads.
  void load_refused(std::string why);
  // The install the window has open (its folder; "" none): what ENHANCE enhances.
  void set_game(std::string basedir);
  const std::string& game() const { return game_; }
  // `fs_enhance_auto`: a game loaded is enhanced at once (never in a build without classic
  // enhance, SE_CLASSIC_ENHANCE 0, where `enhance_game` refuses).
  bool auto_enhance() const { return auto_; }
  // A run of the loaded install started (one of another install stopped first; one of this
  // install running is kept); with `watch` the menu, when open, shows it. False with the reason,
  // which the enhancing page shows too.
  bool enhance_game(bool watch, std::string* error);
#if SE_CLASSIC_ENHANCE
  // The run, null before the first.
  const ge::classicenhance::EnhanceJob* job() const { return job_.get(); }
#endif
  // Once, after a run ended (finished, failed or cancelled): its line for the console and whether a
  // stage wrote to the cache (the world is drawn again from it). Never in a build without classic
  // enhance.
  std::optional<RunEnded> take_ended();

  bool open() const { return open_; }
  // A command (`togglemenu`, `pushmenu`, a page's `menu_<page>`) opens or turns a page on the next
  // `update`: the window reads the save slots' lines again first, as for ESCAPE.
  bool toggling() const { return toggle_; }
  // Opens on `page` (refreshed from `host`), or closes.
  void show(Host& host, std::string_view page = "main");
  void hide();

  // One frame: `escape` pressed while the menu is closed opens it (so does `togglemenu`); while it
  // is open the presses in `in` (Escape is its `back`) drive it. `dt` steps the animations.
  void update(const ge::ui::MenuInput& in, bool escape, Host& host, double dt);
  // The menu over a `width` x `height` frame; `t` turns the classic cursor.
  void draw(ge::ui::DrawList& list, int width, int height, double t);

  // CUSTOMIZE CONTROLS waits for a key (a row was pressed): the window hands it every key, mouse
  // button and wheel turn that goes down, by its bind name, to `press_key`, and none of its
  // presses to `update`. `escape` stops waiting, `backspace` and `del` clear the move's keys, any
  // other binds it (the frame the row was pressed on is skipped, so its own ENTER binds nothing).
  bool waiting_key() const { return !waiting_.empty(); }
  void press_key(std::string_view key, Host& host);

  // The folder the game's screenshots are written to: what OPTIONS ▸ SCREENSHOTS shows.
  void set_screenshots(std::string dir) { gallery_.set_dir(std::move(dir)); }
  ge::capture::Gallery& gallery() { return gallery_; }
  GalleryPage& gallery_page() { return gallery_page_; }
  // Whether the screenshots page is the one up.
  bool in_gallery() const { return in_gallery_; }
  // OPTIONS ▸ SERVER SETTINGS (server_page.hpp): its pages live in `main()`, filled from the
  // host's sheet.
  ServerPage& server_page() { return server_page_; }
  // The server browser (JOIN A GAME), and whether it is the page up.
  ServersPage& servers() { return servers_; }
  bool in_servers() const { return in_servers_; }
  // The demos page (DEMOS), whether it is the page up, and the demo it asked to play since the
  // last call ("" none): the window plays it.
  DemosPage& demos() { return demos_; }
  bool in_demos() const { return in_demos_; }
  std::string take_demo() { return std::exchange(demo_ask_, std::string()); }
  // SELECT GAME (games_page.hpp), whether it is the page up, and what it asked for since the last
  // call: a game's install to open (`install` set), or the folder chooser (`browse`).
  struct GameAsk {
    bool asked = false;
    bool browse = false;
    std::string id;       // the game picked, "" for FIND ANOTHER INSTALL
    std::string install;  // the install to open
    std::string pack;     // a mission pack's folder to play over it, "" the game itself
  };
  GamesPage& games() { return games_; }
  bool in_games() const { return in_games_; }
  GameAsk take_game() { return std::exchange(game_ask_, GameAsk{}); }

  // The sound this frame's presses (and opening or closing) made since the last call; none after.
  ge::ui::MenuCue take_cue() { return std::exchange(cue_, ge::ui::MenuCue::none); }

  // The next draw settles every animation where it is going (a lab's still).
  void settle() { settle_ = true; }
  // The look the menu draws in now.
  bool classic() const;
  // Whether classic-enhance's menu is the one up.
  bool in_enhance() const { return in_enhance_; }
  ge::ui::Menu& main() { return main_; }
  // The game's own menu (its adapter's `menu`) in place of Quake's: the pages rebuilt. With
  // `files` and `menu_script` on, the table's menu script found there is read over it
  // (menu_script.hpp) and what it could not use told in the console. The host's `table` must
  // name the table returned.
  const MenuTable& set_table(const MenuTable& table, const ge::vfs::SearchPath* files = nullptr);
  ge::ui::Menu& enhance() { return enhance_; }
  // The setup page's live figure (player_view.hpp) and where it was drawn last (screen px).
  PlayerView& figure() { return figure_; }
  const ge::ui::Rect& figure_box() const { return figure_box_; }
  const ge::ui::Rect& swatches() const { return swatches_; }
  int help_page() const { return help_page_; }
  // What the layout drawn last found wrong (layout_problems or classic_problems).
  const std::vector<std::string>& problems() const { return problems_; }

 private:
#if SE_CLASSIC_ENHANCE
  // The run's board, or a failed one saying why the last run did not start.
  ge::classicenhance::BoardView board() const;
#endif
  void watch_enhancing();
  void refresh_main(const Host& host);
  void apply_enhance(const ge::ui::MenuEvent& e, Host& host);
  void update_figure(const ge::ui::MenuInput& in, const Host& host, double dt);
  void draw_figure(ge::ui::DrawList& list);
  void show_gallery();
  void update_gallery(const ge::ui::MenuInput& in, Host& host);
  void show_servers();
  void update_servers(const ge::ui::MenuInput& in, Host& host);
  void show_demos();
  void update_demos(const ge::ui::MenuInput& in, Host& host);
  void show_games();
  void update_games(const ge::ui::MenuInput& in, Host& host);

  ge::console::Console* con_ = nullptr;
  std::string look_ = "auto";
  ClassicArt art_;
  ge::ui::Menu main_;
  ge::ui::MenuView view_;
  ge::ui::MenuStyle style_;
  std::vector<ge::ui::Rect> hits_;  // the last layout's rows, for the pointer
  PlayerView figure_;
  ge::ui::Rect figure_box_, swatches_;  // the setup page's figure and colour picker, last drawn
  std::vector<std::string> problems_;
  // A recipe's presses (`menu_press`, `menu_select`), one a frame, ahead of the real keys.
  std::deque<ge::ui::MenuInput> pressed_;
  bool open_ = false;
  ge::ui::MenuCue cue_ = ge::ui::MenuCue::none;  // the sound not yet taken
  void cue(ge::ui::MenuCue c) { cue_ = ge::ui::louder(cue_, c); }
  bool toggle_ = false;
  bool settle_ = false;
  std::string toggle_page_ = "main";  // the page a command opens
  bool toggle_open_ = false;          // pushmenu: opened even when the menu is up at the root
  int pending_ = 0;                   // 1: popmenu (one page back), 2: forcemenuoff
  int help_page_ = 0;
  // Quake's quit box (main_menu.hpp's quit_joke): whether it was up last frame, the joke it shows
  // (-1: the shell's own question) and the stream that picks one each time it opens.
  bool quit_up_ = false;
  int quit_joke_ = -1;
  uint32_t quit_seed_ = 0;
  void dress_quit(const Host& host);
  double dt_ = 1.0 / 60;  // the last frame's, s
  // How long ESCAPE has been held since it put a screen of the rules away, s (-1: not held): at
  // kEscapeHold, a key's first repeat, the in-game page opens.
  double escape_hold_ = -1;
  static constexpr double kEscapeHold = 0.5;

  const MenuTable* table_ = &classic_menu();  // the pages built (set_table)
  std::unique_ptr<ScriptMenu> script_;        // the game's menu script read over it
  bool use_script_ = true;                    // menu_script
  std::string waiting_page_;                  // the page of the key row waiting
  std::string waiting_;                       // the CUSTOMIZE CONTROLS row waiting for a key, or ""
  bool waiting_fresh_ = false;                // it started this frame
  std::string bind_key_;  // a recipe's key for the row waiting (`menu_bind`), given next frame

  bool in_enhance_ = false;
  ge::classic::Switches switches_;
  bool auto_ = SE_CLASSIC_ENHANCE != 0;  // fs_enhance_auto
  bool load_asked_ = false;              // LOAD GAME pressed, the window not told yet
  std::string game_;                     // the install loaded
  std::string attract_;                  // menu_attract
  std::string load_note_;                // why the last folder picked was not loaded
  std::string job_game_;                 // the install the run is of
  std::string start_error_;              // why the last run did not start
  bool job_live_ = false;                // a run started and its end not taken
  int pack_ = 0;                         // the classic-enhance menu's pack choice (one: the game)
  ge::ui::Menu enhance_;
#if SE_CLASSIC_ENHANCE
  std::unique_ptr<ge::classicenhance::EnhanceJob> job_;
#endif
  std::vector<ge::ui::Image> thumbs_;

  ge::capture::Gallery gallery_;
  GalleryPage gallery_page_;
  ServersPage servers_;
  DemosPage demos_;
  std::string demo_ask_;  // the demo picked, the window not told yet
  GamesPage games_;
  GameAsk game_ask_;  // SELECT GAME's pick, the window not told yet
  ServerPage server_page_;
  uint32_t sheet_seen_ = 0;  // the sheet's revision the server pages were last filled from
  void fill_server(const Host& host);
  bool in_gallery_ = false;
  bool in_servers_ = false;
  bool in_demos_ = false;
  bool in_games_ = false;
};

}  // namespace shooters_edge::menu
