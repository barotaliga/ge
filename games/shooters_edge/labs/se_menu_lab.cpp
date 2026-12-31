// LAB `se-menu`: Shooter's Edge's main menu (games/shooters_edge/menu) LOOKED AT, on the CPU's 2D
// layer over a painted arena standing in for the game under it, page by page at each viewport:
//
//   - MODERN: the engine's menu view, the game's name over the column, every row the game cannot
//     do yet dimmed (the console knows no cvar or command it needs);
//   - CLASSIC: the same pages in the pack's own pictures on the 320 x 200 screen: the plaque, the
//     titles, the strips with the spinning cursor, the glyph rows with their values, the help
//     pages and the quit box. The lab's pictures are the fixture set painted in code
//     (classic_art.hpp); `--pack=<path>` (the release zip, an installed folder or its pack) draws
//     them again in the player's own pack, and once more enhanced when classic-enhance's pictures
//     stage has run on that pack on this machine (`scr_upscale`: its cache's upscaled copies).
//     Those pictures are the pack's: they stay on this machine and on a private page, and are
//     left out of the digest.
//
// THE CAMPAIGN'S SCREENS (level_screens.hpp) and THE SCOREBOARD (scoreboard.hpp) are drawn too, in
// the engine's type, the fixture and the pack: the intermission, an episode's finale typed part
// way, the solo scorebar with the level's figures, a match's scoreboard, the teams' board and the
// large game.
//
// The console is set up as the window sets it up (the mouse's cvars, the HUD's style, the menu's
// own cvars and the classic-enhance switches, `map`, `sv`, `quit` and `toggleconsole`), so the rows
// dimmed in the pictures are the rows dimmed in the game. Every layout is held to the view's
// problems check
// (`layout_problems`, `classic_problems`).
//
// ge:summary Lab: the main menu's pages in the modern and the classic look at three viewports
// ge:keywords lab se-menu menu main-menu classic modern dimmed pages viewports pack pictures
// ge:keywords intermission finale solo-scorebar level-stats level-screens campaign scoreboard
// ge:keywords ranking teams large-game
// ge:skill ui labs
// ge:test tests/shooters_edge_menu_test.cpp tests/shooters_edge_level_screens_test.cpp
// ge:test tests/shooters_edge_scoreboard_test.cpp
#include <initializer_list>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/client/content/installs.hpp"
#include "shooters_edge/client/window/controls.hpp"
#include "shooters_edge/enhance/source.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_look.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/layout.hpp"
#include "shooters_edge/labs/viewports.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/level_screens.hpp"
#include "shooters_edge/menu/scoreboard.hpp"
#include "shooters_edge/view/hand.hpp"
#include "ui/raster.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace {

namespace ui = ge::ui;
namespace sm = shooters_edge::menu;

// The parts in one string, appended into one buffer.
std::string cat(std::initializer_list<std::string_view> parts) {
  std::string out;
  for (std::string_view p : parts) out += p;
  return out;
}

// A match's board for the lab: four players and a spectator, colours of every kind.
sm::Scoreboard lab_board(bool teams) {
  sm::Scoreboard b;
  b.teamplay = teams;
  b.add({.name = "Ravenna", .score = 17, .ping_ms = 31, .minutes = 12, .team = "red"}, {4, 4});
  b.add({.name = "you", .score = 9, .ping_ms = 24, .minutes = 12, .team = "blue", .local = true},
        {13, 12});
  b.add(
      {.name = "Kestrel", .score = 21, .ping_ms = 58, .loss_pct = 31, .minutes = 9, .team = "blue"},
      {3, 11});
  b.add({.name = "the watcher", .score = 0, .ping_ms = 77, .team = "", .spectator = true});
  b.add({.name = "Moss", .score = -2, .ping_ms = 1200, .minutes = 1, .team = "red"}, {0, 6});
  b.minutes = 12;
  b.seconds = 41;
  return b;
}

sm::Scoreboard lab_large_board() {
  sm::Scoreboard b;
  for (int i = 0; i < 20; i++)
    b.add({.name = "player " + std::to_string(i + 1),
           .score = 40 - 2 * i,
           .ping_ms = 20 + 7 * i,
           .minutes = 20 - i / 2,
           .team = "",
           .local = i == 6},
          {i % 14, (i * 5) % 14});
  b.minutes = 20;
  return b;
}

using shooters_edge::labs::parse_viewports;
using shooters_edge::labs::Viewport;

// A dim stone arena with a lit doorway: the game the menu darkens.
ui::Image arena(int w, int h) {
  ui::DrawList dl;
  dl.begin(w, h);
  const float fw = static_cast<float>(w), fh = static_cast<float>(h);
  ui::Box b;
  const ui::Stop wall[2] = {{0, ui::hex(0x2a2420)}, {1, ui::hex(0x4a3e34)}};
  b.rect = {0, 0, fw, fh * 0.6f};
  b.fill = ui::linear(0, 0, 0, b.rect.h, wall, 2);
  dl.box(b);
  const ui::Stop floor[2] = {{0, ui::hex(0x3a3028)}, {1, ui::hex(0x16120e)}};
  b.rect = {0, fh * 0.6f, fw, fh * 0.4f};
  b.fill = ui::linear(0, 0, 0, b.rect.h, floor, 2);
  dl.box(b);
  const ui::Stop door[2] = {{0, ui::hex(0xffd9a0)}, {1, ui::hex(0xa86a30)}};
  b.rect = {fw * 0.58f, fh * 0.22f, fw * 0.12f, fh * 0.38f};
  b.fill = ui::linear(0, 0, 0, b.rect.h, door, 2);
  b.radius = fw * 0.02f;
  dl.box(b);
  ui::Image img = ui::make_image(w, h, ui::hex(0x000000));
  ui::render(dl, img);
  return img;
}

ge::lab::Picture picture_of(ui::Image img) {
  ge::lab::Picture p;
  p.width = img.width, p.height = img.height, p.rgba = std::move(img.rgba);
  return p;
}

// The window's cvars the lab cannot register from their owners (those are GPU code), at the
// window's defaults: so the rows the window lights are lit here too.
constexpr std::pair<const char*, const char*> kWindowCvars[] = {
    {"vid_ref", "soft"},
    {"r_fx_lights", "0.2"},
    {"r_fx_glow", "0.15"},
    {"r_bloom_strength", "0.3"},
    {"r_lava_glow", "0.2"},
    {"r_slime_glow", "1"},
    {"gamma", "1"},
    {"vid_fullscreen", "0"},
    {"topcolor", "4"},
    {"bottomcolor", "12"},
    {"ruleset", "default"},
    // The hosting settings (server/listen_console.hpp, bound on the window's listen server).
    {"cl_bots", "3"},
    {"sv_lobby", "1"},
};

// The window's console: what the menu's rows read and run.
struct Game {
  ge::console::Console con;
  shooters_edge::client::ControlSettings controls;
  shooters_edge::hud::Hud hud = shooters_edge::hud::make_hud();
  shooters_edge::view::ViewSettings view;
  ge::console::Cvars server{true};
  sm::GameMenu menu;
  sm::Host host;
  Game() {
    using CArgs = ge::console::Args;
    for (const char* c : {"map", "sv", "quit", "newgame", "load", "save", "basedir", "ranked",
                          "hostdedicated", "stopdedicated"})
      con.add_command(c, "", [](ge::console::Console&, const CArgs&) {});
    con.add_command("toggleconsole", "", [](ge::console::Console&, const CArgs&) {});
    shooters_edge::client::add_cvars(con, controls);
    shooters_edge::client::default_binds(con);
    shooters_edge::hud::add_cvars(con, hud);
    {  // Quake loaded: its layer makes its status bar the HUD's default (hud/layout.hpp)
      ge::console::CvarLayer quake(con.cvars(), "game:q1");
      shooters_edge::hud::add_game_look(con.cvars(), "Quake");
    }
    shooters_edge::view::add_view_cvars(con.cvars(), view);
    menu.add_cvars(con);
    con.cvars().set("menu_modern", "0", ge::console::Source::local);  // the game's own pages
    // The window's picture, air and user-info cvars (app/look.cpp, bsp/app/bsp_air.cpp
    // and client/window/main.cpp register them on the GPU's side) as stand-ins at their defaults.
    for (const auto& [name, value] : kWindowCvars)
      con.cvars().add({.name = name, .fallback = value});
    for (const auto& [name, value] :
         {std::pair{"sv_hostname", "Friday night"}, std::pair{"sv_password", "moon"}})
      con.cvars().add({.name = name, .fallback = value, .kind = ge::console::CvarKind::text});
    for (const char* c : {"deathmatch", "fraglimit", "timelimit", "teamplay", "skill"})
      server.add({.name = c, .fallback = "0"});
    server.set("deathmatch", "1", ge::console::Source::local);
    server.set("fraglimit", "20", ge::console::Source::local);
    server.set("timelimit", "15", ge::console::Source::local);
    host = {.console = &con,
            .server = &server,
            .maps = {"start", "e1m1", "dm6", "arena"},
            .table = &menu.set_table(sm::q1_menu())};  // Quake's pages: its quit box, episodes
    menu.set_game("/games/classic");  // a game loaded (SELECT GAME), no install there
    host.saves.assign(sm::kSaveSlots, {});
    host.saves[0] = "the lower hall, kills 4/31";
    host.saves[1] = "the gate house kills: 0/12";  // a classic text save's comment
    host.saves[4] = "the long stair, kills 22/40";
  }
};

struct PageShot {
  const char* page;
  const char* focus;  // the row with the focus ("" the first)
  const char* caption;
};

constexpr PageShot kPages[] = {
    {"main", "multi",
     "The root: SELECT GAME first, then SINGLE PLAYER, MULTIPLAYER, DEMOS, OPTIONS, HELP and "
     "QUIT, the focus on MULTIPLAYER."},
    {"games", "",
     "SELECT GAME: each game added, a row of its name and edition, the game playing lit, the one "
     "remix plays it with half, then ADD GAME, which asks for a game's folder."},
    {"game-list", "",
     "SELECT GAME, one game's own list: the original game, then its mission packs; "
     "more than fit scroll with the focus and never reach the foot."},
    {"single", "",
     "SINGLE PLAYER: NEW GAME runs `newgame` (the packs' single-player program from the map "
     "start); LOAD and SAVE open the save slots."},
    {"load", "s1",
     "LOAD: twelve slots, each showing its save's line (our save's title, or a classic text "
     "save's comment); an empty slot is dimmed. A slot runs `load s<i>`."},
    {"save", "s2",
     "SAVE: the same twelve slots, every one open; a slot runs `save s<i>` (a used slot is "
     "saved over)."},
    {"multi", "host",
     "MULTIPLAYER: JOIN A GAME dimmed until the client plays over the network; NEW GAME, SETUP "
     "and RANKED GAME."},
    {"ranked", "duel",
     "RANKED GAME: 1ON1 runs `ranked 1on1` (matched by rating, joined once found); 2ON2 opens "
     "the console for the duo's name; STOP LOOKING leaves the queue."},
    {"host", "teamplay",
     "NEW GAME: the server's rules read from its cvars (deathmatch 1, 20 frags, 15 minutes), "
     "TEAMPLAY and SKILL with them; BOTS (three beside you from the start), LOBBY (the warmup "
     "until everyone is ready), HOST NAME and PASSWORD (shown only as SET); SERVER hosts in "
     "THIS WINDOW or starts the game's own DEDICATED server with the same settings, which STOP "
     "YOUR SERVER ends."},
    {"setup", "topcolor",
     "SETUP: the name, and the shirt's and pants' colours (`topcolor`, `bottomcolor`) the "
     "player's model wears."},
    {"options", "gamma",
     "OPTIONS: every row lit but the two volumes (the window plays no sound yet); BRIGHTNESS "
     "is `gamma` drawn the classic way round, brighter to the right."},
    {"controls", "c1",
     "CUSTOMIZE CONTROLS: each move and the keys bound to it (the console's binds); ENTER, then "
     "a key, binds it."},
    {"video", "weapon",
     "VIDEO: the world's look, the HUD and its pictures, the menu's look, fullscreen and the "
     "held weapon's page."},
    {"weapon", "r_viewmodel_hands",
     "HELD WEAPON: shown or not, the hands and arms, centred or to the right, the sway, the "
     "muzzle fire."},
    {"help", "",
     "HELP: the keys (in the classic look, the pack's help pages, turned with the "
     "arrows)."},
    {"quit", "", "QUIT: the question, YES quits and NO goes back."},
    {"newgame", "",
     "NEW GAME while a game runs: the question first, YES starts the new game and NO goes back."},
};

// The pack at `path` as the menu's files.
struct PackFiles {
  ge::enhance::Source src;
  ge::vfs::Pak dir;
  sm::FindFile find() const {
    return [this](std::string_view p, std::vector<uint8_t>&) -> std::span<const uint8_t> {
      const ge::vfs::PakEntry* e = ge::vfs::pak_find(dir, p);
      return e ? ge::vfs::pak_file(src.pack, *e) : std::span<const uint8_t>{};
    };
  }
};

void run(ge::lab::Lab& lab) {
  const std::vector<Viewport> viewports = parse_viewports(lab.arg("viewports"));
  const bool one_game = lab.arg("one-game") == "1";
  if (viewports.empty()) {
    lab.fail("--viewports=" + lab.arg("viewports") + " named no WxH size",
             "run make lab LAB=se-menu ARGS=--viewports=1280x720,390x844");
    return;
  }
  // The sets of classic pictures: the fixture always, the player's pack when named.
  struct Set {
    std::string name;
    sm::ClassicArt art;
    ge::lab::Det det;
  };
  std::vector<Set> sets;
  {
    const auto files = sm::q1_menu_fixture_files();
    sm::ClassicArt art;
    std::string error;
    const sm::FindFile find = [&files](std::string_view p,
                                       std::vector<uint8_t>&) -> std::span<const uint8_t> {
      const auto it = files.find(p);
      return it == files.end() ? std::span<const uint8_t>{} : std::span<const uint8_t>(it->second);
    };
    if (!sm::load_q1_menu_art(find, &art, &error)) {
      lab.fail("the fixture's pictures did not load: " + error,
               "check q1_menu_fixture_files in games/shooters_edge/games/q1/menu/q1_menu_art.cpp. "
               "Skill: ui.");
      return;
    }
    art.pages = &sm::q1_classic_pages();  // Quake's pictures, drawn by its own pages
    sets.push_back({"fixture", std::move(art), ge::lab::Det::deterministic});
  }
  PackFiles pack;
  if (!lab.arg("pack").empty()) {
    std::string error;
    sm::ClassicArt art;
    if (!ge::enhance::open_source(lab.arg("pack"), &pack.src, &error) ||
        !ge::vfs::read_pak(pack.src.pack, &pack.dir, &error) ||
        !sm::load_q1_menu_art(pack.find(), &art, &error))
      lab.fail("the pack's menu pictures did not load: " + error,
               "give --pack the release zip, an installed folder or its pak0.pak. Skill: ui.");
    else {
      art.pages = &sm::q1_classic_pages();
      sets.push_back({"pack", std::move(art), ge::lab::Det::measured});
    }
    // And enhanced, when classic-enhance's pictures stage has run on the pack here.
    const std::filesystem::path cache = ge::classic::find_cache(pack.src.pack);
    const sm::PictureUpgrade upgrade = [&cache](std::string_view name, int w, int h,
                                                ui::Image* out) {
      ge::assets::Image big;
      const uint32_t k = ge::classic::cached_picture(cache, name, static_cast<uint32_t>(w),
                                                     static_cast<uint32_t>(h), &big);
      if (k != 0) *out = {big.width, big.height, std::move(big.rgba)};
      return k;
    };
    sm::ClassicArt enhanced;
    if (!cache.empty() && sets.back().name == "pack" &&
        sm::load_q1_menu_art(pack.find(), &enhanced, &error, upgrade) && enhanced.density > 1) {
      enhanced.pages = &sm::q1_classic_pages();
      sets.push_back({"enhanced", std::move(enhanced), ge::lab::Det::measured});
    }
  }

  // The pack as the menu's files too: the setup page's live figure is read from them.
  ge::vfs::SearchPath pack_files;
  if (!pack.src.content().empty()) {
    std::string error;
    if (!ge::vfs::add_archive(&pack_files, "pak0.pak", pack.src.content(), "id1", &error))
      lab.note("the pack is not the menu's files (" + error +
               "): the setup page's figure is the "
               "pack's still one");
  }

  int problems = 0;
  const auto snap = [&](Game& g, const Viewport& v, const std::string& id, const std::string& title,
                        const std::string& caption, const std::string& look, const std::string& art,
                        ge::lab::Det det) {
    ui::DrawList dl;
    dl.begin(v.w, v.h);
    g.menu.settle();
    g.menu.draw(dl, v.w, v.h, 0.25);
    for (const std::string& p : g.menu.problems()) {
      problems++;
      lab.fail(cat({look, " look at ", v.name(), ", ", id, ": ", p}),
               "shorten the row in games/shooters_edge/menu/main_menu.cpp (kEntries) or fix the "
               "view; rerun `make lab LAB=se-menu`. Skill: ui.");
    }
    ui::Image img = arena(v.w, v.h);
    ui::render(dl, img);
    lab.shot({id,
              title,
              caption,
              "the dimmed rows faded and skipped by the focus; nothing off the screen; the values "
              "the cvars hold",
              {{"look", look},
               {"art", art},
               {"viewport", v.name()},
               {"problems", std::to_string(g.menu.problems().size())}}},
             picture_of(std::move(img)), det);
  };

  // The modern look, then the classic look in each set of pictures.
  for (int pass = -1; pass < static_cast<int>(sets.size()); pass++) {
    const bool classic = pass >= 0;
    const std::string look = classic ? "classic" : "modern";
    const std::string art = classic ? sets[static_cast<size_t>(pass)].name : "none";
    const ge::lab::Det det =
        classic ? sets[static_cast<size_t>(pass)].det : ge::lab::Det::deterministic;
    for (const Viewport& v : viewports) {
      if (classic && v.h > v.w) continue;  // the classic screen is landscape
      Game g;
      if (one_game) g.menu.set_select_game(false);  // --one-game: no SELECT GAME
      if (classic) g.menu.set_art(sets[static_cast<size_t>(pass)].art);
      if (classic && art != "fixture") g.host.files = &pack_files;
      int dimmed = 0, rows = 0;
      for (const PageShot& ps : kPages) {
        const bool game_list = std::string_view(ps.page) == "game-list";  // under "games"
        if (game_list || std::string_view(ps.page) == "games")
          g.menu.games().set_lister([] {
            return std::vector<sm::GameRow>{
                {.id = "q1", .install = "/games/classic", .edition = "Full game", .playing = true},
                {.id = "q1", .install = "/games/classic", .pack = "a", .pack_name = "First Pack"},
                {.id = "q1", .install = "/games/classic", .pack = "b", .pack_name = "Second Pack"},
                {.id = "q2", .install = "/games/q2", .edition = "Full game", .remixed = true},
                {.id = "q3", .install = "/games/q3"}};
          });
        // NEW GAME's question is opened from the single-player page, so its NO goes back there.
        const bool asked = std::string_view(ps.page) == "newgame";
        g.menu.show(g.host, asked ? "single" : game_list ? "games" : ps.page);
        if (game_list) {
          ge::ui::MenuInput enter;
          enter.accept = true;
          g.menu.update(enter, false, g.host, 0);
        }
        if (asked) g.menu.main().open("newgame");
        if (*ps.focus) g.menu.main().focus(ps.focus);
        if (std::string_view(ps.page) == "setup") g.menu.update({}, false, g.host, 0);  // figure
        for (const ui::Item& it : g.menu.main().top().items) {
          if (it.kind == ui::ItemKind::label || it.kind == ui::ItemKind::back) continue;
          rows++;
          dimmed += it.disabled ? 1 : 0;
        }
        const std::string id =
            cat({look, classic ? "-" : "", classic ? art : "", "-", ps.page, "-", v.name()});
        const char* caption =
            one_game && std::string_view(ps.page) == "main"
                ? "The root of one game's own build: no SELECT GAME, then SINGLE PLAYER, "
                  "MULTIPLAYER, DEMOS, OPTIONS, HELP and QUIT, the focus on MULTIPLAYER."
                : ps.caption;
        snap(g, v, id, cat({"THE ", look, " MENU, ", ps.page, ", AT ", v.name()}), caption, look,
             art, det);
      }
      if (classic && g.menu.figure().ready()) {
        // The setup page's figure turned by a drag, firing the rocket launcher.
        g.menu.show(g.host, "setup");
        g.menu.main().focus("figweapon");
        if (ui::Item* w = g.menu.main().top().find("figweapon"); w != nullptr) w->choice = 6;
        g.menu.update({}, false, g.host, 0);
        g.menu.figure().hold(150, 0);
        g.menu.figure().fire();
        g.menu.update({}, false, g.host, 0.25);
        snap(g, v, cat({look, "-", art, "-setup-turned-", v.name()}),
             "THE SETUP PAGE'S FIGURE, TURNED AND FIRING",
             "The player's model drawn live in the chosen colours, turned by a drag and playing "
             "the rocket launcher's attack frames.",
             look, art, det);
      }
      if (classic) {
        // Two more help pages, as the arrows turn them.
        g.menu.show(g.host, "help");
        ui::MenuInput right;
        right.right = true;
        g.menu.update(right, false, g.host, 1.0 / 60);
        snap(g, v, cat({look, "-", art, "-help-2-", v.name()}), "THE CLASSIC HELP, PAGE 2",
             "The help pages are the pack's own pictures, one at a time.", look, art, det);
      } else {
        // CUSTOMIZE CONTROLS waiting for the key of the row pressed.
        g.menu.show(g.host, "controls");
        g.menu.main().focus("c5");
        ui::MenuInput accept;
        accept.accept = true;
        g.menu.update(accept, false, g.host, 1.0 / 60);
        snap(g, v, "modern-controls-waiting-" + v.name(), "CUSTOMIZE CONTROLS: PRESS A KEY",
             "JUMP pressed: the row waits for the key (ESCAPE leaves it as it was, BACKSPACE "
             "clears it).",
             look, art, det);
      }
      if (pass <= 0) lab.metric(look + "." + v.name() + ".dimmed-rows", dimmed, "count");
      if (pass <= 0) lab.metric(look + "." + v.name() + ".rows", rows, "count");
    }
  }
  // The first start with no game's files: the window opens SELECT GAME on its own, the note
  // naming the games this build plays and ADD GAME, the folder picker, under the focus.
  for (const Viewport& v : viewports) {
    Game g;
    if (one_game) g.menu.set_select_game(false);
    g.menu.games().set_lister([] { return std::vector<sm::GameRow>{}; });
    g.menu.show_setup(g.host, shooters_edge::client::first_run_note());
    snap(g, v, "modern-first-run-" + v.name(), "THE FIRST START, NO GAME FOUND, AT " + v.name(),
         "No game's files on this computer: SELECT GAME opens by itself, says which games this "
         "build plays and where to find them, and ADD GAME opens the folder picker.",
         "modern", "none", ge::lab::Det::deterministic);
  }
  lab.metric("problems", problems, "count");

  // The campaign's screens (level_screens.hpp) over the game: in the engine's type, then in each
  // set of pictures.
  const sm::LevelStats stats{
      .minutes = 3, .seconds = 7, .secrets = 2, .total_secrets = 6, .kills = 41, .total_kills = 52};
  // A stand-in episode's end, written for the lab.
  constexpr std::string_view kFinale =
      "The last gate folds shut behind you and\nthe hall falls silent. The stone in your\n"
      "hand is warm, and somewhere below the\nfloor a bell rings once. One of four.\n"
      "Three more wait beyond the dark.";
  for (int pass = -1; pass < static_cast<int>(sets.size()); pass++) {
    const sm::ClassicArt none;
    const sm::ClassicArt& art = pass < 0 ? none : sets[static_cast<size_t>(pass)].art;
    const std::string name = pass < 0 ? "none" : sets[static_cast<size_t>(pass)].name;
    const ge::lab::Det det =
        pass < 0 ? ge::lab::Det::deterministic : sets[static_cast<size_t>(pass)].det;
    for (const Viewport& v : viewports) {
      if (v.h > v.w) continue;
      const auto screen = [&](const char* what, const std::string& title,
                              const std::string& caption, const auto& draw) {
        ui::DrawList dl;
        dl.begin(v.w, v.h);
        draw(dl);
        ui::Image img = arena(v.w, v.h);
        ui::render(dl, img);
        lab.shot(
            {cat({"level-", what, "-", name, "-", v.name()}),
             title,
             caption,
             "the figures beside their labels, the text centred and typed, the scorebar in the "
             "status bar's place, the board's columns under their header",
             {{"art", name}, {"viewport", v.name()}}},
            picture_of(std::move(img)), det);
      };
      screen("intermission", "THE INTERMISSION, " + name + ", AT " + v.name(),
             "The level done: the title, the labels and the completed time, the secrets found "
             "and the kills, 3:07, 2/6, 41/52, in the big figures.",
             [&](ui::DrawList& dl) { sm::draw_intermission(dl, art, v.w, v.h, stats); });
      screen("finale", "THE FINALE, TYPED, " + name + ", AT " + v.name(),
             "An episode's end: its title picture at the top, its text typed out at eight "
             "characters a second, here 12.5 s in (100 characters), each line centred by its "
             "whole width; five lines start under the title (four or fewer at 35% down).",
             [&](ui::DrawList& dl) { sm::draw_level_text(dl, art, v.w, v.h, kFinale, 100, true); });
      screen("solo", "THE SOLO SCOREBAR AND THE LEVEL'S FIGURES, " + name + ", AT " + v.name(),
             "The scores key held in a campaign: the status bar's place taken by the scorebar "
             "(monsters, secrets, the time, the map's title) and, with scr_levelstats 1, the "
             "intermission's figures live over the view.",
             [&](ui::DrawList& dl) {
               sm::draw_level_stats(dl, art, v.w, v.h, "the Grey Halls", stats);
               // As the window draws it: the game's own look's card already holds the strip's
               // figures.
               if (!art.glyphs.empty())
                 sm::draw_solo_scorebar(dl, art, v.w, v.h, "the Grey Halls", stats);
             });
      screen(
          "pause", "THE PAUSE PLAQUE, " + name + ", AT " + v.name(),
          "A campaign paused (and scr_showpause 1): the pack's picture in the middle of the view "
          "above the status bar.",
          [&](ui::DrawList& dl) { sm::draw_plaque(dl, art, v.w, v.h, "pause"); });
      screen("loading", "THE LOADING PLAQUE, " + name + ", AT " + v.name(),
             "A campaign's level being made: the pack's picture where the pause plaque goes.",
             [&](ui::DrawList& dl) { sm::draw_plaque(dl, art, v.w, v.h, "loading"); });
      sm::BoardView plain_view, team_view, large_view;
      screen("scores", "THE SCOREBOARD, " + name + ", AT " + v.name(),
             "The scores key held in a match: the ranking picture, the header and its rules, a "
             "row a player by frags (the ping, the loss, the minutes, the colour box with the "
             "frags, the player's own bracketed, the name), the spectator last; the scorebar "
             "with the map's clock.",
             [&](ui::DrawList& dl) {
               const sm::Scoreboard b = lab_board(false);
               sm::draw_scoreboard(dl, art, v.w, v.h, b, plain_view);
               sm::draw_scorebar(dl, art, v.w, v.h, b);
             });
      screen("teams", "THE TEAMS' SCOREBOARD, " + name + ", AT " + v.name(),
             "Teamplay on and the player dead: the teams by frags (their pings' low, mean and "
             "high, the player's team bracketed), then the players with their team column.",
             [&](ui::DrawList& dl) {
               const sm::Scoreboard b = lab_board(true);
               sm::draw_team_scoreboard(dl, art, v.w, v.h, b, team_view);
               sm::draw_scorebar(dl, art, v.w, v.h, b);
             });
      screen("large", "THE LARGE GAME, " + name + ", AT " + v.name(),
             "Twenty players: the rows reach the bottom, so the board closes them to 8 px with "
             "thinner top colours, and keeps that for the session.",
             [&](ui::DrawList& dl) {
               const sm::Scoreboard b = lab_large_board();
               ui::DrawList scratch;
               scratch.begin(v.w, v.h);
               sm::draw_scoreboard(scratch, art, v.w, v.h, b, large_view);  // turns it on
               sm::draw_scoreboard(dl, art, v.w, v.h, b, large_view);
             });
    }
  }
}

const ge::lab::LabSpec kSpec{
    "se-menu",
    ge::lab::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/menu (the main menu's pages, both looks) over engine/ui's menus",
    "ui",
    "Does Shooter's Edge's main menu read in the modern look and in the pack's own pictures, with "
    "every row the game cannot do yet dimmed?",
    {{"viewports", "1280x720,1920x1080,390x844", "the screen sizes, comma-separated WxH"},
     {"pack", "",
      "the player's classic pack (the release zip, an installed folder or its pak0.pak): the "
      "classic look drawn again in its own pictures (never committed or published beyond a "
      "private page)"},
     {"one-game", "0",
      "1: one game's own build (SE_GAMES naming one game): the root without SELECT GAME"}},
    "--viewports=1280x720,390x844",
    run,
};
GE_LAB(kSpec);

}  // namespace
