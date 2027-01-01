// SHOOTER'S EDGE'S MAIN MENU AS A MODEL: the pages the ESCAPE key opens over the game, laid out
// the way Quake's menu is (SINGLE PLAYER, MULTIPLAYER, OPTIONS, HELP, QUIT and the
// pages under them), on the engine's menu model (ui/menu.hpp). It holds no pixels: the modern look
// is the engine's menu view, the classic look is classic_view.hpp, and both draw this model.
//
// - **Every entry is wired to the console.** A setting is a cvar (the client's, or the listen
//   server's for NEW GAME's rules) read when the menu opens and written by a console line when the
//   player changes it, so the menu, the console and a config are one setting. An action is a
//   console line (`map start`, `toggleconsole`, `quit`).
// - **What the game cannot do yet is shown DIMMED** (shown, skipped by the focus). An entry names
//   what it needs (`Entry::needs`: a cvar or a command); it is dimmed while the console knows no
//   such name, so it lights up by itself the day the cvar or command is registered. An entry the
//   game has the name for but does nothing with (`Entry::built` false: the baseline mod reads no
//   `skill`) is dimmed with the reason in its hint.
// - **Events** (`apply_event`): a setting changed runs its line at once (the client's) or waits
//   for START (the server's rules, run as `sv <cvar> <value>` before the map); an action runs its
//   line and says whether the menu closes. The help pages and CUSTOMIZE CONTROLS' waiting for a
//   key are the game menu's (game_menu.hpp).
// - **CLASSIC ENHANCE** has one row, VIDEO's QUALITY (`r_quality`), built only when the module is;
//   its switches are the console's and the config's, never a page of the menu.
//
// ge:summary Shooter's Edge's main menu model: the classic pages, entries wired to cvars, dimming
// ge:keywords menu main-menu escape single-player multiplayer options help quit new-game setup
// ge:keywords video dimmed disabled cvar console-line needs togglemenu shooters-edge
// ge:keywords load-page save-page save-slots customize-controls controls bind_control bound_keys
// ge:keywords classic-enhanced graphics held-weapon gamma brightness load-game
// ge:keywords screenshots gallery demos demo-browser select-game ranked-game matchmaking
// ge:skill ui console
// ge:test tests/shooters_edge_menu_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "hud/crosshair.hpp"
#include "server/sheet.hpp"
#include "shooters_edge/menu/controls_page.hpp"
#include "shooters_edge/menu/pointers.hpp"
#include "shooters_edge/profiles/built_games.hpp"
#include "ui/menu.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::menu {

// What a setting writes.
enum class Target : uint8_t {
  none,    // an action or a heading: nothing stored
  client,  // a client cvar, set at once (`<cvar> <value>`)
  server,  // a listen server cvar, set by START (`sv <cvar> <value>`)
  // A hosting setting of the window's (`cl_bots`, `sv_lobby`, `sv_hostname`, `sv_password`): set
  // by START on the window (`<cvar> <value>`) before the map loads, or handed to the dedicated
  // server program under the same name. A text one (`field`) is typed in the console.
  host,
};

// One choice of a choice entry: the words shown and the value written.
struct Choice {
  std::string_view text = {};
  std::string_view value = {};
};

// A TAB ROW: an action whose id is this prefix and a page's id opens that page in place of the
// page up (a game's set of pages reached from each other, Quake III Arena's SYSTEM SETUP), so
// BACK leaves the whole set; a game's look may draw the set apart from the page's rows.
inline constexpr std::string_view kTabPrefix = "tab:";

// One row of the menu's table (main_menu.cpp, `kEntries`); its fields stay in the order the
// table's designated initializers read them.
struct Entry {                 // NOLINT(clang-analyzer-optin.performance.Padding)
  std::string_view page = {};  // the page it is on
  std::string_view id = {};    // the item's id; a setting's is its cvar
  std::string_view text = {};  // the words
  ge::ui::ItemKind kind = ge::ui::ItemKind::action;
  std::string_view hint = {};
  std::string_view opens = {};  // action: the page it opens
  std::string_view line = {};   // action: the console line it runs
  std::string_view needs = {};  // a cvar or command the console must know, or "" (always there)
  bool built = true;            // false: dimmed even when `needs` is known (the hint says why)
  bool closes = false;          // action: the menu closes after the line runs
  bool answers = false;         // action: a question's YES: its page closes after the line runs
  bool reversed =
      false;  // slider: shown 0..100 % from max (left) to min (right), as gamma brightens
  Target target = Target::none;
  std::span<const Choice> choices = {};  // choice
  double min = 0, max = 1, step = 0.1;   // slider
  std::string_view unit = {};            // slider
  // A toggle: the one bit of the cvar's number it reads and writes (-1 none); a choice: the
  // lowest of the bits that hold its value (as many as its highest value takes).
  int bit = -1;
  bool inverted = false;       // toggle: on writes 0 (or clears the bit)
  std::string_view bind = {};  // a key row: the command a key is bound to (shown as its keys)
  // A choice of video modes: `choices` (one: the windowed row) then each mode of the cvar this
  // names (`vid_modelist`, words apart), and the choice's number written (0 windowed, N mode N).
  std::string_view modes_from = {};
  // A text setting (`needs`): its value shown beside its words, typed in the console.
  bool field = false;
  // Dimmed while no classic game is open (`Host::game_open`): Shooter's Edge has no game of its
  // own, so there is nothing to play until SELECT GAME opens one.
  bool needs_game = false;
  // A text item: the words it starts with (a choice item with `choices`: the words of the one
  // picked first). An action's `line` may name a text item of its page as `{id}`, written out as
  // that item's words when the line runs (a choice item: the words picked, or the value of the
  // one picked when the row has `choices`); with one of them empty or dimmed the line is not run
  // and the page stays.
  std::string_view starts = {};
  // action: a sound it plays when picked, by its name in the game's sound folder ("" none)
  std::string_view sound = {};
  bool advanced = false;        // shown only in the Advanced menu (`menu_advanced`)
  std::string_view words = {};  // more words a search finds it by, split by spaces
  // A choice that stands for several settings at once: each choice's value is `<cvar> <value>`
  // pairs split by ';', the row shows the first choice whose every pair holds, and picking one
  // writes all of them. `needs` names the first, which holds and dims the row.
  bool pairs = false;
  // A choice whose setting may hold more than the choices offer (a number typed in the console):
  // a value none of them has is shown as it is, after them, and picking it writes nothing.
  bool open = false;
  double shows = 1;  // slider: the row's number is the setting's times this (100: a percentage)
};

// A page of a menu: its id and its title ("" for the root, which shows the game's own picture).
struct PageTitle {
  std::string_view id;
  std::string_view title;
};

// A GAME'S MAIN MENU: its pages in order and every page's rows. Each classic game has its own (its
// adapter hands it out: client/module/game_adapter.hpp's `menu`), so a game shows its own pages,
// its own modes (a game with no single-player campaign has no SINGLE PLAYER) and its own words. The
// shell's classic pages are `classic_menu()`, every game's fallback; Quake's table is them with its
// quit box and episodes (games/q1/menu/q1_menu.hpp).
struct Host;

// What the quit page asks, where no joke of the game's own stands in its box.
inline constexpr std::string_view kQuitQuestion = "LEAVE SHOOTER'S EDGE?";
// A game's quit box: four lines of 24 characters as the game shows them (a blank last line spaces).
inline constexpr size_t kQuitJokeLines = 4;
using QuitJoke = std::array<std::string_view, kQuitJokeLines>;

struct MenuTable {
  std::span<const PageTitle> pages;
  std::span<const Entry> entries;
  std::string_view empty_slot;      // the words of an empty save slot on LOAD and SAVE
  std::string_view in_level = {};   // the page ESCAPE opens in a level ("" the root)
  std::string_view script = {};     // the menu script the game reads over it (menu_script.hpp)
  const MenuTable* over = nullptr;  // a script's table: the game's table it was read over
  // The saves LOAD and SAVE list, a row each, in order ("" a gap); empty: no saves (slots_of).
  std::span<const std::string_view> load_slots = {};
  std::span<const std::string_view> save_slots = {};
  // How much of a save's line a slot row shows on the shell's own pages (`slot_text`); 0: the
  // shell's own width, `kSlotChars`.
  size_t slot_chars = 0;
  // The files a save's picture may be in, tried in order (save_pictures.hpp), from its slot and its
  // line: its own, then what stands in when the files hold none. Null: no pictures.
  std::vector<std::string> (*save_pictures)(std::string_view slot, std::string_view line) = nullptr;
  std::string_view game = {};  // whose table it is: the game module's id ("" the shell's own)
  // Its players are figures of their own under players/ (Quake II's): the player page shows one,
  // closes when the packs hold none, and its WEAPON row offers that game's weapons.
  bool own_figures = false;
  // How the player page's MODEL and SKIN rows read the game's figures and which setting they
  // write (figures.hpp); null: the figures under players/, written to `skin`.
  const struct FigureBook* figures = nullptr;
  bool lower_words = false;  // the server pages' words in lower case, as its own menus write them
  // The game's own menu look (own_look.hpp), drawn by its module: its packs' menu pictures, or
  // its pages each in their own place in the classic set's pictures (`OwnLook::classic`); null:
  // the shared layouts draw every page.
  const struct OwnLook* look = nullptr;
  // The game's own menu code, run in place of these pages when the loaded mod carries it
  // (hosted_menus.hpp); null: the pages always show.
  const struct HostedMenus* hosted = nullptr;
  // A screen of the game's own that `menu_own <words>` opens (own_screen.hpp; its report after a
  // single-player level); null: none.
  const struct OwnScreen* own_screen = nullptr;
  // Whether the hosting page offers `map` with its rows as they stand (a game whose maps are
  // made for some of its game types); null: every map. Asked again when a row of the page
  // changes.
  bool (*host_map)(const Host& host, std::string_view map, const ge::ui::Page& page) = nullptr;
  // A page's rows the game fills from its own files (a list of levels in tiers); null: none.
  // Called for every page when the menu is refreshed, and for a page when one of its rows that
  // writes no setting changes.
  void (*fill)(const Host& host, ge::ui::Page& page) = nullptr;
  // A row of the game's own pressed (a page of picks it keeps itself: Quake III Arena's SELECT
  // BOT) or changed (a row that sets another page's: its first GAME SERVER step's game type),
  // before the rows every game shares: true when the game took it.
  bool (*act)(const Host& host, ge::ui::Menu& menu, const ge::ui::MenuEvent& e) = nullptr;
  // The hosting page's rules of the game's own beyond its rows, handed to the game's own server
  // program with them at START (the bots seated by name once the map is up): each a setting and
  // its value, read off the menu's pages; null: none.
  std::vector<std::pair<std::string, std::string>> (*host_rules)(
      const Host& host, const ge::ui::Menu& menu) = nullptr;
  // CUSTOMIZE CONTROLS' moves in the game's own order and words (controls_page.hpp); empty: the
  // moves every game shares (`controls()`).
  std::span<const Control> controls = {};
  // THE MODERN MENU (modern/modern_menu.hpp, `menu_modern`): what this game adds to the pages
  // every game shares; null: it has none, and its own pages always show.
  const struct ModernParts* modern = nullptr;
  // This is a modern menu's table: the controls are one page under headings (`Control::tab`), and
  // the pages built here have their titles in the modern menu's letters.
  bool modern_tree = false;
  // The game's own menu sounds, under its sounds folder; null: the shell's
  // (client/sound/menu_sound.hpp).
  const struct MenuSoundNames* sounds = nullptr;
  // The game's own quit boxes (Quake's jokes), one picked at random each time QUIT opens in the
  // game's own look and kept while it stays open; Y quits, N or ESCAPE goes back, any other letter
  // is ignored. Empty: the shell's question.
  std::span<const QuitJoke> quit_jokes = {};
  // The game's episodes and levels the host page picks a map from, for the maps the packs hold
  // (episodes.hpp); null: none, EPISODE and LEVEL dimmed.
  std::vector<struct Episode> (*episodes)(std::span<const std::string> maps) = nullptr;
};
// A game's menu sounds: the focus moved, a row changed, a page opened or a row run, a page closed,
// and a row that cannot be used pressed ("" none).
struct MenuSoundNames {
  std::string_view move, change, enter, back, blocked;
};
// The game's own table `t` is, or was read over.
inline const MenuTable& game_table(const MenuTable& t) { return t.over != nullptr ? *t.over : t; }
// The moves CUSTOMIZE CONTROLS shows for `t`: its game's own, else the shared ones.
inline std::span<const Control> controls_of(const MenuTable& t) {
  const std::span<const Control> own = t.controls.empty() ? game_table(t).controls : t.controls;
  return own.empty() ? controls() : own;
}
// The shell's classic pages (an empty slot "--- UNUSED SLOT ---"): every game's fallback, and the
// pages Quake's table hands out (games/q1/menu/q1_menu.hpp); Quake II's is its module's
// (games/q2/menu/q2_pages.hpp).
const MenuTable& classic_menu();
// Every game a part of classic remix may be another's (OWN first): the choices a game's own table
// gives its SOUNDS row (`cr_sounds`) when its module pairs its sounds with Quake III Arena's too
// (client_module.hpp's `heard_as`); the shared row offers Quake's and Quake II's alone.
std::span<const Choice> remix_choices();

// The QUALITY row's levels, 0 to 10 (quality.hpp); both games' VIDEO pages show it, and CUSTOM
// beside them when the settings make none (main_menu.cpp's `quality_row`).
inline constexpr Choice kQualityChoices[] = {
    {"0 CLASSIC", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"},  {"5", "5"},
    {"6", "6"},         {"7", "7"}, {"8", "8"}, {"9", "9"}, {"10", "10"}};

// Quake's table, every page's rows in order.
std::span<const Entry> entries();
// The entry of `page` with `id` in `table`; null when none.
const Entry* find_entry(std::string_view page, std::string_view id,
                        const MenuTable& table = classic_menu());

// What the menu reads and drives: the client's console (its cvars, its commands, the lines run),
// the listen server's cvars (null when no server runs), the maps NEW GAME offers.
struct Host {
  ge::console::Console* console = nullptr;
  // Set while a page's `fill` runs on its rows read afresh from the settings (the page opening, a
  // refresh), not on a row the player changed (MenuTable::fill).
  mutable bool reading = false;
  const ge::console::Cvars* server = nullptr;
  std::vector<std::string> maps = {};  // map names, `start` first when the packs hold it
  // Each save's line, in the order of `slot_names(table)`: its title, "" for an empty slot.
  std::vector<std::string> saves = {};
  const MenuTable* table = nullptr;  // the game's menu (null: classic_menu())
  bool in_level = false;             // a level is being played (ESCAPE opens `in_level`)
  // Nothing is loaded in a game whose menu stays up (GameProfile::menu_stays): ESCAPE on its
  // first page does nothing, so the page never drops to show what is under it for a frame.
  bool stays = false;
  // `sebot` is installed beside the game (client/listen/bot_children.hpp): without it the rows that
  // ask for the shared bots (`cl_bots`) are dimmed.
  bool sebot = true;
  bool game_open = true;  // a classic game's folder is open (false: `needs_game` dims)
  // In a level, a screen of the rules is up (Quake II's help computer, scoreboard or inventory):
  // ESCAPE sends `putaway` to take it down and opens no menu; held on (`escape_held`, ESCAPE down
  // this frame) to its first repeat, it opens the in-game page after all.
  bool screen_up = false;
  bool escape_held = false;
  // The game's files (null: none): the player page's figures and skins (figures.hpp).
  const ge::vfs::SearchPath* files = nullptr;
  // The server settings pages' sheet (net/remote_sheet.hpp; null: none): what OPTIONS ▸
  // SERVER SETTINGS shows (server_page.hpp).
  const ge::server::SettingsSheet* sheet = nullptr;
  // The maps the joined server's map repositories offer (net/remote_sheet.hpp's `repo_maps`;
  // null: none): its map row offers them beside `maps`.
  const std::vector<std::string>* server_maps = nullptr;
  // The mouse pointers the menu's game offers (pointers.hpp; null: none), named on the `m_pointer`
  // row.
  const PointerSet* pointers = nullptr;
  // `r_quality auto` picks the level (quality.hpp), so the modern QUALITY row says so.
  bool quality_auto = false;
  // The player's crosshair (null: none): what the `r_crosshair` row's preview shows
  // (crosshair_preview.hpp).
  const ge::hud::CrosshairSettings* crosshair = nullptr;
  // The loaded game's palette (768 bytes; empty: it has none), which a crosshair's colour by number
  // means, and the system's clipboard, for the Crosshair page (crosshair_page.hpp); each may be
  // empty. `copy` is false when the text was not taken.
  std::function<std::vector<uint8_t>()> colours = {};
  std::function<bool(std::string_view)> copy = {};
  std::function<std::string()> paste = {};
  // One colour as the game's picture shows it with the settings as they are (brightness_row.hpp).
  std::function<void(float rgb[3])> tone = {};
};

// The command a key row binds: a CUSTOMIZE CONTROLS row's move or an entry's `bind`; "" none.
std::string_view bind_command(const MenuTable& table, std::string_view page, std::string_view item);

// The table `host` reads.
const MenuTable& table_of(const Host& host);

// The saves the LOAD (`load`) or SAVE page of `table`'s game lists, in order ("" a gap).
std::span<const std::string_view> slots_of(const MenuTable& table, bool load);
// Every save either page lists, once each, LOAD's first: what `Host::saves` follows.
std::vector<std::string> slot_names(const MenuTable& table);
inline constexpr std::string_view kEmptySlot = "- EMPTY -";
// A slot's line cut to what a row holds: the shell's classic label column (Quake II's too) and
// the modern look's slab on a phone (the title shortened before the kills are); a game's own
// width is its table's `slot_chars`.
inline constexpr size_t kSlotChars = 22;
inline constexpr size_t kSlotCharsModern = 28;

// Whether `name` is a cvar or a command of the console or a cvar of the server.
bool host_knows(const Host& host, std::string_view name);
// A cvar's value as text, the client's first; "" when neither has it.
std::string host_value(const Host& host, std::string_view name);

// The pages: `main` (the root: SELECT GAME, SINGLE PLAYER, MULTIPLAYER, DEMOS, OPTIONS, HELP,
// QUIT), `single`, `multi`, `host` (NEW GAME), `setup`, `ranked` (RANKED GAME: a duel looked for,
// the console for a two-on-two's duo, the queue left), `options`, `video` and its `weapon`,
// `help`, `quit`; the slot pages `load` and `save` (a row a
// save, its id the save's name: Quake's `s0`..`s11`, Quake II's autosave `save0`, a gap,
// `save1`..`save15` on LOAD and `save1`..`save15` on SAVE; then BACK; a slot activated runs `load
// <name>` or `save <name>` and closes the menu; an empty slot is dimmed on LOAD); and `controls`
// (CUSTOMIZE CONTROLS: a row `c<i>` a move of `controls()`, its value the keys bound to it).
// `select_game` false: one game's own build (profiles/built_games.hpp): no SELECT GAME on the root,
// and a GAME FOLDER row last on `options` opening the same page (it lists that game alone). A row
// of the root whose id is `pack_<folder>` (Quake III Arena's TEAM ARENA) is built only when `packs`
// holds that mission pack's folder: the pack is installed beside the game.
ge::ui::Menu build_menu(const MenuTable& table = classic_menu(),
                        bool select_game = !profiles::one_game_build(),
                        std::span<const std::string> packs = {});
// The mission pack's folder a root row starts (`pack_<folder>`), or "" for any other row.
std::string_view pack_row_folder(std::string_view page, std::string_view item);
// The text rows of `page` that are typed settings read again from their settings (the page
// opened); typed words are written by ENTER and when the page is left (`apply_event`).
void read_typed(ge::ui::Menu& menu, std::string_view page, const Host& host);

// The page up: its settings' rows read again from their settings, every frame, so a value the
// console, a bind or a refused press left is the one shown; a held setting's row is dimmed.
void read_settings(ge::ui::Menu& menu, const Host& host);

// Every entry's dimming and value read from the host (on opening, and after the console changed
// something); the NEW GAME map list rebuilt from `host.maps`. `hide_back`: the classic look, which
// has no BACK rows (Escape goes back), dims them so the focus skips them.
void refresh(ge::ui::Menu& menu, const Host& host, bool hide_back = false);

// How many of TEAMPLAY's words the host page offers with the packs' `maps`: off, no friendly fire
// and friendly fire; with Dissolution of Eternity's maps (r1m1) its tag, capture the flag, one flag
// and three team games too (teamplay 3 to 6).
size_t teamplay_choices(std::span<const std::string> maps);

// What an event asks of the game menu.
// `bind_key`: a CUSTOMIZE CONTROLS row was pressed; the game menu waits for the key (the event's
// item names the row). `screenshots`: OPTIONS ▸ SCREENSHOTS, the
// gallery's page shown (capture/gallery_page.hpp). `servers`: JOIN A GAME's browser. `demos`:
// DEMOS, the demos page (replay/recordings_page.hpp). `games`: SELECT GAME, the games page
// (games_page.hpp).
enum class Outcome : uint8_t {
  none,
  close,
  back_at_root,
  bind_key,
  screenshots,
  servers,
  demos,
  games,
  pack  // a root row that starts a mission pack over the game (`pack_row_folder`)
};

// One menu event applied: a client setting's line run, NEW GAME's START running the rules and the
// map, an action's line run. Returns whether the menu closes or opens something it owns.
Outcome apply_event(const ge::ui::MenuEvent& e, ge::ui::Menu& menu, Host& host);

// Each client setting the menu shows put back to its default, and every key to the game's layout
// where the console has `bind_defaults` (OPTIONS ▸ RESET TO DEFAULTS).
void reset_defaults(Host& host);
// Only `page`'s settings (the keys with the controls' page).
void reset_page(Host& host, std::string_view page);

}  // namespace shooters_edge::menu
