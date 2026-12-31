// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later): the menus' words and the setting
// each row writes.
// Changed for gameengine2: kept as data in this engine's own tables; every routine is ours.
//
// Quake III Arena's main menu, the parts its files share (q3_pages.hpp): the rows' choices and
// the builders every row is made by. Not part of the public API.
//
// ge:summary Quake III Arena's main menu: the choices and row builders q3_pages*.cpp share
// ge:keywords q3-menu menu-rows row-builders choices
// ge:skill ui console
// ge:test tests/shooters_edge_q3_menu_test.cpp
#pragma once

#include <algorithm>
#include <cstdlib>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gen3/text.hpp"
#include "shooters_edge/classic/gen3_video_modes.hpp"
#include "shooters_edge/games/q3/hud/q3_roster.hpp"
#include "shooters_edge/games/q3/menu/q3_arenas.hpp"
#include "shooters_edge/games/q3/menu/q3_bot_names.hpp"
#include "shooters_edge/games/q3/menu/q3_credits.hpp"
#include "shooters_edge/games/q3/menu/q3_error_box.hpp"
#include "shooters_edge/games/q3/menu/q3_figures.hpp"
#include "shooters_edge/games/q3/menu/q3_look.hpp"
#include "shooters_edge/games/q3/menu/q3_model_page.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/games/q3/menu/q3_postgame.hpp"
#include "shooters_edge/menu/config_pages.hpp"
#include "shooters_edge/menu/crosshair_preview.hpp"

namespace shooters_edge::menu {
namespace detail::q3_pages {
using ge::ui::ItemKind;

// The crosshair's pictures: none, then the game's ten by letter.
constexpr Choice kCrosshairs[] = {{"NONE", "0"}, {"A", "1"}, {"B", "2"}, {"C", "3"},
                                  {"D", "4"},    {"E", "5"}, {"F", "6"}, {"G", "7"},
                                  {"H", "8"},    {"I", "9"}, {"J", "10"}};
// How long a spent shell lies, in milliseconds: gone at once, or the game's two and a half seconds.
// The mouse pointer: the menu names the numbers (menu/pointers.hpp).
constexpr Choice kPointers[] = {{"ORIGINAL", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}};
constexpr Choice kFilters[] = {{"BILINEAR", "GL_LINEAR_MIPMAP_NEAREST"},
                               {"TRILINEAR", "GL_LINEAR_MIPMAP_LINEAR"}};
constexpr Choice kRates[] = {{"<= 28.8K", "2500"},
                             {"33.6K", "3000"},
                             {"56K", "4000"},
                             {"ISDN", "5000"},
                             {"LAN/CABLE/XDSL", "25000"}};
// Every game's common rulesets (shooters_edge/classic/rulesets.hpp's competition_rulesets).
constexpr Choice kSaveOnExit[] = {{"OFF", "0"}, {"YES", "1"}, {"PER GAME", "2"}};
constexpr Choice kRulesets[] = {{"NONE", "default"}, {"COMPETITION", "competition"}};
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

struct HostPick {
  std::string map;
  int game = 0;
};

// SELECT BOT's place and page: the GAME SERVER row it was opened from, the first bot shown.
struct SelectBot {
  std::string slot;
  size_t first = 0;
};

constexpr size_t kHeadsShown = 16;

bool own_page(std::string_view page);
bool has_page(std::string_view page);
std::string setting(const Host& host, std::string_view name);
const std::vector<Q3Arena>& arenas_of(const Host& host);
void fill_levels(const Host& host, ge::ui::Page& page);
void fill_add_bots(const Host& host, ge::ui::Page& page);
void fill_remove_bots(ge::ui::Page& page);
void fill_orders(ge::ui::Page& page);
void fill_in_game(ge::ui::Page& page);
void fill_team(const Host& host, ge::ui::Page& page);
int host_game(const ge::ui::Page& page);
HostPick& host_picked();
bool same_letters(std::string_view a, std::string_view b);
void fill_host_bots(const Host& host, ge::ui::Page& page, const HostPick& pick);
std::vector<std::pair<std::string, std::string>> host_rules(const Host& host,
                                                            const ge::ui::Menu& menu);
void fill_host(const Host& host, ge::ui::Page& page);
void fill_host_maps(ge::ui::Page& page);
void fill_skill(const Host& host, ge::ui::Page& page);
void fill_cinematics(const Host& host, ge::ui::Page& page);
void fill_main(const Host& host, const ge::ui::Page& page);
SelectBot& select_bot();
std::vector<std::string> bot_names(const Host& host);
void fill_select_bot(const Host& host, ge::ui::Page& page);
bool act_q3(const Host& host, ge::ui::Menu& menu, const ge::ui::MenuEvent& e);

// The rows of the game's own pages and the pages' titles (q3_pages_table.cpp).
std::span<const Entry> q3_rows();
std::span<const PageTitle> q3_page_titles();

}  // namespace detail::q3_pages

}  // namespace shooters_edge::menu
