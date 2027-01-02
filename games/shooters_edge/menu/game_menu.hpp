// THE MENU OVER THE GAME: what the window holds to open the main menu with ESCAPE, drive it with
// the player's presses, and draw it over the world each frame, in one of two looks:
//
// - **classic**: the pack's own pictures (classic_view.hpp), when the packs on the search path
//   carry the classic menu's art (classic_art.hpp), or the game's own look (own_look.hpp);
// - **modern**: Shooter's Edge's own, the engine's menu view (ui/menu_view.hpp) over the darkened
//   game, the game's name at the top of the column, the dimmed rows' reason in the footer: with
//   `cr_menu se` (client/remix/remix.hpp) in any game, and where the packs carry no menu pictures.
//
// Classic enhance has no page of its own: a game loaded is enhanced in the background when
// `fs_enhance_auto` is on (the default), or when the player types `enhance` (`enhance_game`), and
// the window draws the world again from the cache as each part is made (`take_enhanced`). Its
// settings are the console's; the VIDEO page's QUALITY sets them all at once (quality.hpp).
//
// OPTIONS ▸ SCREENSHOTS shows the screenshots F12 took (the engine's page over its gallery,
// capture/gallery_page.hpp and capture/gallery.hpp): the window names their folder with
// `set_screenshots`; the arrows and the pointer move through them, ENTER views one, DELETE (or
// BACKSPACE, a Mac's delete) asks to delete it, ESCAPE goes back to OPTIONS. It keeps the modern
// look in both looks.
//
// MULTIPLAYER ▸ JOIN A GAME shows the server browser (servers_page.hpp, the engine's page):
// the window hands it the game's protocol, ports, filters and the loaded install's masters in
// `servers().game` (net/game_browse.hpp); ENTER on a server runs
// `connect <address>` and closes the menu, R or F5 refreshes, ESCAPE goes back to MULTIPLAYER. In
// the classic look it is drawn in the game's own glyph sheet (classic_pages.hpp).
//
// DEMOS (on the root) shows the engine's recordings page (replay/recordings_page.hpp): what the
// page needs of the game (its library, its check of a picked file, its stories, films and map
// pictures) is asked for each time it opens (`set_demos`, client/demos/demo_library.hpp), the
// window opens the folder chooser it asks for, and a demo that passes the check is handed back by
// `take_demo` and the menu closes, the window playing it as `playdemo` does. It is written in the
// letters the loaded game's look lends (own_look.hpp's `letters`, or its glyph sheet).
//
// SELECT GAME (the root's first row) shows the games page (games_page.hpp): the window hands it the
// games and their installs (`games().set_lister`); a game picked comes back by `take_game`, its
// install to open or the folder chooser to show, and a folder that did not load comes back to its
// footer through `load_refused`. In the classic look it is drawn in the game's own glyph sheet.
// THE SOUNDS: each frame's presses leave one cue (ui/menu.hpp's `MenuCue`) the window plays from
// the game's own recordings (client/sound/menu_sound.hpp): the menu opened (Escape, `togglemenu`)
// or a page or item entered is `enter`; the focus moved, or a page of the screenshots, servers,
// demos or help flipped, is `move`; a value changed or a key bound is `change`; back out of a page
// and the menu closed is `back`.
//
// The commands it registers: `togglemenu` (what ESCAPE does), `menu_main`, `menu_options`,
// `menu_quit`, `menu_screenshots`, `menu_servers`, `menu_demos`, `menu_games` (the menu opened on
// that page), `menu_own` (the game's own screen, own_screen.hpp) and `enhance`; the cvar
// `fs_enhance_auto` (1: a game loaded is enhanced in the
// background at once). The game runs on under the menu; the keys go to it.
//
// ge:summary The main menu over the game: ESCAPE, the presses, the classic or modern look, enhance
// ge:keywords menu main-menu escape togglemenu cr_menu classic modern look overlay pointer
// ge:keywords classic-enhance enhance job switches help-pages window shooters-edge press_key
// ge:keywords waiting-key rebind controls enhance_game fs_enhance_auto hold_level_zero
// ge:keywords background-enhance take_enhanced screenshots gallery menu_screenshots set_screenshots
// ge:keywords server-browser join-a-game menu_servers servers demos menu_demos take_demo recipe
// ge:keywords select-game menu_games take_game games-page menu-sound menu-cue take_cue click
// ge:keywords menu_own own-screen
// ge:skill ui console enhance
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "capture/gallery.hpp"
#include "capture/gallery_page.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"
#if SE_CLASSIC_ENHANCE
#include "shooters_edge/enhance/queue.hpp"
#endif
#include "console/console.hpp"
#include "replay/recordings_page.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/crosshair_page.hpp"
#include "shooters_edge/menu/games_page.hpp"
#include "shooters_edge/menu/hosted_menus.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/menu_script.hpp"
#include "shooters_edge/menu/mic_page.hpp"
#include "shooters_edge/menu/modern/modern_menu.hpp"
#include "shooters_edge/menu/own_look.hpp"
#include "shooters_edge/menu/own_screen.hpp"
#include "shooters_edge/menu/player_view.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "shooters_edge/menu/question_page.hpp"
#include "shooters_edge/menu/save_pictures.hpp"
#include "shooters_edge/menu/screen_page.hpp"
#include "shooters_edge/menu/server_page.hpp"
#include "shooters_edge/menu/servers_page.hpp"
#include "shooters_edge/menu/stream_page.hpp"
#include "ui/draw.hpp"
#include "ui/menu.hpp"
#include "ui/menu_options.hpp"
#include "ui/menu_view.hpp"

namespace shooters_edge::menu {

// What classic enhance has made since it was last asked (GameMenu::take_enhanced).
struct Enhanced {
  std::string said;       // a line for the console, or "": a game done, or one stopped and why
  bool pictures = false;  // the 2D pictures of the game or of one it borrows from: read them again
  bool world = false;     // what the world is drawn or heard with: make it again
};

// Another game the played one wears something of (client/remix/remix_borrowed.hpp).
struct BorrowedGame {
  std::string install;
  std::string name;     // the game in the player's words
  bool things = false;  // more than its menu, its letters and its marks on the screen
  bool map = false;     // the map played is one of its own
};

class GameMenu {  // NOLINT(clang-analyzer-optin.performance.Padding): fields by subject
 public:
  GameMenu();
  GameMenu(const GameMenu&) = delete;
  GameMenu& operator=(const GameMenu&) = delete;
  ~GameMenu();

  // Registers the menu's commands, the classic-enhance switches and `r_quality`
  // (quality.hpp) on `con`, which must outlive the menu. `recipes` (the window's -recipes): a
  // recipe's commands too, `menu_press`, `menu_select`, `menu_list` and the console's `sleep`
  // (docs/console.md § Recipes); a player's window has none.
  void add_cvars(ge::console::Console& con, bool recipes = false);
  // A page that draws and reads its own rows is up (the server browser, the gallery, the demos,
  // the games). A recipe's `menu_select` and `menu_list` refuse it.
  bool on_own_page() const { return in_gallery_ || in_servers_ || in_demos_ || in_games_; }
  // `menu_attract`: the recordings a classic game plays behind its main menu ("auto" the game's
  // own, "" none).
  const std::string& attract() const { return attract_; }
  // The classic pictures (empty: the classic look is not offered).
  void set_art(ClassicArt art);
  // Classic-enhance's copies for the game's own look (menu/own_look.hpp), whose pictures are read
  // again with them; an empty one: the pack's own.
  void set_upgrade(PictureUpgrade upgrade);
  // Another game's own look worn over this game's pages (classic remix's `cr_menu`), or taken off
  // (an empty one).
  void wear(WornLook look) { worn_ = std::move(look); }
  // The mouse pointers the menu's game offers, read with its pictures (pointers.hpp).
  void set_pointers(PointerSet pointers) {
    pointers_ = std::move(pointers);
    pointers_read_++;
  }
  const PointerSet& pointers() const { return pointers_; }
  int pointers_read() const { return pointers_read_; }  // moves each time they are read
  // The one `m_pointer` asks for; null: the one the game was made with.
  const OfferedPointer* pointer() const { return pointer_at(pointers_.offered, pointer_); }
  // The menus' size the loaded game sets (ClassicArt::scale, kept across set_art).
  float& menu_scale() { return art_.scale; }
  const ClassicArt& art() const { return art_; }
  // The folder picked was not loaded: `why` shown on SELECT GAME's page.
  void load_refused(std::string why);
  // The install the window has open (its folder; "" none): what `enhance` enhances.
  void set_game(std::string basedir);
  const std::string& game() const { return game_; }
  // The other games it wears something of: enhanced with it, from here on.
  void set_borrowed(std::vector<BorrowedGame> borrowed);
  // `fs_enhance_auto`: a game loaded is enhanced at once, whichever game it is (never in a build
  // without classic enhance, SE_CLASSIC_ENHANCE 0, where `enhance_game` refuses).
  bool auto_enhance() const { return auto_ && enhances(); }
  // Whether the game loaded is one classic enhance reads: a game of one named archive is not yet.
  bool enhances() const;
  std::string game_name() const;  // the loaded game in the player's words
  // `r_quality auto`'s state: the window hands it each drawn frame's GPU span
  // (`quality_auto_frame`).
  QualityAuto& quality_auto() { return quality_auto_; }
  // The loaded install enhanced, and what it borrows from other games
  // (enhance/queue.hpp says in which order); a run already on it goes on. False with the
  // reason.
  bool enhance_game(std::string* error);
#if SE_CLASSIC_ENHANCE
  // The run, null before the first.
  const ge::enhance::EnhanceJob* job() const { return enhancing_->job(); }
#endif
  // Whether the install, or what it borrows, is still being enhanced, and how often that ended with
  // something new for the world (enhance/queue.hpp); never in a build without classic enhance.
  bool enhancing() const;
  int enhanced_rounds() const;
  // What was made since the last call, asked each frame; nothing in a build without classic
  // enhance.
  std::optional<Enhanced> take_enhanced();

  bool open() const { return open_; }
  // A command (`togglemenu`, `pushmenu`, a page's `menu_<page>`) opens or turns a page on the next
  // `update`: the window reads the save slots' lines again first, as for ESCAPE.
  bool toggling() const { return toggle_; }
  // Opens on `page` (refreshed from `host`), or closes.
  void show(Host& host, std::string_view page = "main");
  void hide();
  // THE FIRST RUN: the window found no game this build plays, so the menu opens on SELECT GAME (in
  // one game's build, GAME FOLDER), `note` under its rows saying what to pick. ESCAPE goes back to
  // the main menu, where the row opens the page again.
  void show_setup(Host& host, std::string note);
  // A question of the window's (question_page.hpp), over whatever is up; its answer, once ("" none
  // yet).
  void ask(Host& host, Question question);
  void tell_question(std::vector<std::string> lines) {  // the lines of the one up, told anew
    question_page_.tell(main_, std::move(lines));
  }
  bool asking() const { return question_page_.asked(); }
  std::string take_answer() { return question_page_.take_answer(); }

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
  // A row that takes words has the focus: the window turns its text input on and hands the
  // letters typed (menu_typing.hpp), which then move nothing.
  bool wants_text() const {
    if (in_demos_) return open_ && !theirs_ && demos_.typing();
    if (in_servers_) return open_ && !theirs_ && servers_.wants_text();
    return open_ && !theirs_ && !on_own_page() && waiting_.empty() && main_.wants_text();
  }

  // The folder the game's screenshots are written to: what OPTIONS ▸ SCREENSHOTS shows.
  void set_screenshots(std::string dir) { gallery_.set_dir(std::move(dir)); }
  ge::capture::Gallery& gallery() { return gallery_; }
  ge::capture::ScreenshotGallery& gallery_page() { return gallery_page_; }
  // Whether the screenshots page is the one up.
  bool in_gallery() const { return in_gallery_; }
  // OPTIONS ▸ SERVER SETTINGS (server_page.hpp): its pages live in `main()`, filled from the
  // host's sheet.
  ServerPage& server_page() { return server_page_; }
  // OPTIONS ▸ STREAMING (stream_page.hpp), filled from the window's desk each frame it is up.
  // The window's screen, for the modern menu's video page (screen_page.hpp); it outlives the menu.
  void set_screen(ge::ui::ScreenDesk* desk);
  // The player's microphone, for its audio page (mic_page.hpp); it outlives the menu too.
  void set_microphone(ge::ui::MicDesk* desk);
  StreamPage& stream_page() { return stream_page_; }
  // The server browser (JOIN A GAME), and whether it is the page up.
  ServersPage& servers() { return servers_; }
  bool in_servers() const { return in_servers_; }
  // The recordings page (DEMOS), what it is opened with, whether it is the page up, and the demo it
  // asked to play since the last call ("" none): the window plays it.
  ge::replay::RecordingsPage& demos() { return demos_; }
  void set_demos(std::function<ge::replay::RecordingsSetup()> with) {
    demos_with_ = std::move(with);
    demos_stand_ = false;
  }
  // Keys only a long list reads, set before `update` and gone after it.
  struct ListKeys {
    bool tab = false, page_up = false, page_down = false, home = false, end = false;
    int wheel = 0;  // rows down
  };
  void set_list_keys(const ListKeys& keys) { list_keys_ = keys; }
  bool in_demos() const { return in_demos_; }
  std::string take_demo() { return std::exchange(demo_ask_, std::string()); }
  // Where the demo taken begins, and through whose eyes (its highlights, its players).
  ge::replay::RecordingStart take_demo_start() { return std::exchange(demo_start_, {}); }
  // It and the other files of its match, it first.
  std::vector<ge::replay::RecordingFacts> take_demo_copies() {
    return std::exchange(demo_copies_, {});
  }
  // DEMOS asked for a folder of the player's since the last call: the window opens the system's
  // chooser and hands its answer to `demos().folder_picked`.
  bool take_demo_folder() { return std::exchange(demo_folder_ask_, false); }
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
  const GamesPage& games() const { return games_; }
  bool in_games() const { return in_games_; }
  GameAsk take_game() { return std::exchange(game_ask_, GameAsk{}); }

  // The sound this frame's presses (and opening or closing) made since the last call; none after.
  ge::ui::MenuCue take_cue() { return std::exchange(cue_, ge::ui::MenuCue::none); }
  // A row that cannot be used was pressed since the last call (a game's own buzz).
  bool take_blocked() { return std::exchange(blocked_, false); }

  // The next draw settles every animation where it is going (a lab's still).
  void settle() { settle_ = true; }
  // The look the menu draws in now.
  bool classic() const;
  // The game's own look is up (own_look.hpp): its pictures loaded and `cr_menu` not `se`.
  // Another game's worn over the pages (`wear`) is one; the game's own stands aside for it, and for
  // another game's classic set (`ClassicArt::worn`).
  bool own() const { return look_art() != nullptr && !ours(); }
  // `cr_menu se`: Shooter's Edge's own menus in the played game's place, a mod's own among them.
  bool ours() const;
  // Whether the page up is a picture the game alone draws (`ClassicPages::roll_page`).
  bool roll_page() const;
  // The look draws its own mouse pointer over the page up (the window hides the system's).
  bool draws_pointer() const;
  // The glyph sheet the list pages are written in: the classic set's, the own look's, or null.
  const ClassicArt* list_art() const;
  // Black under a list page in the own look out of a level, where the look's own pages are black.
  void own_backdrop(ge::ui::DrawList& list, int width, int height) const;
  // What every page of a look with pictures of its own is drawn by: the window and the size.
  OwnLookFrame own_frame(int width, int height, double t) const;
  ge::ui::Menu& main() { return main_; }
  // The game's own menu (its adapter's `menu`) in place of Quake's: the pages rebuilt. With
  // `files` and `menu_script` on, the table's menu script found there is read over it
  // (menu_script.hpp) and what it could not use told in the console. The host's `table` must
  // name the table returned.
  const MenuTable& set_table(const MenuTable& table, const ge::vfs::SearchPath* files = nullptr);
  // The same over the game's files as the content layer reads them (kept): a mod's own menus
  // (hosted_menus.hpp) start too when the table has the hook.
  const MenuTable& set_table(const MenuTable& table,
                             const ge::classic::content::SearchPath& files) {
    game_files_ = &files;
    return set_table(table, &files.vfs);
  }
  // A mod's own menus run in place of the pages.
  bool hosted() const { return hosted_ != nullptr; }
  // The sounds a picked row (Entry::sound), a mod's own menus or the game's own screen started
  // since the last call (hosted_menus.hpp, own_screen.hpp); none after.
  std::vector<std::string> take_hosted_sounds();
  // The game's own screen is up (own_screen.hpp).
  bool own_screen_up() const { return own_screen_ != nullptr; }
  // SELECT GAME on the root, or not (one game's own build has none: profiles/built_games.hpp).
  void set_select_game(bool on);
  // The setup page's live figure (player_view.hpp) and where it was drawn last (screen px).
  PlayerView& figure() { return figure_; }
  const ge::ui::Rect& figure_box() const { return figure_box_; }
  const ge::ui::Rect& swatches() const { return swatches_; }
  int help_page() const { return help_page_; }
  // What the layout drawn last found wrong (layout_problems or classic_problems).
  const std::vector<std::string>& problems() const { return problems_; }

 private:
  void refresh_main(const Host& host);
  void update_figure(const ge::ui::MenuInput& in, const Host& host, double dt);
  void draw_figure(ge::ui::DrawList& list);
  // The focused save's picture in the room a page of the classic set leaves, outside classic mode.
  void draw_save_picture(ge::ui::DrawList& list, int width, int height) const;
  void show_gallery();
  void update_gallery(const ge::ui::MenuInput& in, Host& host);
  void show_servers();
  void update_page(const ge::ui::MenuInput& real, bool escape, Host& host, double dt);
  void wait_for_place();
  void update_servers(const ge::ui::MenuInput& in, Host& host);
  void show_demos();
  void update_demos(const ge::ui::MenuInput& in, Host& host);
  void show_games();
  void open_own_screen();  // `menu_own`'s words made into the game's own screen
  void draw_page(ge::ui::DrawList& list, int width, int height, double t);
  void update_games(const ge::ui::MenuInput& in, Host& host);

  ge::console::Console* con_ = nullptr;
  ClassicArt art_;
  void load_own_art();
  const ge::vfs::SearchPath* own_files_ = nullptr;  // set_table's
  PictureUpgrade upgrade_;
  std::shared_ptr<const void> own_art_;  // the game's own look's pictures; null: it has none
  PointerSet pointers_;
  int pointers_read_ = 0;
  int pointer_ = 1;  // m_pointer
  WornLook worn_;    // another game's look worn in its place
  // The look the pages are drawn in while `own()`, and its pictures (null: none).
  // HELP as the classic set's pictures, turned by the arrows: whatever look the pages wear.
  bool help_pictures() const;
  const OwnLook* look_up() const;
  const void* look_art() const;
  bool in_level_ = false;                  // a level shows behind the menu (the last update's)
  float pointer_x_ = -1, pointer_y_ = -1;  // the mouse pointer, window px (the last update's)
  SavePictures save_pictures_;             // before `main_`, whose save rows point into it
  ge::ui::Menu main_;
  ge::ui::MenuView view_;
  ge::ui::MenuStyle style_;
  std::vector<ge::ui::Rect> hits_;  // the last layout's rows, for the pointer
  std::string shown_page_;          // the page drawn last, and the clock when it came up, s
  double shown_at_ = 0;
  PlayerView figure_;
  ge::ui::Rect figure_box_, swatches_;  // the setup page's figure and colour picker, last drawn
  std::vector<std::string> problems_;
  // A recipe's presses (`menu_press`, `menu_select`), one a frame, ahead of the real keys.
  std::deque<ge::ui::MenuInput> pressed_;
  bool open_ = false;
  ge::ui::MenuCue cue_ = ge::ui::MenuCue::none;  // the sound not yet taken
  bool blocked_ = false;                         // a dimmed row pressed, not yet taken
  std::vector<std::string> picked_sounds_;       // the picked rows' own sounds, not yet taken
  void cue(ge::ui::MenuCue c) { cue_ = ge::ui::louder(cue_, c); }
  bool toggle_ = false;
  bool settle_ = false;
  std::string_view first_page(const Host& host) const;
  std::string toggle_page_ = "main";  // the page a command opens; "": the one ESCAPE would
  bool toggle_open_ = false;          // pushmenu: opened even when the menu is up at the root
  int pending_ = 0;                   // 1: popmenu (one page back), 2: forcemenuoff
  int help_page_ = 0;
  const ge::hud::CrosshairSettings* crosshair_ = nullptr;  // the host's, for its row's preview
  // Quake's quit box (main_menu.hpp's quit_joke): whether it was up last frame, the joke it shows
  // (-1: the shell's own question) and the stream that picks one each time it opens.
  bool quit_up_ = false;
  int quit_joke_ = -1;
  uint32_t quit_seed_ = 0;
  void dress_quit(const Host& host);
  // The table's own classic pages (its look's `classic`), stamped on the art it draws with.
  const ClassicPages* own_classic_pages() const;
  double dt_ = 1.0 / 60;  // the last frame's, s
  // How long ESCAPE has been held since it put a screen of the rules away, s (-1: not held): at
  // kEscapeHold, a key's first repeat, the in-game page opens.
  double escape_hold_ = -1;
  static constexpr double kEscapeHold = 0.5;

  const MenuTable* table_ = &classic_menu();  // the pages built (pick_table)
  // THE MODERN MENU (`menu_modern`, modern/modern_menu.hpp): one tree in every game, in place of
  // the game's own pages where the game has its part of it. `own_table_` is the game's own.
  const MenuTable* own_table_ = table_;
  modern::ModernMenu modern_;
  bool modern_on_ = false;       // menu_modern: 1 once a console holds it (add_cvars)
  bool modern_built_ = false;    // what pick_table built last
  ge::ui::MenuOptions options_;  // menu_advanced
  modern::ModernMenu::Known known() const;
  // The pages the settings ask for: true when they were built anew, the pages up standing open.
  bool pick_table(bool anew = false);
  void build_main();  // `main_` of `table_`, with the rows that are in no table
  bool select_game_ = !profiles::one_game_build();  // SELECT GAME on the root
  std::vector<std::string> packs_;  // the mission packs installed beside the game (build_menu's)
  // The loaded game's install and the folders of its mission packs installed beside it, from
  // SELECT GAME's rows (`games_`'s lister).
  std::vector<std::string> installed_packs(std::string* id, std::string* install) const;
  // A root row's mission pack started over the game (Outcome::pack).
  void start_pack(std::string_view folder);
  std::unique_ptr<ScriptMenu> script_;  // the game's menu script read over it
  const ge::classic::content::SearchPath* game_files_ = nullptr;  // set_table's
  std::shared_ptr<void> hosted_;      // a mod's own menus started (hosted_menus.hpp), or null
  bool theirs_ = false;               // the page up is one of those menus', not ours
  std::shared_ptr<void> own_screen_;  // the game's own screen up (own_screen.hpp), or null
  std::string own_words_;             // `menu_own`'s words, for the next frame to open it with
  bool own_asked_ = false;
  bool use_script_ = true;      // menu_script
  std::string waiting_page_;    // the page of the key row waiting
  std::string waiting_;         // the CUSTOMIZE CONTROLS row waiting for a key, or ""
  bool waiting_fresh_ = false;  // it started this frame
  std::string bind_key_;  // a recipe's key for the row waiting (`menu_bind`), given next frame

  ge::classic::Switches switches_;
  bool auto_ = SE_CLASSIC_ENHANCE != 0;  // fs_enhance_auto
  QualityAuto quality_auto_;             // r_quality auto
  std::string game_;                     // the install loaded
  std::string attract_;                  // menu_attract
  std::vector<BorrowedGame> borrowed_;   // the other games worn
#if SE_CLASSIC_ENHANCE
  std::unique_ptr<ge::enhance::EnhanceQueue> enhancing_ =
      std::make_unique<ge::enhance::EnhanceQueue>();
#endif

  ge::capture::Gallery gallery_;
  ge::capture::ScreenshotGallery gallery_page_;
  ServersPage servers_;
  ge::replay::RecordingsPage demos_;
  std::function<ge::replay::RecordingsSetup()> demos_with_;
  ListKeys list_keys_;
  bool demos_stand_ = false;  // it was left for a demo it started
  LentCorners demo_corners_;  // the look's own buttons on the page, as last drawn
  std::string demo_ask_;      // the demo picked, the window not told yet
  ge::replay::RecordingStart demo_start_;
  std::vector<ge::replay::RecordingFacts> demo_copies_;
  bool demo_folder_ask_ = false;
  GamesPage games_;
  GameAsk game_ask_;  // SELECT GAME's pick, the window not told yet
  StreamPage stream_page_;
  ScreenPage screen_page_;
  MicPage mic_page_;
  CrosshairPage crosshair_page_;
  ServerPage server_page_;
  QuestionPage question_page_;
  uint32_t sheet_seen_ = 0;      // the sheet's revision the server pages were last filled from
  size_t server_maps_seen_ = 0;  // how many repository maps they were last filled with
  void fill_server(const Host& host);
  bool in_gallery_ = false;
  bool in_servers_ = false;
  bool in_demos_ = false;
  bool in_games_ = false;
};

}  // namespace shooters_edge::menu
