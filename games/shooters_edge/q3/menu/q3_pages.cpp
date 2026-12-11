// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later): the menus' words and the setting
// each row writes.
// Changed for gameengine2: kept as data in this engine's own tables; every routine is ours.
//
// Quake III Arena's main menu (`q3_menu`, q3_pages.hpp): its own pages and rows in the game's
// words, laid over the pages Shooter's Edge shares with Quake (the match a player hosts, the
// picture, classic remix, the questions). A page defined here replaces Quake's page of the same id.
//
// - The root holds the game's rows after SELECT GAME: single player, multiplayer, setup, demos,
//   cinematics, mods and exit.
// - SINGLE PLAYER opens CHOOSE LEVEL: the arenas the packs' lists made for one player, in their
//   tiers of four (training first, the final last), the tier's pictures beside the rows, the
//   score the arena is played to and who waits there; FIGHT starts the arena to that score, and
//   SKIRMISH opens the hosting page for a match by the player's own rules. A tier past the first
//   arena not yet won is shut (ACCESS DENIED); RESET asks, then starts the ladder over.
// - SETUP opens the player's page (name, handicap, the figure and its skin picked from the files),
// the controls (the keys, then the
//   mouse's rows), SYSTEM, and the game options: one row a setting, some inverted ("high quality
//   sky" is the fast sky switched off).
// - SYSTEM SETUP is four pages, GRAPHICS (the shared picture page with the video mode by the
//   game's own numbers, the walls' detail and their filter before it), DISPLAY (brightness and
//   the view's size), SOUND and NETWORK (the data rate), each reached from the others by its tab
//   row (`tab:<page>`, opened in place of the page up; the look puts them at the left).
// - ESCAPE in an arena opens the in-game page `game` (`MenuTable::in_level`): start (the side
//   joined), bots added and removed, setup, the server's settings, the arena restarted or left.
// - ADD BOTS picks a bot by name from the packs' bot lists, its skill in the game's five words and
//   its side in a team game; ACCEPT adds it and the page stays for the next. The bot joins the
//   server this machine started (`hostline`): a window plays its own matches on that server.
// - REMOVE BOTS picks a bot of the match joined by name; DELETE sends it away (`kickbot`). TEAM
//   ORDERS picks Everyone or a bot of the player's side, then an order of the game type, said in
//   team chat (`teamorder`). Both read the match as the game's screen keeps it (q3_roster.hpp).
// - GAME SERVER (the hosting page) asks the game type in the game's four (free for all,
//   tournament, team deathmatch, capture the flag) in place of Quake's rows for deathmatch or
//   cooperative, teamplay and the monsters' skill.
//   The MAP row offers the maps the packs' arena lists say were made for the game type picked
//   (q3_arenas.hpp), and the look shows their pictures beside the rows. BOTS opens the match's
//   bots: their skill in the game's five words and the eleven places beside the player's, each
//   open, shut or a bot by name (the arena's own at first; a team game's sides by halves). START
//   hands the server `sv_mapstart`, the lines that seat them once the map is up.
// - MULTIPLAYER has SPECIFY beside the browser: the page a server's address and port are typed
//   on, and FIGHT, which joins it.
// - Every row whose setting or command the game does not have yet is dimmed by its `needs`, so
//   it lights up the day that name is registered.
//
// ge:summary Quake III Arena's main menu table: root, setup, game options, in-game and team pages
// ge:keywords q3-menu quake-iii-arena menu pages setup game-options in-game-page team-page
// ge:keywords hosting-page game-type g_gametype handicap crosshair simple-items marks brass
// ge:keywords dynamic-lights fast-sky bots restart specify-server address port connect
// ge:keywords choose-level single-player tiers training final fight skirmish add-bots bot-skill
// ge:keywords remove-bots team-orders kickbot teamorder host-bots player-slots sv_mapstart
// ge:keywords system-setup tabs graphics display network r_mode r_picmip r_texturemode r_gamma
// ge:keywords cg_viewsize rate data-rate brightness screen-size
// ge:skill ui console
// ge:test tests/shooters_edge_q3_menu_test.cpp
#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/menu/config_pages.hpp"
#include "shooters_edge/q3/defs/q3_video_modes.hpp"
#include "shooters_edge/q3/hud/q3_roster.hpp"
#include "shooters_edge/q3/menu/q3_arenas.hpp"
#include "shooters_edge/q3/menu/q3_bot_names.hpp"
#include "shooters_edge/q3/menu/q3_credits.hpp"
#include "shooters_edge/q3/menu/q3_error_box.hpp"
#include "shooters_edge/q3/menu/q3_figures.hpp"
#include "shooters_edge/q3/menu/q3_look.hpp"
#include "shooters_edge/q3/menu/q3_model_page.hpp"
#include "shooters_edge/q3/menu/q3_pages.hpp"
#include "shooters_edge/q3/menu/q3_postgame.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"

namespace shooters_edge::menu {

namespace {

using ge::ui::ItemKind;

// The crosshair's pictures: none, then the game's ten by letter.
constexpr Choice kCrosshairs[] = {{"NONE", "0"}, {"A", "1"}, {"B", "2"}, {"C", "3"},
                                  {"D", "4"},    {"E", "5"}, {"F", "6"}, {"G", "7"},
                                  {"H", "8"},    {"I", "9"}, {"J", "10"}};
// How long a spent shell lies, in milliseconds: gone at once, or the game's two and a half seconds.
constexpr Choice kFilters[] = {{"BILINEAR", "GL_LINEAR_MIPMAP_NEAREST"},
                               {"TRILINEAR", "GL_LINEAR_MIPMAP_LINEAR"}};
constexpr Choice kRates[] = {{"<= 28.8K", "2500"},
                             {"33.6K", "3000"},
                             {"56K", "4000"},
                             {"ISDN", "5000"},
                             {"LAN/CABLE/XDSL", "25000"}};
constexpr Choice kBrass[] = {{"OFF", "0"}, {"ON", "2500"}};
// Whose names the upper left lists in a team game.
constexpr Choice kTeamOverlay[] = {
    {"OFF", "0"}, {"UPPER RIGHT", "1"}, {"LOWER RIGHT", "2"}, {"LOWER LEFT", "3"}};
// A stronger player's handicap: the share of health and damage kept, in steps of five.
constexpr Choice kHandicap[] = {{"NONE", "100"}, {"95", "95"}, {"90", "90"}, {"85", "85"},
                                {"80", "80"},    {"75", "75"}, {"70", "70"}, {"65", "65"},
                                {"60", "60"},    {"55", "55"}, {"50", "50"}, {"45", "45"},
                                {"40", "40"},    {"35", "35"}, {"30", "30"}, {"25", "25"},
                                {"20", "20"},    {"15", "15"}, {"10", "10"}, {"5", "5"}};

// A bot's skill in the game's five words, by the number `addbot` takes.
// The colour of the player's rail and its trail, in the order of the page's colour bar.
constexpr Choice kEffects[] = {{"RED", "4"},  {"YELLOW", "6"},  {"GREEN", "2"}, {"TEAL", "3"},
                               {"BLUE", "1"}, {"MAGENTA", "5"}, {"WHITE", "7"}};
constexpr Choice kBotSkills[] = {{"I CAN WIN", "1"},
                                 {"BRING IT ON", "2"},
                                 {"HURT ME PLENTY", "3"},
                                 {"HARDCORE", "4"},
                                 {"NIGHTMARE!", "5"}};

// The four games a match is hosted as, by the number the rules read.
constexpr Choice kGameTypes[] = {{"FREE FOR ALL", "0"},
                                 {"TOURNAMENT", "1"},
                                 {"TEAM DEATHMATCH", "3"},
                                 {"CAPTURE THE FLAG", "4"}};
// The hosting page's GAME TYPE row, in place of Quake's.
constexpr Entry kHostGameType = {.page = "host",
                                 .id = "g_gametype",
                                 .text = "GAME TYPE",
                                 .kind = ItemKind::choice,
                                 .hint = "Which game the match is, from its first map on.",
                                 .needs = "g_gametype",
                                 .target = Target::server,
                                 .choices = kGameTypes};

// A flag game's capture limit: the game's eight, or a few on either side.
constexpr Choice kCaptureLimits[] = {{"NONE", "0"}, {"1", "1"},   {"2", "2"},   {"3", "3"},
                                     {"5", "5"},    {"8", "8"},   {"10", "10"}, {"15", "15"},
                                     {"20", "20"},  {"25", "25"}, {"50", "50"}, {"100", "100"}};
// The hosting page's rows of the game's own after TIME LIMIT: CAPTURE LIMIT in a flag game in
// place of FRAG LIMIT, FRIENDLY FIRE in a team game (`fill_host` dims each in the other games).
constexpr Entry kHostCaptures = {
    .page = "host",
    .id = "capturelimit",
    .text = "CAPTURE LIMIT",
    .kind = ItemKind::choice,
    .hint = "The match ends when a team has taken the flag this often.",
    .needs = "capturelimit",
    .target = Target::server,
    .choices = kCaptureLimits};
constexpr Entry kHostFriendly = {.page = "host",
                                 .id = "g_friendlyfire",
                                 .text = "FRIENDLY FIRE",
                                 .kind = ItemKind::toggle,
                                 .hint = "Whether a teammate's shots hurt.",
                                 .needs = "g_friendlyfire",
                                 .target = Target::server};

// GAME SERVER's bots, in place of Quake's count of them: their skill, then the eleven places
// beside the player's, each open to a person, shut, or a bot by name (`fill_host_bots`: the
// arena's own bots at first, a team's side in each row's name in a team game). START seats them
// once the map is up (`host_rules`).
constexpr Entry slot_row(std::string_view id) {
  return {.page = "host",
          .id = id,
          .text = "PLAYER",
          .kind = ItemKind::choice,
          .hint =
              "OPEN for a person to join, ---- shut, or the bot that plays here; ENTER "
              "picks the bot by its head.",
          .opens = "selectbot",
          .needs = "hostdedicated"};
}
constexpr Entry kHostBots[] = {{.page = "host",
                                .id = "botskill",
                                .text = "BOT SKILL",
                                .kind = ItemKind::choice,
                                .hint = "How well every bot of the match plays.",
                                .needs = "hostdedicated",
                                .choices = kBotSkills,
                                .starts = "BRING IT ON"},
                               slot_row("slot1"),
                               slot_row("slot2"),
                               slot_row("slot3"),
                               slot_row("slot4"),
                               slot_row("slot5"),
                               slot_row("slot6"),
                               slot_row("slot7"),
                               slot_row("slot8"),
                               slot_row("slot9"),
                               slot_row("slot10"),
                               slot_row("slot11")};

// MULTIPLAYER's door to the page a server's address is typed on.
constexpr Entry kSpecify = {.page = "multi",
                            .id = "specify",
                            .text = "SPECIFY",
                            .hint = "Join a server by its address.",
                            .opens = "specify",
                            .needs = "connect"};

struct Switch {
  std::string_view page, cvar, text, hint;
  bool inverted = false;
};
constexpr Entry row(const Switch& s) {
  return {.page = s.page,
          .id = s.cvar,
          .text = s.text,
          .kind = ItemKind::toggle,
          .hint = s.hint,
          .needs = s.cvar,
          .target = Target::client,
          .inverted = s.inverted};
}
struct Pick {
  std::string_view page, cvar, text, hint;
  std::span<const Choice> from;
};
constexpr Entry row(const Pick& p) {
  return {.page = p.page,
          .id = p.cvar,
          .text = p.text,
          .kind = ItemKind::choice,
          .hint = p.hint,
          .needs = p.cvar,
          .target = Target::client,
          .choices = p.from};
}
struct Dial {
  std::string_view page, cvar, text, hint;
  double from, to, by;
};
constexpr Entry row(const Dial& d) {
  return {.page = d.page,
          .id = d.cvar,
          .text = d.text,
          .kind = ItemKind::slider,
          .hint = d.hint,
          .needs = d.cvar,
          .target = Target::client,
          .min = d.from,
          .max = d.to,
          .step = d.by};
}
struct Door {
  std::string_view page, id, text, to, hint, needs = {};
  bool needs_game = false;
};
constexpr Entry row(const Door& d) {
  return {.page = d.page,
          .id = d.id,
          .text = d.text,
          .hint = d.hint,
          .opens = d.to,
          .needs = d.needs,
          .needs_game = d.needs_game};
}
// A console line run, the menu closed after it.
struct Order {
  std::string_view page, id, text, line, needs, hint;
};
constexpr Entry row(const Order& o) {
  return {.page = o.page,
          .id = o.id,
          .text = o.text,
          .hint = o.hint,
          .line = o.line,
          .needs = o.needs,
          .closes = true};
}
// A film on CINEMATICS (`line` plays it): played over the page, which stays open beneath it.
constexpr Entry film(std::string_view id, std::string_view text, std::string_view line,
                     std::string_view hint) {
  return {.page = "cinematics",
          .id = id,
          .text = text,
          .hint = hint,
          .line = line,
          .needs = "cinematic"};
}
// A text setting typed in place on its page: read when the page opens, written by ENTER and when
// the page is left.
struct Typed {
  std::string_view page, cvar, text, hint;
};
constexpr Entry row(const Typed& t) {
  return {.page = t.page,
          .id = t.cvar,
          .text = t.text,
          .kind = ItemKind::text,
          .hint = t.hint,
          .needs = t.cvar,
          .target = Target::client};
}
// One of SELECT BOT's sixteen heads (`fill_select_bot` names it; empty past the last bot).
constexpr Entry pick_row(std::string_view id) {
  return {.page = "selectbot", .id = id, .text = "", .kind = ItemKind::action, .hint = "This bot."};
}
// One of PLAYER MODEL's sixteen heads (`q3_fill_model_page` names it; empty past the last).
constexpr Entry model_row(std::string_view id) {
  return {.page = "playermodel",
          .id = id,
          .text = "",
          .kind = ItemKind::action,
          .hint = "Wear this figure."};
}
constexpr Entry leave(std::string_view page, std::string_view text = "BACK") {
  return {.page = page, .id = "back", .text = text, .kind = ItemKind::back};
}

// SYSTEM SETUP's four pages, each a tab row on all four (`tab:<page>`: opened in its place).
constexpr Entry tab(std::string_view page, int which) {
  constexpr std::string_view kIds[] = {"tab:video", "tab:display", "tab:sound", "tab:network"};
  constexpr std::string_view kWords[] = {"GRAPHICS", "DISPLAY", "SOUND", "NETWORK"};
  return {.page = page,
          .id = kIds[which],
          .text = kWords[which],
          .hint = "Another page of the system's settings."};
}

constexpr Entry kQ3[] = {
    // The root.
    {.page = "main",
     .id = "games",
     .text = "SELECT GAME",
     .hint = "Pick the game you play and find it on this computer."},
    row(Door{"main", "single", "SINGLE PLAYER", "single", "The arenas, tier by tier.", "sv", true}),
    row(Door{"main", "multi", "MULTIPLAYER", "multi", "Join a match, or host one.", {}, true}),
    row(Door{"main", "options", "SETUP", "options", "You, your keys, the picture and the game."}),
    {.page = "main",
     .id = "demos",
     .text = "DEMOS",
     .hint = "Watch a recorded match.",
     .needs = "playdemo"},
    row(Door{"main", "cinematics", "CINEMATICS", "cinematics", "The game's films."}),
    // Shown only when the mission pack is installed beside the game (build_menu): it starts the
    // game again over the pack's folder.
    {.page = "main",
     .id = "pack_missionpack",
     .text = "TEAM ARENA",
     .hint = "The mission pack: its team games, weapons and arenas."},
    {.page = "main", .id = "mods", .text = "MODS", .hint = "The mods beside the game."},
    row(Door{"main", "quit", "EXIT", "quit", "Leave the game."}),

    // Setup.
    row(Door{"options", "player", "PLAYER", "setup", "Your name, handicap and figure."}),
    row(Door{"options", "input", "CONTROLS", "input", "Your keys and the mouse."}),
    row(Door{"options", "video", "SYSTEM", "video", "The picture, the sound and the network."}),
    row(Door{"options", "prefs", "GAME OPTIONS", "prefs", "What the game draws, and how."}),
    row(Door{"options", "loadconfig", "LOAD", "loadconfig", "Run a config file of your own."}),
    row(Door{"options", "saveconfig", "SAVE", "saveconfig",
             "Write your keys and settings to a file."}),
    row(Door{"options", "defaults", "DEFAULTS", "defaults",
             "Every setting on these pages and every key back to its default."}),
    {.page = "options", .id = "gap", .kind = ItemKind::label},
    {.page = "options",
     .id = "screenshots",
     .text = "SCREENSHOTS",
     .hint = "The pictures you have taken."},
    row(Door{"options", "remix", "CLASSIC REMIX", "remix",
             "Another game's weapons, items or movement in this one.", "cr_enabled"}),
    row(Door{"options", "server", "SERVER SETTINGS", "server", "The rules of the match you host.",
             "sv"}),
    leave("options"),

    // The player.
    row(Typed{"setup", "name", "NAME", "Your name, as the others see it."}),
    row(Pick{"setup", "handicap", "HANDICAP",
             "Play with less health and do less harm, to even a match.", kHandicap}),
    row(Pick{"setup", "color1", "EFFECTS", "The colour of your rail and its trail.", kEffects}),
    // The figure and its skin (q3_figures.hpp), read off the game's files, written to `model`.
    {.page = "setup",
     .id = "model",
     .text = "MODEL",
     .kind = ItemKind::choice,
     .hint = "The figure the others see.",
     .needs = "model"},
    {.page = "setup",
     .id = "figskin",
     .text = "SKIN",
     .kind = ItemKind::choice,
     .hint = "What that figure wears.",
     .needs = "model"},
    {.page = "setup",
     .id = "playermodel",
     .text = "PLAYER MODEL",
     .hint = "Every figure and skin by its head.",
     .opens = "playermodel",
     .needs = "model"},
    leave("setup"),

    // PLAYER MODEL: every figure and skin by its head, sixteen a page (q3_model_page.hpp).
    model_row("pick1"),
    model_row("pick2"),
    model_row("pick3"),
    model_row("pick4"),
    model_row("pick5"),
    model_row("pick6"),
    model_row("pick7"),
    model_row("pick8"),
    model_row("pick9"),
    model_row("pick10"),
    model_row("pick11"),
    model_row("pick12"),
    model_row("pick13"),
    model_row("pick14"),
    model_row("pick15"),
    model_row("pick16"),
    {.page = "playermodel", .id = "prev", .text = "<", .hint = "The figures before."},
    {.page = "playermodel", .id = "next", .text = ">", .hint = "The figures after."},
    leave("playermodel"),

    // The controls: the keys, then the mouse.
    row(Door{"input", "controls", "CUSTOMIZE CONTROLS", "controls",
             "Bind a key to each move: ENTER, then the key.", "+forward"}),
    row(Dial{"input", "sensitivity", "MOUSE SPEED", "How fast the mouse turns you.", 0.5, 20, 0.5}),
    row(Switch{"input", "m_filter", "SMOOTH MOUSE", "Each turn evened with the one before."}),
    row(Switch{"input", "m_invert", "INVERT MOUSE", "Mouse forward looks down."}),
    row(Switch{"input", "cl_run", "ALWAYS RUN", "Run unless the walk key is held."}),
    row(Switch{"input", "cl_freelook", "FREE LOOK", "The mouse looks up and down."}),
    row(Switch{"input", "cg_autoswitch", "AUTOSWITCH WEAPONS",
               "A weapon you pick up is taken in hand at once."}),
    leave("input"),

    // SYSTEM SETUP's DISPLAY, SOUND and NETWORK (GRAPHICS is the shared picture page: q3_menu).
    tab("display", 0),
    tab("display", 1),
    tab("display", 2),
    tab("display", 3),
    row(Dial{"display", "r_gamma", "BRIGHTNESS", "How bright the picture is.", 0.5, 2, 0.1}),
    row(Dial{"display", "cg_viewsize", "SCREEN SIZE", "How much of the screen the view fills.", 30,
             100, 10}),
    leave("display"),
    tab("network", 0),
    tab("network", 1),
    tab("network", 2),
    tab("network", 3),
    row(Pick{"network", "rate", "DATA RATE", "How fast your connection is.", kRates}),
    leave("network"),
    tab("sound", 0),
    tab("sound", 1),
    tab("sound", 2),
    tab("sound", 3),
    row(Dial{"sound", "volume", "EFFECTS VOLUME", "How loud the game's sounds are.", 0, 1, 0.1}),
    row(Dial{"sound", "bgmvolume", "MUSIC VOLUME", "How loud the music is.", 0, 1, 0.1}),
    leave("sound"),

    // The game options.
    row(Pick{"prefs", "cg_drawcrosshair", "CROSSHAIR", "The crosshair's picture.", kCrosshairs}),
    row(Switch{"prefs", "cg_simpleitems", "SIMPLE ITEMS",
               "Items drawn as flat pictures in place of their models."}),
    row(Switch{"prefs", "cg_marks", "MARKS ON WALLS", "Shots and blasts leave their marks."}),
    row(Pick{"prefs", "cg_brasstime", "EJECTING BRASS", "Spent shells fall from the weapon.",
             kBrass}),
    row(Switch{"prefs", "r_dynamiclight", "DYNAMIC LIGHTS",
               "Shots and blasts light the walls round them."}),
    row(Switch{"prefs", "cg_drawcrosshairnames", "IDENTIFY TARGET",
               "The name of whoever is under the crosshair."}),
    row(Switch{"prefs", "r_fastsky", "HIGH QUALITY SKY",
               "The sky's moving layers and what shows through portals.", true}),
    row(Switch{"prefs", "r_finish", "SYNC EVERY FRAME",
               "Each frame waited for before the next is started."}),
    row(Switch{"prefs", "cg_forcemodel", "FORCE PLAYER MODELS",
               "Everyone drawn as your own figure."}),
    row(Pick{"prefs", "cg_drawteamoverlay", "DRAW TEAM OVERLAY",
             "Your team's health, armour and places, and the corner it sits in.", kTeamOverlay}),
    row(Switch{"prefs", "cl_allowdownload", "AUTOMATIC DOWNLOADING",
               "Arenas you lack are fetched from the server."}),
    row(Switch{"prefs", "cg_lagometer", "LAGOMETER", "The connection's graph at the lower right."}),
    leave("prefs"),

    // ESCAPE in an arena.
    row(Door{"game", "start", "START", "team", "Pick your side and play.", "team"}),
    row(Door{"game", "addbot", "ADD BOTS", "addbots", "Bots join the arena, by name.", "hostline"}),
    row(Door{"game", "removebots", "REMOVE BOTS", "removebots", "Bots leave the arena, by name.",
             "kickbot"}),
    row(Door{"game", "orders", "TEAM ORDERS", "orders", "Tell your team's bots what to do.",
             "teamorder"}),
    row(Door{"game", "options", "SETUP", "options", "You, your keys, the picture and the game."}),
    row(Door{"game", "server", "SERVER INFO", "server", "The rules of this match.", "sv"}),
    row(Door{"game", "restart", "RESTART ARENA", "restart", "The match again from its start.",
             "hostline"}),
    leave("game", "RESUME GAME"),
    row(Order{"game", "disconnect", "LEAVE ARENA", "disconnect", "disconnect",
              "Leave the match for the main menu."}),
    row(Door{"game", "quit", "EXIT GAME", "quit", "Leave the game."}),

    // SELECT BOT: the packs' bots by head, sixteen a page; a head picked and ACCEPT seats it in
    // the place the page was opened from (`act_q3`, `fill_select_bot`).
    pick_row("pick1"),
    pick_row("pick2"),
    pick_row("pick3"),
    pick_row("pick4"),
    pick_row("pick5"),
    pick_row("pick6"),
    pick_row("pick7"),
    pick_row("pick8"),
    pick_row("pick9"),
    pick_row("pick10"),
    pick_row("pick11"),
    pick_row("pick12"),
    pick_row("pick13"),
    pick_row("pick14"),
    pick_row("pick15"),
    pick_row("pick16"),
    {.page = "selectbot", .id = "prev", .text = "<", .hint = "The bots before."},
    {.page = "selectbot", .id = "next", .text = ">", .hint = "The bots after."},
    {.page = "selectbot", .id = "accept", .text = "ACCEPT", .hint = "The bot takes the place."},
    leave("selectbot"),

    // GAME SERVER's first step, as the game's: the game type and the map picked by its picture,
    // four at a time (`pic<n>`) with the arrows between the fours, then NEXT to the match's rules
    // and bots (the hosting page, whose GAME TYPE and MAP rows these set: `act_q3`).
    {.page = "hostmap",
     .id = "gametype",
     .text = "GAME TYPE",
     .kind = ItemKind::choice,
     .hint = "Which game the match is, from its first map on.",
     .choices = kGameTypes},
    {.page = "hostmap", .id = "pic1", .hint = "The map the match starts on."},
    {.page = "hostmap", .id = "pic2", .hint = "The map the match starts on."},
    {.page = "hostmap", .id = "pic3", .hint = "The map the match starts on."},
    {.page = "hostmap", .id = "pic4", .hint = "The map the match starts on."},
    {.page = "hostmap", .id = "prev", .text = "<", .hint = "The maps before."},
    {.page = "hostmap", .id = "next", .text = ">", .hint = "The maps after."},
    leave("hostmap"),
    {.page = "hostmap",
     .id = "go",
     .text = "NEXT",
     .hint = "The match's rules and its bots.",
     .opens = "host"},

    // CHOOSE LEVEL, laid out as the game's own: the arrows between the tiers round the tier's
    // arena pictures (`arena<n>`, a picture each, its name empty when the tier holds fewer), the
    // player's head under the arena's bots, and the four round buttons along the bottom. The tier,
    // the arena, its score and its bots are kept by `fill_levels` in the labels the look leaves
    // out.
    {.page = "single", .id = "prev", .text = "<", .hint = "The tier before."},
    {.page = "single", .id = "arena1", .hint = "The arena you fight in."},
    {.page = "single", .id = "arena2", .hint = "The arena you fight in."},
    {.page = "single", .id = "arena3", .hint = "The arena you fight in."},
    {.page = "single", .id = "arena4", .hint = "The arena you fight in."},
    {.page = "single", .id = "next", .text = ">", .hint = "The tier after."},
    {.page = "single", .id = "tier", .text = "TIER", .kind = ItemKind::label},
    {.page = "single", .id = "map", .text = "ARENA", .kind = ItemKind::label},
    {.page = "single", .id = "score", .text = "FRAG LIMIT", .kind = ItemKind::label},
    {.page = "single", .id = "bots", .text = "OPPONENTS", .kind = ItemKind::label},
    // The player's head and name under the arena's bots (`fill_levels` names it), a way to the
    // player's page.
    row(Door{"single", "player", "PLAYER", "setup", "Your name, handicap and figure."}),
    leave("single"),
    row(Door{"single", "reset", "RESET", "spreset", "Start the ladder over."}),
    row(Door{"single", "skirmish", "SKIRMISH", "hostmap", "Bots on any map, by your own rules.",
             "sv"}),
    {.page = "single",
     .id = "fight",
     .text = "FIGHT",
     .hint = "Pick the bots' skill, then enter the arena.",
     .opens = "skill"},
    // DIFFICULTY: the bots' skill for the arena CHOOSE LEVEL picked (`g_spSkill`, the one kept
    // white), then FIGHT starts it (`menu_own fight` reads the arena from `ui_spSelection`).
    {.page = "skill",
     .id = "skill1",
     .text = "I CAN WIN",
     .hint = "The bots at their gentlest.",
     .line = "g_spSkill 1"},
    {.page = "skill",
     .id = "skill2",
     .text = "BRING IT ON",
     .hint = "The bots a little sharper.",
     .line = "g_spSkill 2"},
    {.page = "skill",
     .id = "skill3",
     .text = "HURT ME PLENTY",
     .hint = "The bots at their usual.",
     .line = "g_spSkill 3"},
    {.page = "skill",
     .id = "skill4",
     .text = "HARDCORE",
     .hint = "The bots quick and keen.",
     .line = "g_spSkill 4"},
    {.page = "skill",
     .id = "skill5",
     .text = "NIGHTMARE!",
     .hint = "The bots at their deadliest.",
     .line = "g_spSkill 5",
     .sound = "misc/nightmare.wav"},
    {.page = "skill",
     .id = "fight",
     .text = "FIGHT",
     .hint = "Enter the arena.",
     .line = "menu_own fight",
     .needs = "menu_own",
     .closes = true},
    leave("skill"),
    // DEFAULTS asks first: YES puts every setting and key back (`reset`, as Quake's row does).
    {.page = "defaults",
     .id = "ask",
     .text = "WARNING: This will reset *ALL*",
     .kind = ItemKind::label},
    {.page = "defaults",
     .id = "ask2",
     .text = "options to their default values.",
     .kind = ItemKind::label},
    {.page = "defaults",
     .id = "reset",
     .text = "YES",
     .hint = "Every setting and every key back to its default."},
    {.page = "defaults", .id = "no", .text = "NO", .kind = ItemKind::back},
    // The controls' own SET TO DEFAULTS: the keys and the mouse's settings, asked first.
    {.page = "controls",
     .id = "keydefaults",
     .text = "DEFAULTS",
     .hint = "Every key and the mouse's settings back to the game's own.",
     .opens = "keydefaults"},
    {.page = "keydefaults",
     .id = "ask",
     .text = "WARNING: This will reset all",
     .kind = ItemKind::label},
    {.page = "keydefaults",
     .id = "ask2",
     .text = "controls to their default values.",
     .kind = ItemKind::label},
    {.page = "keydefaults",
     .id = "reset",
     .text = "YES",
     .hint = "Every key and the mouse's settings back to the game's own.",
     .line = "bind_defaults; reset sensitivity; reset m_filter; reset m_pitch; reset cl_run; "
             "reset cl_freelook; reset cg_autoswitch",
     .needs = "bind_defaults",
     .answers = true},
    {.page = "keydefaults", .id = "no", .text = "NO", .kind = ItemKind::back},
    // RESTART ARENA asks first: YES starts the match again on the window's own server.
    {.page = "restart",
     .id = "yes",
     .text = "YES",
     .hint = "The match again from its start.",
     .line = "hostline map_restart",
     .needs = "hostline",
     .closes = true},
    {.page = "restart", .id = "no", .text = "NO", .kind = ItemKind::back},
    // RESET asks first: YES forgets every place, medal and film (`menu_own newgame`).
    {.page = "spreset",
     .id = "ask",
     .text = "WARNING: This resets all of the",
     .kind = ItemKind::label},
    {.page = "spreset",
     .id = "ask2",
     .text = "single player game variables.",
     .kind = ItemKind::label},
    {.page = "spreset",
     .id = "ask3",
     .text = "Do this only if you want to",
     .kind = ItemKind::label},
    {.page = "spreset",
     .id = "ask4",
     .text = "start over from the beginning.",
     .kind = ItemKind::label},
    {.page = "spreset",
     .id = "yes",
     .text = "YES",
     .hint = "Forget every place, medal and film.",
     .line = "menu_own newgame; popmenu",
     .needs = "menu_own"},
    {.page = "spreset", .id = "no", .text = "NO", .kind = ItemKind::back},

    // SPECIFY SERVER: a server joined by its address, typed.
    {.page = "specify",
     .id = "address",
     .text = "ADDRESS",
     .kind = ItemKind::text,
     .hint = "The server's name or number."},
    {.page = "specify",
     .id = "port",
     .text = "PORT",
     .kind = ItemKind::text,
     .hint = "The port it listens on.",
     .starts = "27960"},
    {.page = "specify",
     .id = "fight",
     .text = "FIGHT",
     .hint = "Join the server at this address.",
     .line = "connect {address}:{port}",
     .needs = "connect",
     .closes = true},
    leave("specify"),

    // ADD BOTS: a bot of the packs' lists by name, its skill and its side; ACCEPT adds it and the
    // page stays for the next (`fill_add_bots` fills the names and the sides).
    {.page = "addbots",
     .id = "bot",
     .text = "BOT",
     .kind = ItemKind::choice,
     .hint = "The bot that joins."},
    {.page = "addbots",
     .id = "skill",
     .text = "SKILL",
     .kind = ItemKind::choice,
     .hint = "How well it plays.",
     .choices = kBotSkills,
     .starts = "BRING IT ON"},
    {.page = "addbots",
     .id = "side",
     .text = "TEAM",
     .kind = ItemKind::choice,
     .hint = "The side it plays for; FREE in a game without teams."},
    {.page = "addbots",
     .id = "accept",
     .text = "ACCEPT",
     .hint = "The bot joins the arena.",
     .line = "hostline addbot {bot} {skill} {side}",
     .needs = "hostline"},
    leave("addbots"),

    // REMOVE BOTS: a bot of the match by name; DELETE sends it away and the page stays for the
    // next (`fill_remove_bots` fills the names from the match joined).
    {.page = "removebots",
     .id = "bot",
     .text = "BOT",
     .kind = ItemKind::choice,
     .hint = "The bot that leaves."},
    {.page = "removebots",
     .id = "delete",
     .text = "DELETE",
     .hint = "The bot leaves the arena.",
     .line = "kickbot {bot}",
     .needs = "kickbot"},
    leave("removebots"),

    // TEAM ORDERS: Everyone or one of the team's bots, then the order, said in team chat
    // (`fill_orders` fills both rows from the match joined).
    {.page = "orders",
     .id = "who",
     .text = "WHO",
     .kind = ItemKind::choice,
     .hint = "Everyone on your team, or one of its bots."},
    {.page = "orders",
     .id = "order",
     .text = "ORDER",
     .kind = ItemKind::choice,
     .hint = "What they are to do."},
    {.page = "orders",
     .id = "give",
     .text = "GIVE ORDER",
     .hint = "Said to your team.",
     .line = "teamorder {who} {order}",
     .needs = "teamorder",
     .closes = true},
    leave("orders"),

    // START: the side joined.
    row(Order{"team", "red", "JOIN RED", "team red", "team", "Play for the red team."}),
    row(Order{"team", "blue", "JOIN BLUE", "team blue", "team", "Play for the blue team."}),
    row(Order{"team", "free", "JOIN GAME", "team free", "team", "Play, on no team."}),
    row(Order{"team", "spectator", "SPECTATE", "team spectator", "team", "Watch the match."}),
    leave("team"),

    // CINEMATICS: each film played over the page, which stands again when it ends; a tier's film
    // lit once its tier is won (`q3_fill_cinematics`).
    film("idlogo", "ID LOGO", "cinematic idlogo.roq", "The maker's logo."),
    film("intro", "INTRO", "cinematic intro.roq", "The opening film."),
    film("tier1", "TIER 1", "cinematic tier1.roq", "The film of the first tier won."),
    film("tier2", "TIER 2", "cinematic tier2.roq", "The film of the second tier won."),
    film("tier3", "TIER 3", "cinematic tier3.roq", "The film of the third tier won."),
    film("tier4", "TIER 4", "cinematic tier4.roq", "The film of the fourth tier won."),
    film("tier5", "TIER 5", "cinematic tier5.roq", "The film of the fifth tier won."),
    film("tier6", "TIER 6", "cinematic tier6.roq", "The film of the sixth tier won."),
    film("tier7", "TIER 7", "cinematic tier7.roq", "The film of the seventh tier won."),
    film("end", "END", "cinematic end.roq", "The closing film, once the final arena is won."),
    leave("cinematics"),

    // EXIT asks first.
    {.page = "quit", .id = "ask", .text = "EXIT GAME?", .kind = ItemKind::label},
    row(Order{"quit", "yes", "YES", "menu_own credits", "menu_own", "Quit the game."}),
    {.page = "quit", .id = "no", .text = "NO", .kind = ItemKind::back},
};

constexpr PageTitle kQ3Pages[] = {
    {"main", ""},
    {"single", "CHOOSE LEVEL"},
    {"spreset", "RESET GAME?"},
    {"skill", "DIFFICULTY"},
    {"cinematics", "CINEMATICS"},
    {"multi", "MULTIPLAYER"},
    {"specify", "SPECIFY SERVER"},
    {"host", "GAME SERVER"},
    {"hostmap", "GAME SERVER"},
    {"selectbot", "SELECT BOT"},
    {"playermodel", "PLAYER MODEL"},
    {"ranked", "RANKED GAME"},
    {"options", "SETUP"},
    {"defaults", "SET TO DEFAULTS?"},
    {"keydefaults", "SET TO DEFAULTS?"},
    {"loadconfig", "LOAD CONFIG"},
    {"saveconfig", "SAVE CONFIG"},
    {"restart", "RESTART ARENA?"},
    {"setup", "PLAYER SETTINGS"},
    {"input", "CONTROLS"},
    {"controls", "CONTROLS"},
    {"video", "SYSTEM SETUP"},
    {"weapon", "HELD WEAPON"},
    {"sound", "SYSTEM SETUP"},
    {"display", "SYSTEM SETUP"},
    {"network", "SYSTEM SETUP"},
    {"prefs", "GAME OPTIONS"},
    {"remix", "CLASSIC REMIX"},
    {"server", "SERVER INFO"},
    {"quit", "EXIT GAME"},
    {"team", "START"},
    {"addbots", "ADD BOTS"},
    {"removebots", "REMOVE BOTS"},
    {"orders", "TEAM ORDERS"},
    {"game", ""},
};

// Whether the rows above hold `page` whole; every other page keeps Quake's rows.
bool own_page(std::string_view page) {
  for (const Entry& e : kQ3)
    if (e.page == page) return true;
  return false;
}
// Whether Quake III Arena has `page` at all (Quake's campaign pages have no place in it).
bool has_page(std::string_view page) {
  for (const PageTitle& p : kQ3Pages)
    if (p.id == page) return true;
  return false;
}

// A setting of the window's server, else the client's ("" when neither has it).
std::string setting(const Host& host, std::string_view name) {
  if (host.server != nullptr)
    if (const ge::console::Cvar* c = host.server->find(name)) return c->value;
  if (host.console != nullptr)
    if (const ge::console::Cvar* c = host.console->cvars().find(name)) return c->value;
  return {};
}

// The packs' arena lists as last read (none with no files), read again when the files, the
// count of maps or the server's main list (`g_arenasFile`) change.
const std::vector<Q3Arena>& arenas_of(const Host& host) {
  static std::vector<Q3Arena> arenas;
  static const ge::vfs::SearchPath* read_for = nullptr;
  static size_t maps_then = 0;
  static std::string list_then;
  const std::string list = setting(host, "g_arenasFile");
  if (host.files != read_for || host.maps.size() != maps_then || list != list_then) {
    list_then = list;
    arenas = host.files != nullptr ? read_q3_arenas(*host.files, list) : std::vector<Q3Arena>();
    read_for = host.files;
    maps_then = host.maps.size();
  }
  return arenas;
}

// One row of CHOOSE LEVEL set to `words`, the one picked kept when it is still among them; with
// none it reads NONE and is dimmed.
void offer(ge::ui::Item* row, std::vector<std::string> words) {
  if (row == nullptr) return;
  const std::string was = row->choices.empty() || row->choice < 0
                              ? std::string()
                              : row->choices[static_cast<size_t>(row->choice)];
  row->disabled = row->disabled || words.empty();
  if (words.empty()) words.emplace_back("NONE");
  row->choices = std::move(words);
  row->choice = 0;
  for (size_t i = 0; i < row->choices.size(); i++)
    if (row->choices[i] == was) row->choice = static_cast<int>(i);
}

// A setting's words, "" when the console lacks it.
std::string words_of(const Host& host, const std::string& name) {
  if (host.console == nullptr) return {};
  const ge::console::Cvar* v = host.console->cvars().find(name);
  return v != nullptr ? v->value : std::string();
}

// CHOOSE LEVEL's rows from the ladder (q3_postgame.hpp): the training, the tiers of four and the
// final, the picked tier's arenas the packs hold, and the picked arena's score and opponents.
// It first opens on `ui_spSelection` when set, else on the first level not yet won; a tier past
// that level's is shut (ACCESS DENIED: no arena to pick, no FIGHT). The tier and the arena
// picked are kept in `ui_spSelection` (the tier times four and the arena's place in it).
void fill_levels(const Host& host, ge::ui::Page& page) {
  if (page.id != "single") return;
  const Q3Ladder ladder = q3_ladder(arenas_of(host));
  struct Tier {
    std::string name;
    int set = 0;  // -1 the training, the tiers' count the final
    std::vector<const Q3Arena*> arenas;
  };
  std::vector<Tier> tiers;
  const auto level = [&ladder](int n) { return ladder.levels[static_cast<size_t>(n)]; };
  if (ladder.training >= 0) tiers.push_back({"TRAINING", -1, {level(ladder.training)}});
  for (int t = 0; t < ladder.tiers; t++) {
    tiers.push_back({"TIER " + std::to_string(t + 1), t, {}});
    for (int n = t * kQ3TierSize; n < (t + 1) * kQ3TierSize; n++)
      tiers.back().arenas.push_back(level(n));
  }
  if (ladder.final >= 0) tiers.push_back({"FINAL", ladder.tiers, {level(ladder.final)}});
  for (Tier& t : tiers)  // an arena whose map the packs lack is left out
    std::erase_if(t.arenas, [&host](const Q3Arena* a) {
      return !host.maps.empty() &&
             std::find(host.maps.begin(), host.maps.end(), a->map) == host.maps.end();
    });

  std::vector<std::string> scores;
  for (int k = 1; k <= kQ3Skills; k++)
    scores.push_back(words_of(host, "g_spScores" + std::to_string(k)));
  const int current = q3_current_level(ladder, scores);
  const int open = current < 0 ? ladder.tiers : q3_tier_of(ladder, current);

  ge::ui::Item* tier = page.find("tier");
  ge::ui::Item* map = page.find("map");
  if (tier == nullptr || map == nullptr) return;
  // Picked afresh when no ladder was shown yet, or `ui_spSelection` changed since this page kept
  // it (a tier's film opens the levels on the tier after; a reset empties it).
  static std::string kept_last;
  const std::string asked = words_of(host, "ui_spSelection");
  const bool first =
      tier->choices.empty() || tier->disabled || (asked != kept_last && !kept_last.empty());
  int want_set = open,
      want_arena = current >= 0 && current != ladder.training ? current % kQ3TierSize : 0;
  if (first && !asked.empty()) {
    const int n = server::q3_read_int(asked);
    want_set = n < 0 ? -1 : n / kQ3TierSize;
    want_arena = n < 0 ? 0 : n % kQ3TierSize;
  }
  tier->disabled = map->disabled = false;
  std::vector<std::string> names;
  names.reserve(tiers.size());
  for (const Tier& t : tiers) names.push_back(t.name);
  offer(tier, std::move(names));
  if (first)
    for (size_t i = 0; i < tiers.size(); i++)
      if (tiers[i].set == want_set) tier->choice = static_cast<int>(i);
  const Tier* picked = tiers.empty() ? nullptr : &tiers[static_cast<size_t>(tier->choice)];
  const bool shut = picked != nullptr && picked->set > open;
  names.clear();
  if (picked != nullptr && !shut)
    for (const Q3Arena* a : picked->arenas) names.push_back(a->map);
  offer(map, std::move(names));
  if (shut) map->choices = {"ACCESS DENIED"};
  if (first && !shut && want_arena < static_cast<int>(map->choices.size()))
    map->choice = want_arena;
  const Q3Arena* arena = picked != nullptr && !shut && !picked->arenas.empty()
                             ? picked->arenas[static_cast<size_t>(map->choice)]
                             : nullptr;
  if (picked != nullptr && host.console != nullptr &&
      host.console->cvars().find("ui_spSelection") != nullptr) {
    const std::string kept = std::to_string(picked->set * kQ3TierSize + (shut ? 0 : map->choice));
    if (asked != kept)
      host.console->cvars().set("ui_spSelection", kept, ge::console::Source::local);
    kept_last = kept;
  }

  // What the look draws beside the rows: each arena's mark and the medals.
  Q3LevelsShown& shown = q3_levels_shown();
  shown.won_at.clear();
  if (picked != nullptr && !shut)
    for (const Q3Arena* a : picked->arenas)
      shown.won_at.push_back(q3_won_at(scores, ladder.level_of(a->map)));
  const std::string awards = words_of(host, "g_spAwards");
  for (size_t m = 0; m < shown.medals.size(); ++m)
    shown.medals[m] =
        std::max(0, server::q3_read_int(server::q3_info_get(awards, "a" + std::to_string(m))));
  shown.medals[static_cast<size_t>(Q3Medal::frags)] -=
      shown.medals[static_cast<size_t>(Q3Medal::frags)] % 100;

  // The arena's bots by head, and the player by name and head.
  shown.opponents.clear();
  if (arena != nullptr)
    for (size_t at = 0; at < arena->bots.size();) {
      const size_t from = arena->bots.find_first_not_of(" \t", at);
      if (from == std::string::npos) break;
      at = std::min(arena->bots.find_first_of(" \t", from), arena->bots.size());
      std::string who = arena->bots.substr(from, at - from);
      std::string head;
      if (host.files != nullptr)
        head = q3_head_picture(*host.files,
                               q3_bot_model(*host.files, who, setting(host, "g_botsfile")));
      for (char& c : who) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
      shown.opponents.emplace_back(std::move(head), std::move(who));
    }
  shown.player_head =
      host.files != nullptr ? q3_head_picture(*host.files, words_of(host, "model")) : std::string();
  if (ge::ui::Item* player = page.find("player")) {
    const std::string name = server::q3_clean_text(words_of(host, "name"));
    player->text = name.empty() ? std::string("PLAYER") : name;
  }

  if (ge::ui::Item* score = page.find("score")) {
    score->disabled = arena == nullptr;
    offer(score, {arena == nullptr       ? std::string("NONE")
                  : arena->fraglimit > 0 ? std::to_string(arena->fraglimit)
                                         : std::string("20")});
  }
  if (ge::ui::Item* bots = page.find("bots")) {
    std::string who = arena != nullptr ? arena->bots : std::string();
    for (char& c : who) c = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
    bots->choices = {who.empty() ? std::string("NONE") : who};
    bots->choice = 0;
    bots->disabled = arena == nullptr;
  }
  // The arrows stand only where there is a tier beside.
  if (ge::ui::Item* prev = page.find("prev")) prev->disabled = tier->choice <= 0;
  if (ge::ui::Item* next = page.find("next"))
    next->disabled = tier->choice + 1 >= static_cast<int>(tier->choices.size());
  // The arena pictures: the tier's maps by name, the one picked focused when the page opens.
  for (int k = 0; k < kQ3TierSize; ++k) {
    ge::ui::Item* it = page.find("arena" + std::to_string(k + 1));
    if (it == nullptr) continue;
    const bool here = picked != nullptr && !shut && static_cast<size_t>(k) < picked->arenas.size();
    it->text = here ? picked->arenas[static_cast<size_t>(k)]->map : std::string();
    it->disabled = !here;
    if (here && k == map->choice && page.focus < 0)
      page.focus = static_cast<int>(it - page.items.data());
  }
  shown.title.clear();
  if (arena != nullptr) {
    for (const char c : arena->map) shown.title += (c >= 'a' && c <= 'z') ? char(c - 'a' + 'A') : c;
    shown.title += ": ";
    for (const char c : arena->longname)
      shown.title += (c >= 'a' && c <= 'z') ? char(c - 'a' + 'A') : c;
  }
  shown.set = picked != nullptr ? picked->set : 0;
  shown.shut = shut;
  if (ge::ui::Item* fight = page.find("fight"))  // its line starts the arena on this machine
    fight->disabled =
        arena == nullptr || host.console == nullptr || !host.console->has_command("hostspmap");
}

// ADD BOTS's rows: the bots the packs' lists name (`g_botsFile`'s list first), and the sides: RED
// and BLUE in a team game, else FREE alone.
void fill_add_bots(const Host& host, ge::ui::Page& page) {
  if (page.id != "addbots") return;
  if (ge::ui::Item* bot = page.find("bot"))
    offer(bot, host.files != nullptr ? q3_bot_names(*host.files, setting(host, "g_botsfile"))
                                     : std::vector<std::string>());
  if (ge::ui::Item* side = page.find("side")) {
    const bool teams = std::atoi(setting(host, "g_gametype").c_str()) >= 3;
    offer(side, teams ? std::vector<std::string>{"RED", "BLUE"} : std::vector<std::string>{"FREE"});
  }
  if (ge::ui::Item* accept = page.find("accept"))
    if (const ge::ui::Item* bot = page.find("bot"))
      accept->disabled = accept->disabled || bot->disabled;
}

// REMOVE BOTS's rows: the bots of the match joined, by label (q3/hud/q3_roster.hpp).
void fill_remove_bots(ge::ui::Page& page) {
  if (page.id != "removebots") return;
  ge::ui::Item* bot = page.find("bot");
  offer(bot, hud::q3_roster_bots(hud::q3_roster()));
  if (ge::ui::Item* del = page.find("delete"); del != nullptr && bot != nullptr)
    del->disabled = del->disabled || bot->disabled;
}

// TEAM ORDERS's rows: Everyone and the bots on the player's side, and the orders of the game type.
void fill_orders(ge::ui::Page& page) {
  if (page.id != "orders") return;
  const hud::Q3Roster& roster = hud::q3_roster();
  std::vector<std::string> who{"Everyone"};
  for (std::string& bot : hud::q3_roster_bots(roster, hud::q3_roster_own_team(roster)))
    who.push_back(std::move(bot));
  offer(page.find("who"), std::move(who));
  offer(page.find("order"), hud::q3_order_names(roster.game_type));
}

// The in-game page: TEAM ORDERS only in a team game the player plays in, REMOVE BOTS only with a
// bot in the match.
void fill_in_game(ge::ui::Page& page) {
  if (page.id != "game") return;
  const hud::Q3Roster& roster = hud::q3_roster();
  constexpr int kTeamGame = 3, kWatching = 3;
  if (ge::ui::Item* orders = page.find("orders"))
    orders->disabled = orders->disabled || roster.game_type < kTeamGame ||
                       hud::q3_roster_own_team(roster) == kWatching;
  if (ge::ui::Item* remove = page.find("removebots"))
    remove->disabled = remove->disabled || hud::q3_roster_bots(roster).empty();
}

// START's sides: JOIN RED and JOIN BLUE only in a team game, JOIN GAME only outside one.
// Worked out afresh at each opening: the next match may be of another type.
void fill_team(const Host& host, ge::ui::Page& page) {
  if (page.id != "team") return;
  constexpr int kTeamGame = 3;
  const bool teams = hud::q3_roster().game_type >= kTeamGame;
  const bool joins = host_knows(host, "team");
  for (const std::string_view side : {"red", "blue"})
    if (ge::ui::Item* it = page.find(side)) it->disabled = !joins || !teams;
  if (ge::ui::Item* free = page.find("free")) free->disabled = !joins || teams;
}

// The game type GAME SERVER's row shows, by the number the rules read (0 while it has none).
int host_game(const ge::ui::Page& page) {
  const ge::ui::Item* type = page.find("g_gametype");
  if (type == nullptr || type->choice < 0 ||
      static_cast<size_t>(type->choice) >= std::size(kGameTypes))
    return 0;
  return kGameTypes[static_cast<size_t>(type->choice)].value[0] - '0';
}

// The match GAME SERVER's rows stand on: the map picked and the game type.
struct HostPick {
  std::string map;
  int game = 0;
};
HostPick pick_of(const ge::ui::Page& page) {
  HostPick p;
  p.game = host_game(page);
  if (const ge::ui::Item* map = page.find("map");
      map != nullptr && map->choice >= 0 && static_cast<size_t>(map->choice) < map->choices.size())
    p.map = map->choices[static_cast<size_t>(map->choice)];
  return p;
}
// The one GAME SERVER showed last (`fill_host`), for the bots' page.
HostPick& host_picked() {
  static HostPick picked;
  return picked;
}

constexpr int kSlots = 11;     // the places beside the player's
constexpr int kOpenUpTo = 7;   // a match of no team: places past the arena's bots open to here
constexpr int kTeamSlots = 5;  // a team game: the player's side's places, then the other's
constexpr std::string_view kOpen = "OPEN", kShut = "----";

// Each place's first words for `pick`: in a team game a few of the game's own bots a side (one
// fewer in a flag game) and the rest shut; else the arena's own bots, then open places, then shut.
std::vector<std::string> slot_defaults(const Host& host, const HostPick& pick) {
  std::vector<std::string> out(kSlots, std::string(kShut));
  if (pick.game >= 3) {
    constexpr std::string_view kOwnSide[] = {"grunt", "major", "visor"};
    constexpr std::string_view kOtherSide[] = {"sarge", "grunt", "major", "visor"};
    const size_t cut = pick.game == 4 ? 1 : 0;  // the flag game leaves the last one out
    for (size_t i = 0; i + cut < std::size(kOwnSide); i++) out[i] = kOwnSide[i];
    for (size_t i = 0; i + cut < std::size(kOtherSide); i++) out[kTeamSlots + i] = kOtherSide[i];
    return out;
  }
  size_t n = 0;
  for (const Q3Arena& arena : arenas_of(host)) {
    if (arena.map != pick.map) continue;
    for (std::string_view rest = arena.bots; !rest.empty() && n < out.size();) {
      const size_t gap = rest.find(' ');
      if (const std::string_view bot = rest.substr(0, gap); !bot.empty()) out[n++] = bot;
      rest = gap == rest.npos ? std::string_view() : rest.substr(gap + 1);
    }
    break;
  }
  for (; n < kOpenUpTo; n++) out[n] = kOpen;
  return out;
}

bool same_letters(std::string_view a, std::string_view b) {
  return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
           return (x | 0x20) == (y | 0x20);
         });
}

// A player's name as the menus write it: the colour marks (^ and the character after it) and
// what cannot be printed dropped.
std::string plain_name(std::string_view name) {
  std::string out;
  for (size_t i = 0; i < name.size(); ++i) {
    if (name[i] == '^' && i + 1 < name.size()) {
      ++i;
      continue;
    }
    if (name[i] >= ' ' && name[i] < 127) out += name[i];
  }
  return out;
}

// The bots' page for `pick`: each place's name (its side in a team game) and its picks (OPEN,
// ----, every bot of the packs' lists); set to `slot_defaults` when the match it stands on moved
// since it was last set, else each place kept.
void fill_host_bots(const Host& host, ge::ui::Page& page, const HostPick& pick) {
  if (page.id != "host") return;
  q3_host_maps_shown().player = plain_name(setting(host, "name"));
  static std::string set_for;
  const std::string key = pick.map + "/" + std::to_string(pick.game);
  const ge::ui::Item* first = page.find("slot1");
  const bool fresh = key != set_for || first == nullptr || first->choices.empty();
  set_for = key;
  std::vector<std::string> picks{std::string(kOpen), std::string(kShut)};
  if (host.files != nullptr)
    for (std::string& bot : q3_bot_names(*host.files, setting(host, "g_botsfile")))
      picks.push_back(std::move(bot));
  const std::vector<std::string> start = slot_defaults(host, pick);
  for (int n = 1; n <= kSlots; n++) {
    ge::ui::Item* it = page.find("slot" + std::to_string(n));
    if (it == nullptr) continue;
    const std::string side = pick.game < 3 ? "" : n <= kTeamSlots ? "BLUE " : "RED ";
    it->text = side + "PLAYER " + std::to_string(n + 1);
    const std::string was = fresh || it->choices.empty() || it->choice < 0
                                ? start[static_cast<size_t>(n - 1)]
                                : it->choices[static_cast<size_t>(it->choice)];
    it->choices = picks;
    it->choice = 1;  // a bot the lists lack shuts its place
    for (size_t i = 0; i < picks.size(); i++)
      if (same_letters(picks[i], was)) it->choice = static_cast<int>(i);
  }
}

// START's lines for the server once the map is up: the bots of the last match let go, then each
// place's bot added at the page's skill, on its side in a team game.
std::vector<std::pair<std::string, std::string>> host_rules(const Host& host,
                                                            const ge::ui::Menu& menu) {
  const ge::ui::Page* host_page = menu.page("host");
  if (host_page == nullptr) return {};
  ge::ui::Page bots = *host_page;  // filled again for the match GAME SERVER shows now
  const HostPick pick = pick_of(*host_page);
  fill_host_bots(host, bots, pick);
  int skill = 2;
  if (const ge::ui::Item* it = bots.find("botskill");
      it != nullptr && it->choice >= 0 && static_cast<size_t>(it->choice) < std::size(kBotSkills))
    skill = kBotSkills[static_cast<size_t>(it->choice)].value[0] - '0';
  std::string lines = "kick allbots";
  for (int n = 1; n <= kSlots; n++) {
    const ge::ui::Item* it = bots.find("slot" + std::to_string(n));
    if (it == nullptr || it->choice < 2 || static_cast<size_t>(it->choice) >= it->choices.size())
      continue;  // open or shut
    lines +=
        ";addbot " + it->choices[static_cast<size_t>(it->choice)] + " " + std::to_string(skill);
    if (pick.game >= 3) lines += n <= kTeamSlots ? " blue" : " red";
  }
  return {{"sv_mapstart", lines}};
}

// Each game type's own limits, kept between matches: the row and the setting it is kept in.
struct KeptLimit {
  int game;
  std::string_view row, kept;
};
constexpr KeptLimit kKeptLimits[] = {
    {0, "fraglimit", "ui_ffa_fraglimit"},      {0, "timelimit", "ui_ffa_timelimit"},
    {1, "fraglimit", "ui_tourney_fraglimit"},  {1, "timelimit", "ui_tourney_timelimit"},
    {3, "fraglimit", "ui_team_fraglimit"},     {3, "timelimit", "ui_team_timelimit"},
    {3, "g_friendlyfire", "ui_team_friendly"}, {4, "capturelimit", "ui_ctf_capturelimit"},
    {4, "timelimit", "ui_ctf_timelimit"},      {4, "g_friendlyfire", "ui_ctf_friendly"}};

// The limits rows of game type `game` shown from what that type kept (`load`), or kept from
// what they show.
void keep_limits(const Host& host, ge::ui::Page& page, int game, bool load) {
  if (host.console == nullptr) return;
  const MenuTable& table = host.table != nullptr ? *host.table : q3_menu();
  for (const KeptLimit& k : kKeptLimits) {
    if (k.game != game) continue;
    ge::ui::Item* it = page.find(k.row);
    const Entry* e = find_entry("host", k.row, table);
    ge::console::Cvar* kept = host.console->cvars().find(k.kept);
    if (it == nullptr || e == nullptr || kept == nullptr) continue;
    if (e->kind == ItemKind::toggle) {
      if (load) {
        it->on = server::q3_read_int(kept->value) != 0;
      } else {
        host.console->cvars().set(std::string(k.kept), it->on ? "1" : "0",
                                  ge::console::Source::local);
      }
      continue;
    }
    if (load) {
      const int want = server::q3_read_int(kept->value);
      for (size_t i = 0; i < e->choices.size(); i++)
        if (server::q3_read_int(e->choices[i].value) == want) it->choice = static_cast<int>(i);
    } else if (it->choice >= 0 && static_cast<size_t>(it->choice) < e->choices.size()) {
      host.console->cvars().set(std::string(k.kept),
                                std::string(e->choices[static_cast<size_t>(it->choice)].value),
                                ge::console::Source::local);
    }
  }
}

// GAME SERVER's limits by the game type picked: a flag game ends on captures, not frags, and only
// a team game has friendly fire. Each type shows the limits it kept when it was last played
// (opening the page, or picking another type) and keeps what is picked for it.
void fill_host(const Host& host, ge::ui::Page& page) {
  if (page.id != "host") return;
  static int shown_game = -1;
  const int picked_game = host_game(page);
  keep_limits(host, page, picked_game, host.reading || picked_game != shown_game);
  shown_game = picked_game;
  host_picked() = pick_of(page);
  if (const ge::ui::Item* map = page.find("map")) {  // for the first step's pictures
    Q3HostMapsShown& maps = q3_host_maps_shown();
    maps.maps = map->disabled ? std::vector<std::string>() : map->choices;
    maps.picked = map->choice;
  }
  const int game = picked_game;
  const auto dim = [&](std::string_view id, bool plays) {
    if (ge::ui::Item* it = page.find(id)) it->disabled = !plays || !host_knows(host, id);
  };
  dim("fraglimit", game != 4);
  dim("capturelimit", game == 4);
  dim("g_friendlyfire", game >= 3);
}

// GAME SERVER's first step: the game type the hosting page shows, its maps four at a time from the
// first shown, the arrows dimmed at the ends.
void fill_host_maps(ge::ui::Page& page) {
  if (page.id != "hostmap") return;
  Q3HostMapsShown& shown = q3_host_maps_shown();
  const int count = static_cast<int>(shown.maps.size());
  shown.first = std::clamp(shown.first, 0, std::max(0, (count - 1) / 4 * 4));
  if (ge::ui::Item* type = page.find("gametype"))
    for (size_t i = 0; i < std::size(kGameTypes); i++)
      if (kGameTypes[i].value[0] - '0' == host_picked().game) type->choice = static_cast<int>(i);
  for (int k = 0; k < 4; k++)
    if (ge::ui::Item* pic = page.find("pic" + std::to_string(k + 1))) {
      const int n = shown.first + k;
      pic->text = n < count ? shown.maps[static_cast<size_t>(n)] : std::string();
      pic->disabled = n >= count;
    }
  if (ge::ui::Item* prev = page.find("prev")) prev->disabled = shown.first == 0;
  if (ge::ui::Item* next = page.find("next")) next->disabled = shown.first + 4 >= count;
  if (ge::ui::Item* go = page.find("go")) go->disabled = count == 0;
}

// DIFFICULTY's rows: the skill `g_spSkill` holds (1 to 5) kept lit, the others not.
void fill_skill(const Host& host, ge::ui::Page& page) {
  if (page.id != "skill") return;
  const int skill = std::clamp(server::q3_read_int(words_of(host, "g_spSkill")), 1, kQ3Skills);
  for (int k = 1; k <= kQ3Skills; k++)
    if (ge::ui::Item* it = page.find("skill" + std::to_string(k))) it->on = k == skill;
}

// CINEMATICS' films, lit by the ones `g_spVideos` says were seen.
void fill_cinematics(const Host& host, ge::ui::Page& page) {
  if (page.id == "cinematics") q3_fill_cinematics(words_of(host, "g_spVideos"), page);
}

// Every page the game fills from its own files.
// The main page with a reason kept for the last game left shows the reason in its place
// (q3_error_box.hpp) until a key is pressed.
void fill_main(const Host& host, const ge::ui::Page& page) {
  if (page.id != "main" || host.console == nullptr) return;
  if (!q3_error_kept(*host.console).empty()) host.console->insert("menu_own error\n");
}

// SELECT BOT's place and page: the GAME SERVER row it was opened from, the first bot shown.
struct SelectBot {
  std::string slot;
  size_t first = 0;
};
SelectBot& select_bot() {
  static SelectBot s;
  return s;
}
constexpr size_t kHeadsShown = 16;

std::vector<std::string> bot_names(const Host& host) {
  return host.files != nullptr ? q3_bot_names(*host.files, setting(host, "g_botsfile"))
                               : std::vector<std::string>();
}

// SELECT BOT's heads from the first shown on, the arrows dimmed at the ends, ACCEPT once a bot
// is picked.
void fill_select_bot(const Host& host, ge::ui::Page& page) {
  if (page.id != "selectbot") return;
  const std::vector<std::string> names = bot_names(host);
  Q3BotsShown& shown = q3_bots_shown();
  SelectBot& at = select_bot();
  shown.heads.clear();
  for (size_t k = 0; k < kHeadsShown; k++) {
    ge::ui::Item* it = page.find("pick" + std::to_string(k + 1));
    const size_t n = at.first + k;
    const std::string name = n < names.size() ? names[n] : std::string();
    std::string head;
    if (!name.empty() && host.files != nullptr)
      head = q3_head_picture(*host.files,
                             q3_bot_model(*host.files, name, setting(host, "g_botsfile")));
    shown.heads.emplace_back(std::move(head), name);
    if (it == nullptr) continue;
    it->text = name;
    it->disabled = name.empty();
  }
  if (ge::ui::Item* prev = page.find("prev")) prev->disabled = at.first == 0;
  if (ge::ui::Item* next = page.find("next"))
    next->disabled = at.first + kHeadsShown >= names.size();
  if (ge::ui::Item* accept = page.find("accept")) accept->disabled = shown.picked.empty();
}

// SKIRMISH opens GAME SERVER for a match against bots in this window, as the single-player menu's
// own does: the rows only a server for others needs (its size, lobby, name, password, program)
// are set aside, and put back in their places when MULTIPLAYER opens the page to host for others.
// A menu built afresh holds them all again, so a stash is kept only while its rows are away.
void host_for_others(ge::ui::Menu& menu, bool others) {
  static constexpr std::string_view kServerOnly[] = {"maxclients",  "sv_lobby", "sv_hostname",
                                                     "sv_password", "server",   "stop"};
  static std::vector<std::pair<size_t, ge::ui::Item>> aside;
  ge::ui::Page* page = menu.page("host");
  if (page == nullptr) return;
  const auto server_only = [](const ge::ui::Item& it) {
    return std::find(std::begin(kServerOnly), std::end(kServerOnly), it.id) !=
           std::end(kServerOnly);
  };
  auto& items = page->items;
  if (others) {
    for (auto& [at, it] : aside)
      if (page->find(it.id) == nullptr)
        items.insert(items.begin() + static_cast<std::ptrdiff_t>(std::min(at, items.size())),
                     std::move(it));
    aside.clear();
  } else if (std::any_of(items.begin(), items.end(), server_only)) {
    aside.clear();
    for (size_t i = 0; i < items.size();) {
      if (!server_only(items[i])) {
        ++i;
        continue;
      }
      aside.emplace_back(i + aside.size(), std::move(items[i]));
      items.erase(items.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
  page->focus = -1;
}

// GAME SERVER's first step opened: the four maps that hold the one the hosting page picked.
void show_host_maps(const Host& host, ge::ui::Menu& menu) {
  if (ge::ui::Page* page = menu.page("host")) fill_host(host, *page);
  Q3HostMapsShown& shown = q3_host_maps_shown();
  shown.first = std::max(0, shown.picked) / 4 * 4;
  if (ge::ui::Page* page = menu.page("hostmap")) {
    fill_host_maps(*page);
    page->focus = -1;
  }
}

// GAME SERVER's first step: its rows set the hosting page's (`changed` there, so the maps are
// offered again for a new game type), and the arrows turn the maps four at a time.
bool act_host_maps(const Host& host, ge::ui::Menu& menu, const ge::ui::MenuEvent& e) {
  ge::ui::Page* page = menu.page("hostmap");
  ge::ui::Page* rows = menu.page("host");
  if (page == nullptr || rows == nullptr) return false;
  Q3HostMapsShown& shown = q3_host_maps_shown();
  Host h = host;
  const auto set_row = [&](std::string_view id, int choice) {
    ge::ui::Item* it = rows->find(id);
    if (it == nullptr || it->choices.empty()) return;
    it->choice = std::clamp(choice, 0, static_cast<int>(it->choices.size()) - 1);
    apply_event({.kind = ge::ui::EventKind::changed, .page = "host", .item = std::string(id)}, menu,
                h);
    fill_host(host, *rows);
  };
  if (e.kind == ge::ui::EventKind::changed && e.item == "gametype") {
    if (const ge::ui::Item* type = page->find("gametype")) set_row("g_gametype", type->choice);
    shown.first = std::max(0, shown.picked) / 4 * 4;
  } else if (e.kind != ge::ui::EventKind::activated) {
    return false;
  } else if (e.item.starts_with("pic")) {
    set_row("map", shown.first + server::q3_read_int(e.item.substr(3)) - 1);
  } else if (e.item == "prev" || e.item == "next") {
    shown.first += e.item == "next" ? 4 : -4;
  } else {
    return false;
  }
  fill_host_maps(*page);
  return true;
}

// SELECT BOT's rows, kept by this game: opened from a place of GAME SERVER (its bot picked, the
// others' bots marked seated, the page of heads that holds it shown); a head picked; the arrows;
// ACCEPT puts the bot in the place and goes back.
bool act_q3(const Host& host, ge::ui::Menu& menu, const ge::ui::MenuEvent& e) {
  if (q3_act_model_page(host, menu, e)) return true;
  if (e.page == "hostmap") return act_host_maps(host, menu, e);
  if (e.kind != ge::ui::EventKind::activated) return false;
  if ((e.page == "single" && e.item == "skirmish") || (e.page == "multi" && e.item == "host")) {
    host_for_others(menu, e.page == "multi");
    show_host_maps(host, menu);
  }
  if (e.page == "single" && (e.item == "prev" || e.item == "next" || e.item.starts_with("arena"))) {
    ge::ui::Page* page = menu.page("single");
    ge::ui::Item* tier = page != nullptr ? page->find("tier") : nullptr;
    ge::ui::Item* map = page != nullptr ? page->find("map") : nullptr;
    if (tier == nullptr || map == nullptr) return true;
    if (e.item == "prev" || e.item == "next") {  // the tier beside, the arrows stop at the ends
      const int last = std::max(0, static_cast<int>(tier->choices.size()) - 1);
      tier->choice = std::clamp(tier->choice + (e.item == "next" ? 1 : -1), 0, last);
      map->choice = 0;
    } else {
      map->choice = std::max(0, server::q3_read_int(e.item.substr(5)) - 1);
    }
    fill_levels(host, *page);
    return true;
  }
  SelectBot& at = select_bot();
  Q3BotsShown& shown = q3_bots_shown();
  const auto bot_in = [](const ge::ui::Item& it) {
    return it.choice >= 2 && static_cast<size_t>(it.choice) < it.choices.size()
               ? it.choices[static_cast<size_t>(it.choice)]
               : std::string();
  };
  if (e.page == "host" && e.item.starts_with("slot")) {
    const ge::ui::Page* bots = menu.page("host");
    if (bots == nullptr) return false;
    at.slot = e.item;
    shown.picked.clear();
    shown.seated.clear();
    for (const ge::ui::Item& it : bots->items) {
      if (!it.id.starts_with("slot")) continue;
      if (it.id == e.item)
        shown.picked = bot_in(it);
      else if (std::string who = bot_in(it); !who.empty())
        shown.seated.push_back(std::move(who));
    }
    const std::vector<std::string> names = bot_names(host);
    const auto found = std::find(names.begin(), names.end(), shown.picked);
    at.first = found == names.end()
                   ? 0
                   : static_cast<size_t>(found - names.begin()) / kHeadsShown * kHeadsShown;
    return true;
  }
  if (e.page != "selectbot") return false;
  ge::ui::Page* page = menu.page("selectbot");
  if (page == nullptr) return false;
  if (e.item.starts_with("pick")) {
    if (const ge::ui::Item* it = page->find(e.item)) shown.picked = it->text;
  } else if (e.item == "prev") {
    at.first -= std::min(at.first, kHeadsShown);
  } else if (e.item == "next") {
    at.first += kHeadsShown;
  } else if (e.item == "accept") {
    if (ge::ui::Page* bots = menu.page("host"))
      if (ge::ui::Item* slot = bots->find(at.slot))
        for (size_t i = 2; i < slot->choices.size(); i++)
          if (same_letters(slot->choices[i], shown.picked)) slot->choice = static_cast<int>(i);
    menu.close();
    return true;
  } else {
    return false;
  }
  fill_select_bot(host, *page);
  return true;
}

void fill_pages(const Host& host, ge::ui::Page& page) {
  fill_main(host, page);
  fill_cinematics(host, page);
  fill_levels(host, page);
  fill_skill(host, page);
  fill_add_bots(host, page);
  fill_remove_bots(page);
  fill_orders(page);
  fill_in_game(page);
  fill_team(host, page);
  fill_host(host, page);
  fill_host_maps(page);
  fill_host_bots(host, page, host_picked());
  fill_select_bot(host, page);
  q3_fill_model_page(host, page);
}

// GAME SERVER offers a map for the game type its row shows when the packs' arena lists say the
// map was made for it; a map no list names is a free for all's. With no list at all (no files,
// or packs that carry none) every map is offered.
bool host_offers(const Host& host, std::string_view map, const ge::ui::Page& page) {
  const std::vector<Q3Arena>& arenas = arenas_of(host);
  if (arenas.empty()) return true;
  const int game = host_game(page);
  for (const Q3Arena& arena : arenas)
    if (arena.map == map) return q3_arena_plays(arena, game);
  return game == 0;
}

}  // namespace

// CUSTOMIZE CONTROLS: the game's moves in its own order, each bound by our name for it (the game's
// `+scores`, `+button2` and `+button3` are its spellings of these, and count as their keys).
// In the game's four tabs, LOOK first (the page opens on it).
constexpr Control kQ3Controls[] = {
    {"+lookup", "LOOK UP", "LOOK"},
    {"+lookdown", "LOOK DOWN", "LOOK"},
    {"+mlook", "MOUSE LOOK", "LOOK"},
    {"centerview", "CENTER VIEW", "LOOK"},
    {"+zoom", "ZOOM VIEW", "LOOK"},
    {"+speed", "RUN / WALK", "MOVE"},
    {"+forward", "WALK FORWARD", "MOVE"},
    {"+back", "BACKPEDAL", "MOVE"},
    {"+moveleft", "STEP LEFT", "MOVE"},
    {"+moveright", "STEP RIGHT", "MOVE"},
    {"+moveup", "UP / JUMP", "MOVE"},
    {"+movedown", "DOWN / CROUCH", "MOVE"},
    {"+left", "TURN LEFT", "MOVE"},
    {"+right", "TURN RIGHT", "MOVE"},
    {"+strafe", "SIDESTEP / TURN", "MOVE"},
    {"+attack", "ATTACK", "SHOOT"},
    {"weapprev", "PREV WEAPON", "SHOOT"},
    {"weapnext", "NEXT WEAPON", "SHOOT"},
    {"weapon 1", "GAUNTLET", "SHOOT"},
    {"weapon 2", "MACHINEGUN", "SHOOT"},
    {"weapon 3", "SHOTGUN", "SHOOT"},
    {"weapon 4", "GRENADE LAUNCHER", "SHOOT"},
    {"weapon 5", "ROCKET LAUNCHER", "SHOOT"},
    {"weapon 6", "LIGHTNING", "SHOOT"},
    {"weapon 7", "RAILGUN", "SHOOT"},
    {"weapon 8", "PLASMA GUN", "SHOOT"},
    {"weapon 9", "BFG", "SHOOT"},
    {"+showscores", "SHOW SCORES", "MISC"},
    {"+use", "USE ITEM", "MISC"},
    {"+gesture", "GESTURE", "MISC"},
    {"messagemode", "CHAT", "MISC"},
    {"messagemode2", "CHAT - TEAM", "MISC"},
};

void q3_fill_cinematics(std::string_view videos, ge::ui::Page& page) {
  const std::string seen(videos);
  for (int tier = 1; tier <= 8; tier++) {
    ge::ui::Item* it = page.find(tier == 8 ? std::string("end") : "tier" + std::to_string(tier));
    if (it == nullptr) continue;
    const std::string key = "tier" + std::to_string(tier);
    it->disabled = server::q3_read_int(server::q3_info_get(seen, key)) == 0;
  }
}

// VIDEO MODE: the game's own sizes by number (`r_mode`), a choice each.
std::span<const Choice> video_modes() {
  static const std::vector<std::string> words = [] {
    std::vector<std::string> out;
    out.reserve(ge::classic::kQ3VideoModes.size());
    for (const ge::classic::ClassicMode& m : ge::classic::kQ3VideoModes)
      out.push_back(std::to_string(m.width) + "x" + std::to_string(m.height) +
                    (m.note.empty() ? "" : " " + std::string(m.note) + " screen"));
    return out;
  }();
  static const std::vector<std::string> numbers = [] {
    std::vector<std::string> out;
    out.reserve(ge::classic::kQ3VideoModes.size());
    for (size_t i = 0; i < ge::classic::kQ3VideoModes.size(); ++i) out.push_back(std::to_string(i));
    return out;
  }();
  static const std::vector<Choice> choices = [] {
    std::vector<Choice> out;
    for (size_t i = 0; i < words.size(); ++i) out.push_back({words[i], numbers[i]});
    return out;
  }();
  return choices;
}
const Entry kVideoMode = row(Pick{"video", "r_mode", "VIDEO MODE",
                                  "The window's size, by the game's own list.", video_modes()});
// TEXTURE DETAIL: the walls' detail, full at the right (each step left halves it).
constexpr Entry kTextureDetail = {.page = "video",
                                  .id = "r_picmip",
                                  .text = "TEXTURE DETAIL",
                                  .kind = ItemKind::slider,
                                  .hint = "How much detail the walls' textures keep.",
                                  .needs = "r_picmip",
                                  .reversed = true,
                                  .target = Target::client,
                                  .min = 0,
                                  .max = 3,
                                  .step = 1};

const MenuTable& q3_menu() {
  static const std::vector<Entry> rows = [] {
    std::vector<Entry> out(std::begin(kQ3), std::end(kQ3));
    bool graphics = false;
    for (const Entry& e : entries()) {
      // GRAPHICS: the tabs, then the game's own rows, ahead of the shared picture page's.
      if (e.page == "video" && !graphics) {
        graphics = true;
        for (int i = 0; i < 4; ++i) out.push_back(tab("video", i));
        out.push_back(kVideoMode);
        out.push_back(kTextureDetail);
        out.push_back(row(Pick{"video", "r_texturemode", "TEXTURE FILTER",
                               "How the walls' textures are smoothed.", kFilters}));
      }
      // One renderer drew this game: the row that picks which of two to match has no place.
      if (e.page == "video" && e.id == "vid_ref") continue;
      // The hosting page: the game's own four types where Quake asks deathmatch or cooperative;
      // teams are a game type here, and no monsters fight at a skill.
      if (e.page == "host" && e.id == "deathmatch") {
        out.push_back(kHostGameType);
        continue;
      }
      if (e.page == "host" && (e.id == "teamplay" || e.id == "skill")) continue;
      if (e.page == "host" && e.id == "sv_bots") {  // the bots by name, a place a row
        out.insert(out.end(), std::begin(kHostBots), std::end(kHostBots));
        continue;
      }
      if (e.page == "host" && e.id == "timelimit") {
        out.push_back(e);
        out.push_back(kHostCaptures);
        out.push_back(kHostFriendly);
        continue;
      }
      // The game has no episodes: the map is picked by its picture.
      if (e.page == "host" && (e.id == "episode" || e.id == "level")) continue;
      // MULTIPLAYER: the server named by its address, after the browser's row.
      if (e.page == "multi" && e.id == "host") {  // CREATE opens the maps first, as the game's
        out.push_back(kSpecify);
        Entry create = e;
        create.opens = "hostmap";
        out.push_back(create);
        continue;
      }
      if (!own_page(e.page) && has_page(e.page) && (e.opens.empty() || has_page(e.opens)))
        out.push_back(e);
    }
    // LOAD CONFIG and SAVE CONFIG, the pages every game may open (config_pages.hpp).
    for (const Entry& e : config_entries()) out.push_back(e);
    return out;
  }();
  // A page opened chimes, the focus moved or a row changed ticks, a page closed clicks, a dimmed
  // row buzzes.
  static constexpr MenuSoundNames kQ3Sounds{.move = "misc/menu2.wav",
                                            .change = "misc/menu2.wav",
                                            .enter = "misc/menu1.wav",
                                            .back = "misc/menu3.wav",
                                            .blocked = "misc/menu4.wav"};
  static const MenuTable table{.pages = kQ3Pages,
                               .entries = rows,
                               .empty_slot = kEmptySlot,
                               .in_level = "game",
                               .game = "q3",
                               .figures = &q3_figure_book(),
                               .look = &q3_look(),
                               .own_screen = &q3_own_screens(),
                               .host_map = host_offers,
                               .fill = fill_pages,
                               .act = act_q3,
                               .host_rules = host_rules,
                               .controls = kQ3Controls,
                               .sounds = &kQ3Sounds};
  return table;
}

}  // namespace shooters_edge::menu
