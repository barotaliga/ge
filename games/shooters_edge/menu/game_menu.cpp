// The main menu over the game: opening and closing, the presses, the two looks, and the loaded
// game's enhancing in the background (`enhance`, game_menu.hpp).
//
// ge:summary The main menu over the game: open, close, presses, the looks, background enhancing
// ge:keywords menu game-menu escape togglemenu menu_look draw update enhance job pointer
// ge:keywords pushmenu popmenu forcemenuoff
// ge:keywords enhance_game take_ended fs_enhance_auto screenshots gallery
// ge:skill ui console classicenhance
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/quality.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#if SE_CLASSIC_ENHANCE
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classicenhance/source.hpp"
#include "shooters_edge/classicenhance/switches.hpp"
#endif
#include "console/binds.hpp"
#include "console/cvar.hpp"
#include "core/output.hpp"
#include "core/prng.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;
#if SE_CLASSIC_ENHANCE
namespace ce = ge::classicenhance;
#endif

ui::MenuStyle modern_style() {
  ui::MenuStyle s;
  s.logo = "SHOOTER'S EDGE";
  s.help = "ENTER SELECT   ESC BACK";
  s.footer = "DIMMED: NOT IN THE GAME YET";
  s.accent = ui::hex(0xb5542a);
  s.accent_hi = ui::hex(0xd8703c);
  s.slab = ui::hex(0x15100c, 0.62f);
  return s;
}

}  // namespace

GameMenu::GameMenu() : main_(build_menu()), style_(modern_style()) {}

GameMenu::~GameMenu() = default;

void GameMenu::add_cvars(ge::console::Console& con, bool recipes) {
  con_ = &con;
  con.cvars().bind({.name = "menu_attract",
                    .fallback = "auto",
                    .flags = ge::console::kArchive,
                    .help = "The recordings a classic game plays in turn behind its main menu.",
                    .kind = ge::console::CvarKind::text,
                    .values = "auto: the game's own (the default); \"\": none, the title's night "
                              "sky; TEXT: these recordings, by name",
                    .related = "startdemos"},
                   &attract_);
  con.cvars().bind({.name = "menu_lobby_scale",
                    .fallback = "0",
                    .flags = ge::console::kArchive,
                    .help = "How large the lobby is drawn in the game's own look.",
                    .min = 0,
                    .max = 10,
                    .values = "0: by the window, a quarter smaller than the menu (the default); "
                              "1..10: that many times the game's own size",
                    .related = "menu_look"},
                   &art_.lobby_scale);
  con.cvars().bind({.name = "hud_scores_scale",
                    .fallback = "0",
                    .flags = ge::console::kArchive,
                    .help = "How large the scoreboard and the level's end are drawn in the "
                            "game's own look.",
                    .min = 0,
                    .max = 10,
                    .values = "0: as large as fits the window (the default); 1..10: that many "
                              "times the game's own size",
                    .related = "hud_scale"},
                   &art_.scores_scale);
  con.cvars().bind({.name = "menu_look",
                    .fallback = "auto",
                    .flags = ge::console::kArchive,
                    .help = "The main menu's look.",
                    .kind = ge::console::CvarKind::text,
                    .values = "auto: the pack's own pictures when the packs have them (the "
                              "default); classic: the pack's; modern: ours",
                    .related = "menu_lobby_scale cr_menu"},
                   &look_);
  con.cvars().bind({.name = "menu_script",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "Whether a game's menu script (Quake II's q2pro.menu) changes its "
                            "pages, read when the game loads.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: the game's own pages; 1: the script's pages over them (the "
                              "default)",
                    .related = "menu_look"},
                   &use_script_);
#if SE_CLASSIC_ENHANCE
  con.cvars().bind({.name = "fs_enhance_auto",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "Whether a game loaded from SELECT GAME or basedir is enhanced in the "
                            "background at once.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: only when you type enhance; 1: at once (the default)",
                    .related = "r_enhance"},
                   &auto_);
  // The picture's switches too (shooters_edge/classic/app/look.cpp registers them first): one
  // setting each, so a cfg's or the console's switch line reaches the menu's and the bake's copy as
  // well.
  ge::classic::bind_switches(con.cvars(), &switches_, ge::console::Overlap::same);
  add_quality(con, &quality_auto_);  // r_quality 0..10 and auto over the picture's cvars, the VIDEO
                                     // page's QUALITY row
  con.add_command("enhance",
                  "enhance: Enhances the loaded game's packs in the background, stage by stage "
                  "(a stage already done is skipped); the console says when it is done.",
                  [this](ge::console::Console& c, const ge::console::Args&) {
                    std::string why;
                    if (!enhance_game(&why)) {
                      c.print("enhance: " + why);
                      return;
                    }
                    c.print("Enhancing " + game_ + " in the background.");
                  });
  con.set_command_related("enhance", "fs_enhance_auto r_quality r_enhance");
#else
  hold_level_zero(
      con);  // no classic enhance: the picture is r_quality 0's, as the game first looked
#endif
  using CArgs = ge::console::Args;
  using Con = ge::console::Console;
  const auto opener = [this](std::string_view page) {  // a page's id, a literal
    return [this, page](Con&, const CArgs&) {
      toggle_ = true;
      toggle_page_ = page;
    };
  };
  con.add_command("togglemenu", "togglemenu: Opens or closes the main menu. The same as Escape.",
                  opener("main"));
  con.set_command_related("togglemenu", "menu_main popmenu");
  con.add_command("menu_main", "menu_main: Opens the main menu at its first page.", opener("main"));
  con.set_command_related("menu_main", "togglemenu");
  con.add_command("menu_options", "menu_options: Opens the main menu at OPTIONS.",
                  opener("options"));
  con.set_command_related("menu_options", "menu_video menu_keys");
  con.add_command("menu_quit", "menu_quit: Opens the main menu at QUIT.", opener("quit"));
  con.set_command_related("menu_quit", "quit");
  con.add_command("menu_help", "menu_help: Opens the main menu at HELP.", opener("help"));
  con.set_command_related("menu_help", "help");
  // Quake's own words for the other pages (and Quake II's where they share one).
  con.add_command("menu_singleplayer", "menu_singleplayer: Opens the main menu at SINGLE PLAYER.",
                  opener("single"));
  con.set_command_related("menu_singleplayer", "newgame");
  con.add_command("menu_load", "menu_load: Opens the main menu at LOAD.", opener("load"));
  con.set_command_related("menu_load", "load");
  con.add_command("menu_save", "menu_save: Opens the main menu at SAVE.", opener("save"));
  con.set_command_related("menu_save", "save");
  con.add_command("menu_multiplayer", "menu_multiplayer: Opens the main menu at MULTIPLAYER.",
                  opener("multi"));
  con.set_command_related("menu_multiplayer", "menu_servers menu_host menu_setup");
  con.add_command(
      "menu_host",
      "menu_host: Opens the main menu at MULTIPLAYER, NEW GAME (START SERVER in Quake II).",
      opener("host"));
  con.set_command_related("menu_host", "hostdedicated");
  con.add_command("menu_setup", "menu_setup: Opens the main menu at MULTIPLAYER, SETUP.",
                  opener("setup"));
  con.set_command_related("menu_setup", "name skin");
  con.add_command("menu_keys", "menu_keys: Opens the main menu at OPTIONS, CUSTOMIZE CONTROLS.",
                  opener("controls"));
  con.set_command_related("menu_keys", "bind");
  con.add_command("menu_video", "menu_video: Opens the main menu at OPTIONS, VIDEO.",
                  opener("video"));
  con.set_command_related("menu_video", "r_quality");
  con.add_command(
      "menu_screenshots",
      "menu_screenshots: Opens the main menu at OPTIONS, SCREENSHOTS, the screenshots F12 took.",
      opener("screenshots"));
  con.set_command_related("menu_screenshots", "screenshot");
  con.add_command(
      "menu_servers",
      "menu_servers: Opens the main menu at MULTIPLAYER, JOIN A GAME, the server browser.",
      opener("servers"));
  con.set_command_related("menu_servers", "sb_masters sb_servers");
  con.add_command(
      "menu_demos",
      "menu_demos: Opens the main menu at DEMOS, the recordings anywhere on this computer.",
      opener("demos"));
  con.set_command_related("menu_demos", "playdemo");
  con.add_command(
      "menu_games",
      "menu_games: Opens the main menu at SELECT GAME, the classic games and their installs.",
      opener("games"));
  con.set_command_related("menu_games", "games");
  con.add_command("menu_own",
                  "menu_own <words>: Opens the loaded game's own screen, made from those words "
                  "(Quake III Arena's report after a single-player arena).",
                  [this](Con&, const CArgs& a) {
                    own_words_ = a.rest(0);
                    own_asked_ = true;
                  });
  // pushmenu <name>: a page by its name, ours or Quake II's; popmenu one page back; forcemenuoff
  // every page closed.
  con.add_command(
      "pushmenu", "pushmenu <page>: Opens the main menu at that page.",
      [this](Con& c, const CArgs& a) {
        if (a.size() < 2) {
          c.print("Usage: " + a[0] + " <menu>");
          return;
        }
        // A page the game's table has by that name first, then Quake II's names
        // for ours.
        std::string page = ge::console::lower(a[1]);
        if (main_.page(page) == nullptr) page = std::string(script_page(page));
        const bool special =
            page == "servers" || page == "demos" || page == "screenshots" || page == "games";
        if (!special && main_.page(page) == nullptr) {
          c.print("No such menu: " + a[1]);
          return;
        }
        // Quake II's browser sources after its name: that open's lists.
        if (page == "servers")
          servers_.use_sources(std::vector<std::string>(a.words.begin() + 2, a.words.end()));
        toggle_ = true;
        toggle_open_ = true;
        toggle_page_ = page;
      });
  con.set_command_related("pushmenu", "popmenu togglemenu");
  con.add_command("popmenu",
                  "popmenu: Goes back one page in the main menu, closing it from its first page.",
                  [this](Con&, const CArgs&) { pending_ = 1; });
  con.set_command_related("popmenu", "pushmenu togglemenu");
  con.add_command("forcemenuoff", "forcemenuoff: Closes the main menu, whatever page is up.",
                  [this](Con&, const CArgs&) { pending_ = 2; });
  con.set_command_related("forcemenuoff", "togglemenu");
  servers_.add_cvars(con);
  demos_.add_cvars(con);
  if (!recipes) return;
  // A RECIPE's hands (docs/console.md § Recipes): keys pressed by name, an item chosen by its id,
  // the page up read back, so a script drives the menu with no one at the keyboard.
  ge::console::add_recipe_commands(con);
  con.add_command(
      "menu_press",
      "menu_press <key> [<key> ...]: keys pressed on the menu, one a frame (up down left right "
      "enter escape del refresh backspace, or a letter)",
      [this](Con& c, const CArgs& a) {
        if (a.size() < 2) {
          c.print("Usage: menu_press <key> [<key> ...]");
          return;
        }
        for (size_t i = 1; i < a.size(); i++) {
          ui::MenuInput in;
          if (!ui::menu_key(a[i], in)) {
            c.error("menu_press: no key named '" + a[i] + "'",
                    "use up, down, left, right, enter, escape, del, refresh, backspace or a letter "
                    "a..z");
            return;
          }
          // A closed menu takes only escape (it opens it); nothing is opening it either.
          const bool opening = open_ || toggle_ || (pressed_.empty() ? in.back : true);
          if (!opening) {
            c.error("menu_press: the menu is closed, so '" + a[i] + "' would press nothing",
                    "open it first: menu_press escape, or menu_options");
            return;
          }
          pressed_.push_back(in);
        }
      });
  con.add_command("menu_type",
                  "menu_type <text>: the words typed into the text row with the focus, one frame",
                  [this](Con& c, const CArgs& a) {
                    if (a.size() < 2 || !open_ || !main_.wants_text()) {
                      c.error("menu_type: no text row has the focus",
                              "menu_list names the page's rows; focus one that takes words");
                      return;
                    }
                    pressed_.push_back(ui::MenuInput{.typed = a.rest(0)});
                  });
  con.add_command("menu_select",
                  "menu_select <item>: the item with that id on the page up focused and pressed",
                  [this](Con& c, const CArgs& a) {
                    if (a.size() != 2) {
                      c.print("Usage: menu_select <item>");
                      return;
                    }
                    if (!open_ || on_own_page() || !main_.focus(a[1])) {
                      c.error("menu_select: no item '" + a[1] + "' on the page up",
                              "menu_list names the page's items");
                      return;
                    }
                    pressed_.push_back(ui::MenuInput{.accept = true});
                  });
  con.add_command(
      "menu_bind",
      "menu_bind <key>: the key a CUSTOMIZE CONTROLS row waiting for one is given, next frame, as "
      "if pressed (escape leaves the row as it was, backspace or del clears it)",
      [this](Con& c, const CArgs& a) {
        if (a.size() != 2) {
          c.print("Usage: menu_bind <key>");
          return;
        }
        if (!waiting_key()) {
          c.error("menu_bind: no row is waiting for a key",
                  "press a CUSTOMIZE CONTROLS row first (menu_select c0), then menu_bind a frame "
                  "later");
          return;
        }
        std::string key = ge::console::lower(a[1]);
        if (key != "escape" && key != "backspace" && key != "del" &&
            !ge::console::normalize_key(a[1], key)) {
          c.error("menu_bind: no key named '" + a[1] + "'",
                  "name a key as bind does: a letter, shift, ctrl, alt, space, mouse2, f5");
          return;
        }
        bind_key_ = key;
      });
  con.add_command("menu_list",
                  "menu_list: the page up and its items (focus '>', disabled '-') printed",
                  [this](Con& c, const CArgs&) {
                    c.print(!open_          ? std::string("menu closed")
                            : on_own_page() ? std::string("a page of its own is up (no rows)")
                                            : ui::describe_page(main_));
                  });
}

const MenuTable& GameMenu::set_table(const MenuTable& table, const ge::vfs::SearchPath* files) {
  table_ = &table;
  script_.reset();
  // The browser's `file:///` lists read from the game's files.
  const auto read = [files](std::string_view name) -> std::optional<std::string> {
    const ge::vfs::FileRef* f = files != nullptr ? ge::vfs::find(*files, name) : nullptr;
    std::vector<uint8_t> bytes;
    std::string why;
    if (f == nullptr || !ge::vfs::read(*files, *f, &bytes, &why)) return std::nullopt;
    return std::string(bytes.begin(), bytes.end());
  };
  servers_.set_files(read);
  const ge::vfs::FileRef* file = files != nullptr && use_script_ && !table.script.empty()
                                     ? ge::vfs::find(*files, table.script)
                                     : nullptr;
  if (file != nullptr) {
    const auto lookup = [this](std::string_view name, std::string& value) {
      if (con_ == nullptr) return false;
      const std::string asked = "${" + std::string(name) + "}";
      value = con_->expand_text(asked);
      return value != asked;
    };
    if (std::optional<std::string> text = read(table.script)) {
      script_ = std::make_unique<ScriptMenu>();
      script_->read(table.script, *text, table, read, lookup);
      table_ = &script_->table();
      if (con_ != nullptr)
        for (const std::string& w : script_->warnings()) con_->print(w);
    }
  }
  main_ = build_menu(*table_, select_game_, packs_);
  // The game's own look, its pictures read from the same files.
  own_art_.reset();
  if (const OwnLook* own = game_table(*table_).look;
      own != nullptr && own->load != nullptr && files != nullptr)
    own_art_ = own->load([files](std::string_view path, std::vector<uint8_t>& store) {
      const ge::vfs::FileRef* f = ge::vfs::find(*files, path);
      if (f == nullptr || !ge::vfs::read(*files, *f, &store, nullptr)) store.clear();
      return std::span<const uint8_t>(store);
    });
  // A mod's own menus, when the game has the hook and the mod carries them.
  own_screen_.reset();
  hosted_.reset();
  if (const HostedMenus* hook = game_table(*table_).hosted;
      hook != nullptr && game_files_ != nullptr && con_ != nullptr)
    hosted_ = hook->start({.files = game_files_, .console = con_});
  return *table_;
}

void GameMenu::set_select_game(bool on) {
  select_game_ = on;
  main_ = build_menu(*table_, select_game_, packs_);
}

void GameMenu::set_art(ClassicArt art) {
  // The player's sizes outlive the pictures.
  const float scale = art_.scale, lobby = art_.lobby_scale, scores = art_.scores_scale;
  art_ = std::move(art);
  art_.scale = scale;
  art_.lobby_scale = lobby;
  art_.scores_scale = scores;
}

void GameMenu::load_refused(std::string why) { games_.set_note(std::move(why)); }

void GameMenu::set_game(std::string basedir) { game_ = std::move(basedir); }

bool GameMenu::classic() const {
  if (!art_.menu_ready()) return false;
  return look_ == "classic" || look_ == "auto";
}

const ClassicArt* GameMenu::list_art() const {
  if (classic()) return &art_;
  if (!own()) return nullptr;
  const OwnLook* look = game_table(*table_).look;
  return look != nullptr && look->lists != nullptr ? look->lists(own_art_.get()) : nullptr;
}

void GameMenu::own_backdrop(ge::ui::DrawList& list, int width, int height) const {
  if (classic() || in_level_) return;
  list.rect({0, 0, static_cast<float>(width), static_cast<float>(height)}, ge::ui::hex(0x000000));
}

void GameMenu::show(Host& host, std::string_view page) {
  if (hosted_) {  // every page is the mod's own: the one over a level, or its main one
    game_table(*table_).hosted->open(hosted_.get(), host.in_level);
    open_ = true;
    return;
  }
  in_gallery_ = false;
  in_servers_ = false;
  in_demos_ = false;
  in_games_ = false;
  waiting_.clear();
  // A mission pack taken in or let go since the pages were built: its root row shown or not.
  const bool pack_rows =
      std::any_of(table_->entries.begin(), table_->entries.end(),
                  [](const Entry& e) { return !pack_row_folder(e.page, e.id).empty(); });
  if (std::vector<std::string> packs =
          pack_rows ? installed_packs(nullptr, nullptr) : std::vector<std::string>();
      packs != packs_) {
    packs_ = std::move(packs);
    main_ = build_menu(*table_, select_game_, packs_);
  }
  main_.reset();
  quit_up_ = false;  // a quit box opened here picks a joke anew
  const bool gallery = page == "screenshots";
  if (gallery) page = "options";
  const bool servers = page == "servers";
  if (servers) page = "multi";
  const bool demos = page == "demos";
  if (demos) page = "main";
  const bool games = page == "games";
  if (games) page = "main";
  if (ServerPage::owns(page) && host.console != nullptr) {
    // SERVER SETTINGS opened directly (a bind, the console): its pages filled and the sheet asked
    // for first, as when the player opens it from OPTIONS; a subpage over its first page.
    fill_server(host);
    main_.open(kServerPage);
    server_page_.event({ui::EventKind::opened, std::string(kServerPage), ""}, main_, *host.console);
  }
  if (page != "main" && main_.top().id != page) main_.open(page);
  read_typed(main_, main_.top().id, host);
  refresh_main(host);
  main_.top().focus = -1;
  main_.move_focus(0);
  help_page_ = 0;
  open_ = true;
  dress_quit(host);
  cue(ui::MenuCue::enter);
  if (gallery) {
    main_.top().focus = -1;
    main_.focus("screenshots");
    show_gallery();
  }
  if (servers) {
    main_.top().focus = -1;
    main_.focus("join");
    show_servers();
  }
  if (demos) {
    main_.top().focus = -1;
    main_.focus("demos");
    show_demos();
  }
  if (games) {
    main_.top().focus = -1;
    main_.focus("games");
    show_games();
  }
}

void GameMenu::fill_server(const Host& host) {
  sheet_seen_ = host.sheet != nullptr ? host.sheet->revision : 0;
  const ge::console::Cvar* pw =
      host.console != nullptr ? host.console->cvars().find("rcon_password") : nullptr;
  server_page_.owner(pw != nullptr && !pw->value.empty());
  server_page_.fill(main_, host.sheet, host.maps, game_table(*table_).lower_words, classic());
}

void GameMenu::open_own_screen() {
  const OwnScreen* hook = game_table(*table_).own_screen;
  if (hook == nullptr) {
    if (con_ != nullptr) con_->print("This game has no screen of its own to show.");
    return;
  }
  own_screen_ = hook->open({.files = game_files_, .console = con_, .words = own_words_});
  if (own_screen_) open_ = true;
}

void GameMenu::hide() {
  own_screen_.reset();
  if (con_ != nullptr) server_page_.leave(*con_);
  if (open_) cue(ui::MenuCue::back);
  open_ = false;
  quit_up_ = false;
  waiting_.clear();
  in_gallery_ = false;
  in_servers_ = false;
  in_demos_ = false;
  in_games_ = false;
}

std::vector<std::string> GameMenu::installed_packs(std::string* id, std::string* install) const {
  std::vector<std::string> out;
  const std::vector<GameRow> rows = games_.list();
  const GameRow* game = nullptr;  // the loaded game's own row, or its pack's
  for (const GameRow& r : rows)
    if (r.playing) game = &r;
  if (game == nullptr) return out;
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(game->id);
  for (const GameRow& r : rows)
    if (r.id == game->id && r.install == game->install && !r.pack.empty() && p != nullptr &&
        ge::classic::content::find_pack(*p, r.pack) != nullptr)
      out.push_back(r.pack);
  if (id != nullptr) *id = game->id;
  if (install != nullptr) *install = game->install;
  return out;
}

void GameMenu::start_pack(std::string_view folder) {
  std::string id, install;
  const std::vector<std::string> packs = installed_packs(&id, &install);
  if (std::find(packs.begin(), packs.end(), folder) == packs.end()) return;
  game_ask_ = {
      .asked = true, .browse = false, .id = id, .install = install, .pack = std::string(folder)};
  cue(ui::MenuCue::enter);
}

void GameMenu::show_games() {
  cue(ui::MenuCue::enter);
  in_games_ = true;
  games_.open();
}

void GameMenu::update_games(const ui::MenuInput& in, Host& host) {
  if (in.up || in.down) cue(ui::MenuCue::move);
  switch (games_.input(in)) {
    case GamesAction::leave:
      cue(ui::MenuCue::back);
      in_games_ = false;
      refresh_main(host);
      return;
    case GamesAction::open:
      game_ask_ = {.asked = true,
                   .browse = false,
                   .id = games_.chosen().id,
                   .install = games_.chosen().install,
                   .pack = games_.chosen().pack};
      cue(ui::MenuCue::enter);
      return;
    case GamesAction::browse:
      cue(ui::MenuCue::enter);
      game_ask_ = {
          .asked = true, .browse = true, .id = games_.chosen().id, .install = {}, .pack = {}};
      return;
    case GamesAction::none:
      return;
  }
}

void GameMenu::show_demos() {
  cue(ui::MenuCue::enter);
  in_demos_ = true;
  demos_.open();
}

void GameMenu::update_demos(const ui::MenuInput& in, Host& host) {
  if (in.up || in.down || in.left || in.right) cue(ui::MenuCue::move);
  switch (demos_.input(in)) {
    case DemosAction::leave:
      cue(ui::MenuCue::back);
      in_demos_ = false;
      refresh_main(host);
      return;
    case DemosAction::play:
      demo_ask_ = demos_.chosen();
      if (con_ != nullptr) con_->print("demos: " + demo_ask_ + ": " + demos_.facts());
      hide();
      return;
    case DemosAction::none:
      return;
  }
}

void GameMenu::show_servers() {
  cue(ui::MenuCue::enter);
  in_servers_ = true;
  std::string why;
  if (!servers_.open(&why) && con_ != nullptr) con_->print("join a game: " + why);
}

void GameMenu::update_servers(const ui::MenuInput& in, Host& host) {
  servers_.frame(dt_);
  if (in.up || in.down || in.left || in.right) cue(ui::MenuCue::move);
  switch (servers_.input(in, in.refresh)) {
    case ServersAction::leave:
      cue(ui::MenuCue::back);
      in_servers_ = false;
      refresh_main(host);
      return;
    case ServersAction::join:
      if (host.console != nullptr && servers_.finds_routes())  // sb_findroutes
        servers_.connect_by_route(*host.console, servers_.chosen(), false);
      else if (host.console != nullptr)
        host.console->execute("connect " + servers_.chosen());
      if (servers_.hide_on_join()) hide();  // sb_autohide
      return;
    case ServersAction::door:
      // A door drawn beside the list (SPECIFY, CREATE): the row of the page under it pressed.
      cue(ui::MenuCue::enter);
      in_servers_ = false;
      refresh_main(host);
      if (main_.focus(servers_.door())) pressed_.push_front(ui::MenuInput{.accept = true});
      return;
    case ServersAction::none:
      return;
  }
}

void GameMenu::show_gallery() {
  cue(ui::MenuCue::enter);
  in_gallery_ = true;
  gallery_.scan();  // a screenshot taken since the last look
  gallery_.reset();
}

void GameMenu::update_gallery(const ui::MenuInput& in, Host& host) {
  ge::capture::GalleryInput gi;
  gi.up = in.up;
  gi.down = in.down;
  gi.left = in.left;
  gi.right = in.right;
  gi.accept = in.accept;
  gi.back = in.back;
  gi.del = in.del;
  // O, or a click on the footer's SHOW IN FINDER: the selected file (or the folder) shown in the
  // system's file manager by the console's `reveal` (platform/reveal.hpp).
  const bool on_reveal = in.click && gallery_page_.hit_reveal(in.pointer_x, in.pointer_y);
  gi.reveal =
      (in.letter == 'o' || on_reveal) && gallery_.mode() != ge::capture::GalleryMode::confirm;
  if (in.pointer_moved || in.click) gi.pointed = gallery_page_.hit(in.pointer_x, in.pointer_y);
  gi.click = in.click && gi.pointed >= 0 && !on_reveal;
  if (in.up || in.down || in.left || in.right) cue(ui::MenuCue::move);
  if (in.accept || gi.click) cue(ui::MenuCue::enter);
  const ge::capture::GalleryAction did = gallery_.input(gi);
  if (did == ge::capture::GalleryAction::leave) {
    cue(ui::MenuCue::back);
    in_gallery_ = false;
    refresh_main(host);
    return;
  }
  if (did == ge::capture::GalleryAction::reveal && host.console != nullptr) {
    cue(ui::MenuCue::enter);
    host.console->execute("reveal \"" + gallery_.reveal_target() + "\"");
  }
  gallery_.poll();
}

void GameMenu::refresh_main(const Host& host) { refresh(main_, host, classic()); }

#if SE_CLASSIC_ENHANCE
bool GameMenu::enhance_game(std::string* error) {
  start_error_.clear();
  const auto refuse = [&](std::string why) {
    start_error_ = std::move(why);
    *error = start_error_;
    return false;
  };
  if (game_.empty()) return refuse("No game is loaded. Pick one on SELECT GAME first.");
  if (job_ && job_->running()) {
    if (job_game_ == game_) return true;
    job_.reset();  // a run of another install: stopped after the item it is on
  }
  // A path that is not there is refused at once, with the reason the open gives (no pack is read
  // for it); an install is opened and hashed on the run's own thread.
  if (std::error_code ec; !std::filesystem::exists(game_, ec)) {
    ce::Source src;
    std::string why;
    if (!ce::open_source(game_, &src, &why)) return refuse(why);
  }
  const std::filesystem::path root = ge::classic::default_cache_root();
  if (root.empty())
    return refuse("There is no folder on this computer to keep the enhanced files in.");
  ce::RunOptions opts;
  ce::apply_bakes(switches_, &opts);
  job_ = std::make_unique<ce::EnhanceJob>();
  // A pack that does not open fails the run's first stage, its reason on the board.
  job_->start_at(game_, root, std::move(opts));
  job_game_ = game_;
  job_live_ = true;
  return true;
}

std::optional<RunEnded> GameMenu::take_ended() {
  if (!job_ || !job_live_ || job_->running()) return std::nullopt;
  job_live_ = false;
  const ce::BoardView b = job_->view();
  const ce::RunReport report = job_->report();
  RunEnded ended;
  ended.said = b.finished ? "classic enhance: " + game_ + " enhanced"
                          : "classic enhance: stopped: " + b.error;
  ended.wrote = std::any_of(report.stages.begin(), report.stages.end(),
                            [](const ce::StageResult& r) { return r.ran; });
  return ended;
}

#else
// A build without classic enhance: no run to start.
bool GameMenu::enhance_game(std::string* error) {
  *error = "This build has no classic enhance.";
  return false;
}

std::optional<RunEnded> GameMenu::take_ended() { return std::nullopt; }
#endif

bool GameMenu::auto_enhance() const {
  const ge::classic::content::Profile* game =
      table_ != nullptr ? ge::classic::content::find_profile(game_table(*table_).game) : nullptr;
  return auto_ && (game == nullptr || !game->palette.empty());
}

void GameMenu::press_key(std::string_view key, Host& host) {
  if (waiting_.empty() || waiting_fresh_ || host.console == nullptr) return;
  const std::string command(bind_command(*table_, waiting_page_, waiting_));
  waiting_.clear();
  cue(key == "escape" ? ui::MenuCue::back : ui::MenuCue::change);
  if (!command.empty() && (key == "backspace" || key == "del")) {
    unbind_control(*host.console, command);
  } else if (!command.empty() && key != "escape") {
    if (!bind_control(*host.console, command, key))
      host.console->print("controls: '" + std::string(key) + "' names no key to bind");
  }
  refresh_main(host);
}

void GameMenu::dress_quit(const Host& host) {
  ui::Page* quit = main_.page("quit");
  const bool up = open_ && main_.top().id == "quit";
  const bool was = quit_up_;
  quit_up_ = up;
  if (quit == nullptr || !up || was) return;
  // The game's own box (Quake's jokes) once its files are loaded in its own look; the shell's
  // question else.
  const std::span<const QuitJoke> jokes = game_table(*table_).quit_jokes;
  const bool joke = classic() && !jokes.empty() && host.files != nullptr;
  if (joke) {
    if (quit_seed_ == 0)
      quit_seed_ =
          static_cast<uint32_t>(std::chrono::steady_clock::now().time_since_epoch().count() | 1);
    ge::core::Rng rng = ge::core::make_rng(quit_seed_);
    quit_joke_ = ge::core::int_in(rng, 0, static_cast<int32_t>(jokes.size()) - 1);
    quit_seed_ = rng.a;
  } else {
    quit_joke_ = -1;
  }
  if (ui::Item* ask = quit->find("ask")) {
    std::string text;
    if (quit_joke_ >= 0 && static_cast<size_t>(quit_joke_) < jokes.size()) {
      for (const std::string_view line : jokes[static_cast<size_t>(quit_joke_)])
        text += (text.empty() ? "" : "\n") + std::string(line);
    } else if (const Entry* e = find_entry("quit", "ask", *table_)) {
      text = e->text;
    }
    ask->text = text;
  }
}
std::vector<std::string> GameMenu::take_hosted_sounds() {
  std::vector<std::string> names = std::exchange(picked_sounds_, {});
  if (hosted_ && game_table(*table_).hosted->take_sounds != nullptr)
    game_table(*table_).hosted->take_sounds(hosted_.get(), names);
  if (own_screen_ && game_table(*table_).own_screen->take_sounds != nullptr)
    game_table(*table_).own_screen->take_sounds(own_screen_.get(), names);
  return names;
}

void GameMenu::update(const ui::MenuInput& real, bool escape, Host& host, double dt) {
  in_level_ = host.in_level;
  ui::MenuInput in = real;
  // A recipe's key, after a page it opened is up, never while a key is being bound; on a closed
  // menu only escape counts (it opens it, as the key does), and the rest wait for it to open.
  if (!pressed_.empty() && !toggle_ && pending_ == 0 && waiting_.empty() &&
      (open_ || pressed_.front().back)) {
    in = pressed_.front();
    pressed_.pop_front();
    escape = in.back && !open_;
  }
  dt_ = dt;
  waiting_fresh_ = false;
  if (std::exchange(own_asked_, false)) open_own_screen();
  if (own_screen_) {  // the game's own screen has every key while it is up
    if (!game_table(*table_).own_screen->update(own_screen_.get(), in, dt)) hide();
    return;
  }
  if (!waiting_.empty() && !bind_key_.empty()) {  // a recipe's key (`menu_bind`) comes now
    press_key(std::exchange(bind_key_, std::string()), host);
    return;
  }
  bind_key_.clear();
  if (!waiting_.empty()) return;  // the keys are press_key's until one comes
  if (pending_ != 0) {
    const int p = pending_;
    pending_ = 0;
    if (p == 2 || !open_) {
      if (open_) hide();
      return;
    }
    update(ui::MenuInput{.back = true}, false, host, dt);
    return;
  }
  if (toggle_) {
    toggle_ = false;
    const bool push = toggle_open_;
    toggle_open_ = false;
    if (open_ && toggle_page_ == "main" && !push)
      hide();
    else if (toggle_page_ == "controls" && main_.page("keys") != nullptr)
      show(host, "keys");  // a game whose menu has its own key page (Quake II's)
    else
      show(host, toggle_page_);
    return;
  }
  if (!open_) {
    if (escape && host.in_level && host.screen_up && host.console != nullptr) {
      host.console->execute("putaway");  // the rules' screen taken down, no menu
      escape_hold_ = 0;
      return;
    }
    if (escape_hold_ >= 0 && !escape) {  // still held past the putaway: the in-game page
      escape_hold_ = host.escape_held && host.in_level ? escape_hold_ + dt : -1;
      if (escape_hold_ < kEscapeHold) return;
      escape_hold_ = -1;
      escape = true;
    }
    if (escape) {  // in a level, the game's in-game page when it has one
      const std::string_view in_level = table_of(host).in_level;
      show(host, host.in_level && !in_level.empty() && main_.page(in_level) != nullptr
                     ? in_level
                     : std::string_view("main"));
    }
    return;
  }
  if (hosted_) {
    if (!game_table(*table_).hosted->update(hosted_.get(), in, dt)) hide();
    return;
  }
  if (in_gallery_) {
    update_gallery(in, host);
    return;
  }
  if (in_servers_) {
    update_servers(in, host);
    return;
  }
  if (in_demos_) {
    update_demos(in, host);
    return;
  }
  if (in_games_) {
    update_games(in, host);
    return;
  }
  // The focus where it was before the presses: moved (by a key or the pointer) is a click.
  ui::Menu& driven = main_;
  const std::string page_before = driven.top().id;
  const int focus_before = driven.top().focus;
  const auto moved = [&] {
    return driven.top().id == page_before && driven.top().focus != focus_before;
  };
  const bool help = classic() && main_.top().id == "help" && help_pages(art_) > 0;
  if (help && (in.left || in.right || in.accept)) {
    help_page_ += in.left ? -1 : 1;
    cue(ui::MenuCue::move);
    return;
  }
  // The setup page's colour picker: a click on a swatch sets the shirt or the pants.
  if (main_.top().id == "setup" && in.click && swatches_.w > 0 && host.console != nullptr) {
    int row = 0;
    const int colour = swatch_hit(swatches_, in.pointer_x, in.pointer_y, &row);
    if (colour >= 0) {
      host.console->execute((row == 0 ? "topcolor " : "bottomcolor ") + std::to_string(colour));
      refresh_main(host);
      cue(ui::MenuCue::move);
      return;
    }
  }
  const ui::Item* held = main_.focused();
  const std::string item_before = held != nullptr ? held->id : std::string();
  // The quit box answers Y and N as well as its rows.
  ui::MenuInput asked = in;
  if (main_.top().id == "quit" && (in.letter == 'y' || in.letter == 'n')) {
    ui::Page& quit = main_.top();
    for (size_t i = 0; i < quit.items.size(); i++)
      if (in.letter == 'y' && quit.items[i].id == "yes") quit.focus = static_cast<int>(i);
    asked.accept = in.letter == 'y';
    asked.back = in.letter == 'n';
  }
  // ENTER on a pick that names a page opens it (a place's bot picked by its head), where the
  // arrows still step through the picks.
  std::vector<ui::MenuEvent> events;
  if (const ui::Item* row = main_.focused(); asked.accept && row != nullptr && row->disabled)
    blocked_ = true;
  if (const ui::Item* pick = main_.focused(); asked.accept && pick != nullptr &&
                                              pick->kind == ui::ItemKind::choice &&
                                              !pick->opens.empty() && !pick->disabled) {
    events.push_back({ui::EventKind::activated, main_.top().id, pick->id});
    main_.open(pick->opens, &events);
    asked.accept = false;
  }
  for (ui::MenuEvent& e : main_.input(asked, hits_)) events.push_back(std::move(e));
  dress_quit(host);
  cue(ui::menu_cue(events, moved()));
  for (const ui::MenuEvent& e : events) {
    if (ServerPage::owns(e.page) && host.console != nullptr) {  // OPTIONS > SERVER SETTINGS
      server_page_.event(e, main_, *host.console);
      if (e.kind != ui::EventKind::changed) fill_server(host);
      continue;
    }
    if (e.kind == ui::EventKind::activated)
      if (const Entry* row = find_entry(e.page, e.item, table_of(host));
          row != nullptr && !row->sound.empty())
        picked_sounds_.emplace_back(row->sound);
    switch (apply_event(e, main_, host)) {
      case Outcome::close:
      case Outcome::back_at_root:
        hide();
        return;
      case Outcome::bind_key:
        waiting_ = e.item;
        waiting_page_ = e.page;
        waiting_fresh_ = true;
        if (ui::Item* it = main_.top().find(e.item); it != nullptr) {
          it->choices = {"PRESS A KEY"};
          if (!is_controls_page(e.page)) it->hint = "Press the desired key, Escape to cancel";
          it->choice = 0;
        }
        return;
      case Outcome::screenshots:
        show_gallery();
        return;
      case Outcome::servers:
        show_servers();
        return;
      case Outcome::demos:
        show_demos();
        return;
      case Outcome::games:
        show_games();
        return;
      case Outcome::pack:
        start_pack(pack_row_folder(e.page, e.item));
        return;
      case Outcome::none:
        break;
    }
    if (e.kind == ui::EventKind::opened) {
      help_page_ = 0;
      refresh_main(host);
    }
  }
  update_figure(in, host, dt);
  if (host.console != nullptr) {
    server_page_.after(main_, page_before, item_before, *host.console);
    server_page_.tick(dt, *host.console);
    if (server_page_.open() && host.sheet != nullptr && host.sheet->revision != sheet_seen_)
      fill_server(host);
  }
}

namespace {

// The player page, or another page the game's figures stand on (FigureBook::stands).
bool figure_page(const ui::Menu& menu, const MenuTable& table) {
  const std::string_view top = menu.top().id;
  return top == "setup" || (table.figures != nullptr && table.figures->stands != nullptr &&
                            table.figures->stands(top));
}

}  // namespace

void GameMenu::update_figure(const ui::MenuInput& in, const Host& host, double dt) {
  if (!figure_page(main_, game_table(table_of(host)))) {
    figure_box_ = swatches_ = {};
    return;
  }
  FigureLook look;
  look.q2 = game_table(table_of(host)).own_figures;
  look.skin = host_value(host, "skin");
  double x = 0;
  look.top = ge::console::parse_number(host_value(host, "topcolor"), x) ? static_cast<int>(x) : 0;
  look.bottom =
      ge::console::parse_number(host_value(host, "bottomcolor"), x) ? static_cast<int>(x) : 0;
  if (look.q2) look.top = look.bottom = -1;  // Quake II's figures wear their skins' own colours
  look.vweps = ge::console::parse_number(host_value(host, "r_drawvweps"), x) && x != 0;
  if (const ui::Item* w = main_.top().find("figweapon"); w != nullptr) look.weapon = w->choice;
  if (const FigureBook* book = game_table(table_of(host)).figures;
      book != nullptr && book->picture != nullptr) {
    const auto [model, skin] = split_look(host_value(host, book->setting), *book);
    look.picture = book->picture(model, skin);
    if (book->mesh != nullptr) {
      look.mesh = book->mesh;
      look.model = model;
      look.model_skin = skin;
    }
  }
  figure_.set_files(host.files, art_.palette);
  figure_.set_look(look);
  figure_.update({.x = in.pointer_x, .y = in.pointer_y, .held = in.pointer_held, .click = in.click},
                 figure_box_, dt);
}

void GameMenu::draw_figure(ui::DrawList& list) {
  if (figure_box_.w < 8 || figure_box_.h < 8) return;
  const ui::Image* pic =
      figure_.picture(static_cast<int>(figure_box_.w), static_cast<int>(figure_box_.h));
  if (pic != nullptr) {
    ui::Box b;
    b.rect = figure_box_;
    if (figure_.still()) {  // a square picture, centred in the figure's place
      const float side = std::min(figure_box_.w, figure_box_.h) * 0.6f;
      b.rect = {figure_box_.x + (figure_box_.w - side) / 2,
                figure_box_.y + (figure_box_.h - side) / 2, side, side};
    }
    b.image = pic;
    b.uv = {0, 0, static_cast<float>(pic->width), static_cast<float>(pic->height)};
    b.feather = 0;
    list.box(b);
  }
  if (swatches_.w <= 0) return;
  const ui::Item* top = main_.top().find("topcolor");
  const ui::Item* bottom = main_.top().find("bottomcolor");
  for (int row = 0; row < 2; ++row) {
    const int chosen = row == 0 ? (top ? top->choice : -1) : (bottom ? bottom->choice : -1);
    for (int c = 0; c < 14; ++c) {
      const ui::Rect r = swatch_rect(swatches_, row, c);
      // A colour's swatch shows its row's bright end, as a shirt in it looks lit.
      const int index = c < 8 ? c * 16 + 4 : c * 16 + 11;
      if (c == chosen) list.rect(r, ui::hex(0xffffff, 1));
      list.rect(ge::ui::inset(r, c == chosen ? r.w * 0.18f : r.w * 0.08f), art_.colour(index));
    }
  }
}

void GameMenu::draw(ui::DrawList& list, int width, int height, double t) {
  problems_.clear();
  if (!open_) return;
  if (own_screen_) {
    game_table(*table_).own_screen->draw(own_screen_.get(), list, width, height, t);
    return;
  }
  if (hosted_) {
    game_table(*table_).hosted->draw(hosted_.get(), list, width, height, t);
    return;
  }
  if (in_gallery_) {
    gallery_page_.draw(list, gallery_, width, height, style_);
    problems_ = gallery_page_.problems();
    return;
  }
  if (in_servers_) {
    const OwnLook* look = own() ? game_table(*table_).look : nullptr;
    if (look != nullptr && look->servers != nullptr) {
      look->servers(own_art_.get(), list, servers_, {width, height, t, in_level_, false});
    } else if (const ClassicArt* art = list_art(); art != nullptr) {
      own_backdrop(list, width, height);
      servers_.draw_classic(list, *art, width, height, t);
    } else
      servers_.draw(list, width, height, style_);
    problems_ = servers_.problems();
    return;
  }
  if (in_demos_) {
    const OwnLook* look = own() ? game_table(*table_).look : nullptr;
    if (look != nullptr && look->demos != nullptr) {
      look->demos(own_art_.get(), list, demos_, {width, height, t, in_level_, false});
    } else if (const ClassicArt* art = list_art(); art != nullptr) {
      own_backdrop(list, width, height);
      demos_.draw_classic(list, *art, width, height, t);
    } else
      demos_.draw(list, width, height, style_);
    problems_ = demos_.problems();
    return;
  }
  if (in_games_) {
    const OwnLook* look = own() ? game_table(*table_).look : nullptr;
    if (look != nullptr && look->games != nullptr) {
      look->games(own_art_.get(), list, games_, {width, height, t, in_level_, false});
    } else if (const ClassicArt* art = list_art(); art != nullptr) {
      own_backdrop(list, width, height);
      games_.draw_classic(list, *art, width, height, t);
    } else
      games_.draw(list, width, height, style_);
    problems_ = games_.problems();
    return;
  }
  if (own()) {
    problems_.clear();
    const MenuTable& own_table = game_table(*table_);
    const OwnLookFrame frame{width, height, t, in_level_,
                             in_level_ && main_.top().id == own_table.in_level};
    own_table.look->draw(own_art_.get(), list, main_, frame, &hits_);
    if (figure_page(main_, own_table) && figure_.ready()) {
      figure_box_ = own_table.look->figure(frame);
      swatches_ = {};
      draw_figure(list);
    }
    return;
  }
  if (classic()) {
    if (main_.top().id != shown_page_) {
      shown_page_ = main_.top().id;
      shown_at_ = t;
    }
    const OwnLook* look = game_table(*table_).look;
    if (const ClassicPages* own_pages = look != nullptr ? look->classic : nullptr;
        own_pages != nullptr) {
      const ge::console::Cvar* ref = con_ != nullptr ? con_->cvars().find("vid_ref") : nullptr;
      const ClassicPageFrame frame{width, height, t, t - shown_at_,
                                   ref != nullptr && ref->value == "soft"};
      if (own_pages->draw(list, main_, art_, frame, &hits_)) {
        // The player page's live figure where the game's page stands it.
        if (main_.top().id == "setup" && figure_.ready() && own_pages->figure != nullptr) {
          figure_box_ = own_pages->figure(art_, frame);
          swatches_ = {};
          if (figure_box_.w > 0) draw_figure(list);
        }
        return;
      }
    }
    const ClassicLayout l = layout_classic(main_, art_, width, height);
    hits_ = l.items;
    problems_ = classic_problems(main_, l, width, height);
    const bool setup = main_.top().id == "setup" && figure_.ready();
    if (setup) {
      const SetupFigureBox box = setup_figure_box(main_.top(), l, art_);
      figure_box_ = box.figure;
      swatches_ = box.swatches;
    }
    draw_classic(list, main_, art_, l, t, help_page_, setup);
    if (setup) draw_figure(list);
    return;
  }
  ui::Menu& m = main_;
  list.rect({0, 0, static_cast<float>(width), static_cast<float>(height)},
            ui::hex(0x000000, 0.55f));
  const ui::MenuLayout layout = ui::layout_menu(m, width, height, style_);
  hits_ = layout.items;
  problems_ = ui::layout_problems(m, layout, style_);
  if (settle_)
    view_.settle(m, layout);
  else
    view_.frame(m, layout, dt_);
  settle_ = false;
  view_.draw(list, m, layout, style_);
  if (m.top().id == "setup" && figure_.ready()) {
    // The modern look: the figure where a row's picture stands, the swatches under it.
    const ui::Rect p = layout.preview;
    const bool colours = m.top().find("topcolor") != nullptr;
    const float sw = colours ? std::min(p.w, p.h * 0.6f) : 0;
    swatches_ =
        colours ? ui::Rect{p.x + (p.w - sw) / 2, p.bottom() - sw / 7, sw, sw / 7} : ui::Rect{};
    figure_box_ = {p.x, p.y, p.w, p.h - (colours ? sw / 7 + 8 : 0)};
    draw_figure(list);
  }
}

}  // namespace shooters_edge::menu
