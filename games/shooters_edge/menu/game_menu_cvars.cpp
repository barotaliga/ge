// The main menu's console settings and commands: the menu's cvars, togglemenu and the page
// stack's commands, the looks' and the screenshots' settings (game_menu.hpp's `add_cvars`).
//
// ge:summary The main menu's console side: its cvars and its commands (togglemenu, pushmenu,
// ge:summary popmenu, the looks)
// ge:keywords menu game-menu add_cvars togglemenu pushmenu popmenu forcemenuoff cvars
// ge:keywords commands
// ge:skill ui console enhance
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/classic/classic_mode.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/game_menu.hpp"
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
#include "shooters_edge/enhance/source.hpp"
#endif
#include "console/binds.hpp"
#include "console/cvar.hpp"
#include "core/output.hpp"
#include "core/prng.hpp"

namespace shooters_edge::menu {

namespace ui = ge::ui;

void GameMenu::add_cvars(ge::console::Console& con, bool recipes) {
  con_ = &con;
  con.cvars().bind({.name = "menu_modern",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "What is in the menu: the same pages, names and settings in every "
                            "game, or the menu the game came with.",
                    .kind = ge::console::CvarKind::boolean,
                    .min = 0,
                    .max = 1,
                    .values = "0: the game's own menu; 1: the same menu in every game, in this "
                              "game's look (the default)",
                    .related = "menu_advanced cr_menu"},
                   &modern_on_);
  options_.bind(con.cvars(), /*sized=*/false);
  con.cvars().bind({.name = "menu_attract",
                    .fallback = "auto",
                    .flags = ge::console::kArchive,
                    .help = "The recordings a classic game plays in turn behind its main menu.",
                    .kind = ge::console::CvarKind::text,
                    .values = "auto: the game's own (the default); \"\": none, the title's night "
                              "sky; TEXT: these recordings, by name",
                    .related = "startdemos"},
                   &attract_);
  ge::classic::classic_mode(
      con.cvars().bind({.name = "m_pointer",
                        .fallback = "1",
                        .flags = ge::console::kArchive,
                        .help = "The mouse pointer in the menus: the one the game was made with, "
                                "or another of its pictures.",
                        .min = 0,
                        .max = kPointerChoices,
                        .values = "0: the game's original (the system's arrow where it had none); "
                                  "1: its first other pointer (the default); 2, 3: the next ones "
                                  "(a number past its last: the last)",
                        .related = "cr_menu"},
                       &pointer_),
      "0");
  con.cvars().bind({.name = "menu_lobby_scale",
                    .fallback = "0",
                    .flags = ge::console::kArchive,
                    .help = "How large the lobby is drawn in the game's own look.",
                    .min = 0,
                    .max = 10,
                    .values = "0: by the window, a quarter smaller than the menu (the default); "
                              "1..10: that many times the game's own size",
                    .related = "cr_menu"},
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
  con.cvars().bind({.name = "menu_script",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "Whether a game's menu script (Quake II's q2pro.menu) changes its "
                            "pages, read when the game loads.",
                    .kind = ge::console::CvarKind::boolean,
                    .values = "0: the game's own pages; 1: the script's pages over them (the "
                              "default)",
                    .related = "cr_menu"},
                   &use_script_);
#if SE_CLASSIC_ENHANCE
  con.cvars().bind({.name = "fs_enhance_auto",
                    .fallback = "1",
                    .flags = ge::console::kArchive,
                    .help = "Whether a game is enhanced in the background when it is loaded, with "
                            "what it borrows from other games (cr_menu, cr_monsters and the "
                            "like). The files are kept on your disk, 1 to 10 GB a game; what is "
                            "already made and up to date is skipped.",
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
                  "enhance: Enhances the loaded game's pictures, textures, models and sounds in "
                  "the background, and what it borrows from other games. What is already made is "
                  "skipped; the console says when it is done.",
                  [this](ge::console::Console& c, const ge::console::Args&) {
                    std::string why;
                    if (!enhance_game(&why)) {
                      c.print("enhance: " + why);
                      return;
                    }
                    c.print("Enhancing " + game_name() + " in the background.");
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
                  opener(""));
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
  con.add_command("menu_stream",
                  "menu_stream: Opens the main menu at OPTIONS, STREAMING, where a stream of your "
                  "game is started and stopped.",
                  opener(kStreamPage));
  con.set_command_related("menu_stream", "stream_stop stream_service stream_size stream_bitrate");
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
        const bool special = page == "servers" || page == "demos" || page == "screenshots" ||
                             page == "games" || StreamPage::owns(page);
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
  servers_.attach(con);
  demos_.add_settings(con.cvars());
  if (!recipes) return;
  // A RECIPE's hands (docs/console.md § Recipes): keys pressed by name, an item chosen by its id,
  // the page up read back, so a script drives the menu with no one at the keyboard.
  ge::console::add_recipe_commands(con);
  con.add_command(
      "menu_press",
      "menu_press <key> [<key> ...]: keys pressed on the menu, one a frame (up down left right "
      "enter escape del refresh backspace, space, a letter or 1 to 9)",
      [this](Con& c, const CArgs& a) {
        if (a.size() < 2) {
          c.print("Usage: menu_press <key> [<key> ...]");
          return;
        }
        for (size_t i = 1; i < a.size(); i++) {
          ui::MenuInput in;
          if (a[i] == "space") {  // enter but on DEMOS and JOIN A GAME, which read the letter
            in.accept = true;
            in.letter = ' ';
          } else if (!ui::menu_key(a[i], in)) {
            c.error("menu_press: no key named '" + a[i] + "'",
                    "use up, down, left, right, enter, escape, del, refresh, backspace, a letter "
                    "a..z or 1..9");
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
                    if (a.size() < 2 || !wants_text()) {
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

}  // namespace shooters_edge::menu
