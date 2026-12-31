// Return to Castle Wolfenstein's menu table (rtcw_menu.hpp).
//
// ge:summary Return to Castle Wolfenstein's menu rows, its key pages, save slots and menu sounds
// ge:keywords rtcw menu rtcw_menu rows weaponbank leanleft notebook quicksave menu-sounds
// ge:skill ui
// ge:test tests/rtcw_look_test.cpp
#include "shooters_edge/games/rtcw/menu/rtcw_menu.hpp"

#include <algorithm>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/console.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_host_page.hpp"
#include "shooters_edge/games/rtcw/menu/rtcw_look.hpp"
#include "shooters_edge/menu/controls_page.hpp"
#include "shooters_edge/menu/crosshair_preview.hpp"

namespace shooters_edge::menu {

namespace {

using ge::ui::ItemKind;

constexpr Control kKeys[] = {
    {"+lookup", "Look Up", "Look"},
    {"+lookdown", "Look Down", "Look"},
    {"+mlook", "Mouse Look", "Look"},
    {"centerview", "Center View", "Look"},
    {"+zoom", "Binoculars", "Look"},
    {"zoomin", "Zoom In", "Look"},
    {"zoomout", "Zoom Out", "Look"},
    {"+forward", "Forward", "Move"},
    {"+back", "Backpedal", "Move"},
    {"+moveleft", "Move Left", "Move"},
    {"+moveright", "Move Right", "Move"},
    {"+speed", "Run / Walk", "Move"},
    {"+sprint", "Sprint", "Move"},
    {"+leanleft", "Lean Left", "Move"},
    {"+leanright", "Lean Right", "Move"},
    {"+moveup", "Jump", "Move"},
    {"+movedown", "Crouch", "Move"},
    {"+left", "Turn Left", "Move"},
    {"+right", "Turn Right", "Move"},
    {"+strafe", "Strafe", "Move"},
    {"+attack", "Attack", "Shoot"},
    {"weapalt", "Alternate Weapon", "Shoot"},
    {"+reload", "Reload", "Shoot"},
    {"weapnext", "Next Weapon", "Shoot"},
    {"weapprev", "Previous Weapon", "Shoot"},
    {"weapnextinbank", "Next In Bank", "Shoot"},
    {"weapprevinbank", "Previous In Bank", "Shoot"},
    // 1 to 8 are the window's own keys in every game; here `weapon n` turns within its kind too.
    {"weapon 1", "Knife", "Shoot"},
    {"weapon 2", "Pistols", "Shoot"},
    {"weapon 3", "Light Machineguns", "Shoot"},
    {"weapon 4", "Rifles", "Shoot"},
    {"weapon 5", "Heavy Machineguns", "Shoot"},
    {"weapon 6", "Grenades", "Shoot"},
    {"weapon 7", "Rockets", "Shoot"},
    {"weapon 8", "Venom", "Shoot"},
    {"weaponbank 9", "Flamethrower", "Shoot"},
    {"weaponbank 10", "Tesla", "Shoot"},
    {"+activate", "Activate", "Misc"},
    {"+kick", "Kick", "Misc"},
    {"+useitem", "Use Item", "Misc"},
    {"itemnext", "Next Item", "Misc"},
    {"itemprev", "Previous Item", "Misc"},
    {"notebook", "Notebook", "Misc"},
    {"savegame quicksave", "Quicksave", "Misc"},
    {"loadgame quicksave", "Quickload", "Misc"},
    {"kill", "Cyanide", "Misc"},
    {"+dropweapon", "Drop Weapon", "Match"},
    {"OpenLimboMenu", "Side and Class", "Match"},
    {"mp_QuickMessage", "Quick Message", "Match"},
    {"vote yes", "Vote Yes", "Match"},
    {"vote no", "Vote No", "Match"},
};

constexpr Choice kHints[] = {
    {"OFF", "0"}, {"SIZE PULSE", "1"}, {"STROBE", "2"}, {"FADE", "3"}, {"SOLID", "4"}};
constexpr Choice kCrosshairSizes[] = {
    {"TINY", "12"}, {"SMALL", "24"}, {"MEDIUM", "32"}, {"LARGE", "48"}, {"HUGE", "64"}};
constexpr Choice kAutoswitch[] = {{"OFF", "0"},           {"ALWAYS", "1"},
                                  {"IF NEW", "2"},        {"IF BETTER", "3"},
                                  {"NEW OR BETTER", "4"}, {"NEW AND BETTER", "5"}};
constexpr Choice kLanguages[] = {
    {"ENGLISH", "0"}, {"FRENCH", "1"}, {"GERMAN", "2"}, {"ITALIAN", "3"}, {"SPANISH", "4"}};
// Every game's common rulesets (shooters_edge/classic/rulesets.hpp's competition_rulesets).
constexpr Choice kPointers[] = {{"ORIGINAL", "0"}, {"1", "1"}, {"2", "2"}, {"3", "3"}};
static_assert(std::size(kPointers) == kPointerChoices + 1);
constexpr Choice kRulesets[] = {{"NONE", "default"}, {"COMPETITION", "competition"}};
constexpr Choice kPickUp[] = {{"BY WALKING", "1"}, {"USE KEY", "0"}};
constexpr Choice kWheelZoom[] = {{"OFF", "0"}, {"ON", "1"}, {"REVERSED", "2"}};

constexpr Entry kRows[] = {
    {.page = "main",
     .id = "single",
     .text = "PLAY",
     .hint = "The campaign from its start.",
     .opens = "single",
     .needs_game = true},
    {.page = "main",
     .id = "load",
     .text = "LOAD GAME",
     .hint = "Go on from a saved game.",
     .opens = "load",
     .needs = "load"},
    {.page = "main",
     .id = "options",
     .text = "OPTIONS",
     .hint = "The keys, the mouse, the picture and the sound.",
     .opens = "options"},
    {.page = "main",
     .id = "multi",
     .text = "MULTIPLAYER",
     .hint = "Start a match with its rules, or join one.",
     .opens = "multi",
     .needs_game = true},
    {.page = "main",
     .id = "demos",
     .text = "DEMOS",
     .hint = "Watch a recorded game.",
     .needs = "playdemo"},
    {.page = "main",
     .id = "games",
     .text = "GAMES",
     .hint = "Pick the game you play and find it on this computer."},
    {.page = "main", .id = "quit", .text = "QUIT", .hint = "Leave the game.", .opens = "quit"},

    {.page = "single",
     .id = "easy",
     .text = "Don't hurt me.",
     .hint = "The enemies hit less hard and see less well.",
     .line = "g_gameskill 1; newgame",
     .needs = "newgame",
     .closes = true},
    {.page = "single",
     .id = "normal",
     .text = "Bring'em on!",
     .hint = "The enemies fight as they were trained to.",
     .line = "g_gameskill 2; newgame",
     .needs = "newgame",
     .closes = true},
    {.page = "single",
     .id = "hard",
     .text = "I am Death incarnate!",
     .hint = "The enemies hit hard and miss little.",
     .line = "g_gameskill 3; newgame",
     .needs = "newgame",
     .closes = true},
    {.page = "single", .id = "back", .text = "BACK", .kind = ItemKind::back},

    {.page = "game", .id = "save", .text = "SAVE", .opens = "save", .needs = "save"},
    {.page = "game", .id = "load", .text = "LOAD", .opens = "load", .needs = "load"},
    {.page = "game", .id = "sides", .text = "TEAM", .line = "openlimbomenu", .closes = true},
    {.page = "game", .id = "vote", .text = "CALL VOTE", .opens = "vote"},
    {.page = "game", .id = "controls", .text = "CONTROLS", .opens = "controls"},
    {.page = "game", .id = "options", .text = "OPTIONS", .opens = "options"},
    {.page = "game", .id = "video", .text = "VIDEO", .opens = "video"},
    {.page = "game", .id = "leave", .text = "EXIT", .opens = "leave"},

    // What the player sees of the game round the view, and what the weapon keys do.
    {.page = "view",
     .id = "cl_language",
     .text = "LANGUAGE",
     .kind = ItemKind::choice,
     .hint = "What the menus and a match are told in.",
     .needs = "cl_language",
     .target = Target::client,
     .choices = kLanguages},
    {.page = "view",
     .id = "cg_cursorHints",
     .text = "CURSOR HINTS",
     .kind = ItemKind::choice,
     .hint = "How the sign for what you look at (a door, an item) is shown.",
     .needs = "cg_cursorHints",
     .target = Target::client,
     .choices = kHints},
    {.page = "view",
     .id = "cg_drawCrosshair",
     .text = "CROSSHAIR",
     .kind = ItemKind::slider,
     .hint = "One of the game's ten marks; none at the left.",
     .needs = "cg_drawCrosshair",
     .target = Target::client,
     .min = 0,
     .max = 10,
     .step = 1},
    {.page = "view",
     .id = kCrosshairStyleRow,
     .text = "CROSSHAIR STYLE",
     .kind = ItemKind::choice,
     .hint = "Ten crosshairs shared by every game, or the mark above.",
     .needs = kCrosshairStyleRow,
     .target = Target::client,
     .choices = kCrosshairStyles},
    {.page = "view",
     .id = "cg_crosshairSize",
     .text = "CROSSHAIR SIZE",
     .kind = ItemKind::choice,
     .needs = "cg_crosshairSize",
     .target = Target::client,
     .choices = kCrosshairSizes},
    {.page = "view",
     .id = "cg_crosshairAlpha",
     .text = "CROSSHAIR ALPHA",
     .kind = ItemKind::slider,
     .hint = "How solid the crosshair is drawn.",
     .needs = "cg_crosshairAlpha",
     .target = Target::client,
     .min = 0.1,
     .max = 1,
     .step = 0.1},
    {.page = "view",
     .id = "cg_hudAlpha",
     .text = "HUD ALPHA",
     .kind = ItemKind::slider,
     .hint = "How solid the status bar is drawn.",
     .needs = "cg_hudAlpha",
     .target = Target::client,
     .min = 0.1,
     .max = 1,
     .step = 0.1},
    {.page = "view",
     .id = "viewsize",
     .text = "VIEW SIZE",
     .kind = ItemKind::slider,
     .hint = "How much of the screen the view fills.",
     .needs = "viewsize",
     .target = Target::client,
     .min = 30,
     .max = 100,
     .step = 10},
    {.page = "view",
     .id = "cg_autoswitch",
     .text = "AUTOSWITCH",
     .kind = ItemKind::choice,
     .hint = "Which weapons come into hand as you pick them up.",
     .needs = "cg_autoswitch",
     .target = Target::client,
     .choices = kAutoswitch},
    {.page = "view",
     .id = "cg_useWeapsForZoom",
     .text = "WEAPON KEYS ZOOM",
     .kind = ItemKind::choice,
     .hint = "The next and previous weapon keys zoom while you look through a scope.",
     .needs = "cg_useWeapsForZoom",
     .target = Target::client,
     .choices = kWheelZoom},
    {.page = "view", .id = "back", .text = "BACK", .kind = ItemKind::back},

    {.page = "vote",
     .id = "map",
     .text = "NEW MAP",
     .kind = ItemKind::choice,
     .hint = "The map to vote for."},
    {.page = "vote",
     .id = "ask_map",
     .text = "VOTE FOR THIS MAP",
     .line = "cmd callvote map {map}",
     .closes = true},
    {.page = "vote",
     .id = "who",
     .text = "PLAYER",
     .kind = ItemKind::choice,
     .hint = "The player to vote out of the match."},
    {.page = "vote", .id = "ask_kick", .text = "VOTE TO KICK", .closes = true},
    {.page = "vote",
     .id = "type",
     .text = "GAME TYPE",
     .kind = ItemKind::choice,
     .hint = "How the match is won.",
     .choices = kRtcwMatchTypes},
    {.page = "vote", .id = "ask_type", .text = "VOTE FOR THIS TYPE", .closes = true},
    {.page = "vote",
     .id = "restart",
     .text = "RESTART MAP",
     .line = "cmd callvote map_restart",
     .closes = true},
    {.page = "vote",
     .id = "next",
     .text = "NEXT MAP",
     .line = "cmd callvote nextmap",
     .closes = true},
    {.page = "vote",
     .id = "start",
     .text = "START MATCH",
     .line = "cmd callvote start_match",
     .closes = true},
    {.page = "vote",
     .id = "reset",
     .text = "RESET MATCH",
     .line = "cmd callvote reset_match",
     .closes = true},
    {.page = "vote",
     .id = "swap",
     .text = "SWAP TEAMS",
     .line = "cmd callvote swap_teams",
     .closes = true},
    {.page = "vote", .id = "back", .text = "BACK", .kind = ItemKind::back},

    // Who you are in a match, which dresses its players by side and class: no colours, no skin.
    {.page = "setup",
     .id = "name",
     .text = "NAME",
     .kind = ItemKind::text,
     .hint = "The name the others see: type it here.",
     .needs = "name",
     .target = Target::client},
    {.page = "setup",
     .id = "cg_autoactivate",
     .text = "PICK THINGS UP",
     .kind = ItemKind::choice,
     .hint = "By walking over them, or only with the use key.",
     .needs = "cg_autoactivate",
     .target = Target::client,
     .choices = kPickUp},
    {.page = "setup",
     .id = "cg_autoReload",
     .text = "RELOAD BY ITSELF",
     .kind = ItemKind::toggle,
     .hint = "An empty weapon reloads without the reload key, in a match.",
     .needs = "cg_autoReload",
     .target = Target::client},
    {.page = "setup",
     .id = "cg_teamChatsOnly",
     .text = "TEAM CHAT ONLY",
     .kind = ItemKind::toggle,
     .hint = "Read and hear only what your own side says.",
     .needs = "cg_teamChatsOnly",
     .target = Target::client},
    {.page = "setup", .id = "back", .text = "BACK", .kind = ItemKind::back},

    {.page = "leave",
     .id = "disconnect",
     .text = "EXIT TO MAIN MENU",
     .hint = "What was not saved is lost.",
     .line = "disconnect",
     .needs = "disconnect"},
    {.page = "leave",
     .id = "quit",
     .text = "EXIT GAME",
     .hint = "What was not saved is lost.",
     .opens = "quit"},
    {.page = "leave", .id = "back", .text = "BACK", .kind = ItemKind::back},
};

constexpr Entry kViewDoor{.page = "options",
                          .id = "view",
                          .text = "VIEW OPTIONS",
                          .hint = "The hints, the crosshair, the status bar and the weapon keys.",
                          .opens = "view"};

// A shared row with no place here: the root's own, the player's clothes, the status bars (their
// size with them) and the renderer the older games choose between.
bool left_out(const Entry& e) {
  return e.page == "main" || e.page == "single" || e.page == "host" || e.page == "setup" ||
         e.id.starts_with("hud_") || e.id == "vid_ref" ||
         (e.page == "options" && e.id == "viewsize");
}

// What the page ESCAPE opens has of a match's rows and of the campaign's: the first words of the
// game's own strip, and under RESUME in the modern menu.
constexpr std::string_view kMatchWords[] = {"sides", "vote"}, kCampaignWords[] = {"save", "load"};

void fill_strip(const Host& host, ge::ui::Page& page) {
  const auto listed = [](std::span<const std::string_view> words, std::string_view id) {
    return std::ranges::find(words, id) != words.end();
  };
  const auto is = [&page](int at, std::string_view id) {
    return at >= 0 && size_t(at) < page.items.size() && page.items[size_t(at)].id == id;
  };
  const std::string was = page.focus >= 0 && size_t(page.focus) < page.items.size()
                              ? page.items[size_t(page.focus)].id
                              : std::string();
  std::erase_if(page.items, [&](const ge::ui::Item& it) {
    return listed(kMatchWords, it.id) || listed(kCampaignWords, it.id);
  });
  const MenuTable& table = table_of(host);
  auto at = page.items.begin() + (table.modern_tree && is(0, "back") ? 1 : 0);
  for (const Entry& e : table.entries) {
    if (e.page != page.id || !listed(rtcw_menu_now().match ? kMatchWords : kCampaignWords, e.id))
      continue;
    ge::ui::Item it;
    it.id = e.id;
    it.text = e.text;
    it.opens = e.opens;
    if (table.modern_tree) it.hint = e.hint;
    it.disabled = (!e.needs.empty() && !host_knows(host, e.needs)) ||
                  (it.id == "vote" && (rtcw_menu_now().votable & hud::kRtcwVoteAll) == 0);
    at = std::next(page.items.insert(at, std::move(it)));
  }
  page.focus = -1;
  if (table.modern_tree)  // read again while it is up: the row in focus stays in focus
    for (size_t i = 0; i < page.items.size(); ++i)
      if (page.items[i].id == was) page.focus = int(i);
}

void offer(ge::ui::Page& page, std::string_view row, std::vector<std::string> choices) {
  ge::ui::Item* it = page.find(row);
  if (it == nullptr) return;
  it->disabled = it->disabled || choices.empty();
  it->choice = std::clamp(it->choice, 0, std::max(int(choices.size()) - 1, 0));
  it->choices = std::move(choices);
  if (ge::ui::Item* ask = page.find(row == "map" ? "ask_map" : "ask_kick"))
    ask->disabled = it->disabled;
}

// The rows of each thing to vote on: they cannot be picked where the server allows no such vote.
struct VoteRows {
  int32_t votable;
  std::string_view rows[2];
};
constexpr VoteRows kVoteRows[] = {
    {hud::kRtcwVoteMap, {"map", "ask_map"}},
    {hud::kRtcwVoteKick, {"who", "ask_kick"}},
    {hud::kRtcwVoteType, {"type", "ask_type"}},
    {hud::kRtcwVoteRestart, {"restart"}},
    {hud::kRtcwVoteNext, {"next"}},
    {hud::kRtcwVoteStart, {"start"}},
    {hud::kRtcwVoteReset, {"reset"}},
    {hud::kRtcwVoteSwap, {"swap"}},
};

void fill_vote(const Host& host, ge::ui::Page& page) {
  for (const VoteRows& v : kVoteRows)
    for (const std::string_view row : v.rows)
      if (ge::ui::Item* it = row.empty() ? nullptr : page.find(row))
        it->disabled = (rtcw_menu_now().votable & v.votable) == 0;
  std::vector<std::string> maps;
  for (const std::string& map : host.maps)
    if (map.starts_with("mp_")) maps.push_back(map);
  offer(page, "map", std::move(maps));
  std::vector<std::string> names;
  for (const RtcwMenuNow::Player& p : rtcw_menu_now().players) names.push_back(p.name);
  offer(page, "who", std::move(names));
}

void fill(const Host& host, ge::ui::Page& page) {
  if (page.id == "game" && host.reading) fill_strip(host, page);
  if (page.id == "vote" && host.reading) fill_vote(host, page);
  if (rtcw_host_page(page.id) && host.reading) rtcw_fill_host_page(host, page);
}

// What a vote's button asks for, "" when nothing is chosen. A player is voted out by his number, as
// his name may hold anything.
std::string vote_line(const ge::ui::Page& page, std::string_view button) {
  const auto chosen = [&page](std::string_view row) {
    const ge::ui::Item* it = page.find(row);
    return it != nullptr ? size_t(std::max(it->choice, 0)) : size_t{0};
  };
  if (button == "ask_type")
    return "g_gametype " +
           std::string(
               kRtcwMatchTypes[std::min(chosen("type"), std::size(kRtcwMatchTypes) - 1)].value);
  const std::vector<RtcwMenuNow::Player>& players = rtcw_menu_now().players;
  const size_t who = chosen("who");
  return who < players.size() ? "clientkick " + std::to_string(players[who].client) : std::string();
}

bool act(const Host& host, ge::ui::Menu& menu, const ge::ui::MenuEvent& e) {
  const bool start =
      e.kind == ge::ui::EventKind::activated && rtcw_host_page(e.page) && e.item == "start";
  const bool vote = e.kind == ge::ui::EventKind::activated && e.page == "vote" &&
                    (e.item == "ask_kick" || e.item == "ask_type");
  const ge::ui::Page* page = menu.page(e.page);
  if ((!vote && !start) || page == nullptr) return false;
  const std::string line = vote ? vote_line(*page, e.item) : rtcw_host_line(*page);
  if (line.empty() || host.console == nullptr) return true;
  host.console->execute(vote ? "cmd callvote " + line : line);
  menu.close();
  return true;
}

constexpr std::string_view kSlots[] = {"quicksave", "s0", "s1", "s2", "s3",  "s4", "s5",
                                       "s6",        "s7", "s8", "s9", "s10", "s11"};

// A save's picture is its mission's (server/rtcw_save.cpp writes the line).
std::vector<std::string> pictures_of(std::string_view /*slot*/, std::string_view line) {
  constexpr std::string_view kWord = "Mission ";
  const std::string folder = "levelshots/episodeshots/e";
  std::vector<std::string> out;
  if (line.starts_with(kWord)) {
    line.remove_prefix(kWord.size());
    out.push_back(folder + std::string(line.substr(0, line.find(':'))));
  }
  out.push_back(folder + "_unknown");
  return out;
}

// One click for all it does, as its menus have.
constexpr std::string_view kClick = "misc/menu2.wav";
constexpr MenuSoundNames kSounds{
    .move = kClick, .change = kClick, .enter = kClick, .back = kClick, .blocked = {}};

}  // namespace

RtcwMenuNow& rtcw_menu_now() {
  static RtcwMenuNow now;
  return now;
}

std::span<const Control> rtcw_keys() { return kKeys; }

const MenuTable& rtcw_menu() {
  static const MenuTable& shared = classic_menu();
  static const std::vector<PageTitle> pages = [] {
    std::vector<PageTitle> out(shared.pages.begin(), shared.pages.end());
    out.push_back({"game", ""});
    out.push_back({"view", "VIEW OPTIONS"});
    out.push_back({"vote", "CALL VOTE"});
    out.push_back({kRtcwHostPage, "NEW GAME"});
    out.push_back({"leave", "EXIT"});
    return out;
  }();
  static const std::vector<Entry> rows = [] {
    std::vector<Entry> out;
    out.reserve(std::size(kRows) + rtcw_host_rows().size() + shared.entries.size() + 1);
    for (const Entry& e : kRows) out.push_back(e);
    for (const Entry& e : rtcw_host_rows()) out.push_back(e);
    for (const Entry& e : shared.entries)
      if (!left_out(e)) {
        out.push_back(e);
        if (e.page == "multi" && e.id == "host") out.back().opens = kRtcwHostPage;
        if (e.page == "multi" && e.id == "setup")
          out.back().hint = "Your name and what your hands do.";
        if (e.page == "options" && e.id == "video") out.push_back(kViewDoor);
        // Its sounds are paired with all three older games' (games/rtcw/client/rtcw_heard_as.hpp).
        if (e.id == "cr_sounds") out.back().choices = remix_choices();
        if (e.id == "m_pointer") {  // its menus draw one themselves; the names are the look's
          out.back().choices = kPointers;
          out.back().hint = "The pointer in the menus: the original, or one of the game's weapons.";
        }
        if (e.id == "ruleset") {
          out.back().choices = kRulesets;
          out.back().hint =
              "Fair play: nothing that helps and that the original game did not have. Changed "
              "only while you are not on a server.";
        }
      }
    return out;
  }();
  static const MenuTable table = [] {
    MenuTable t = shared;
    t.pages = pages;
    t.entries = rows;
    t.in_level = "game";
    t.game = "rtcw";
    t.load_slots = kSlots;
    t.save_slots = std::span(kSlots).subspan(1);
    t.look = &rtcw_look();
    t.controls = kKeys;
    t.sounds = &kSounds;
    t.save_pictures = pictures_of;
    t.fill = fill;
    t.act = act;
    t.modern = &rtcw_modern_parts();
    return t;
  }();
  return table;
}

}  // namespace shooters_edge::menu
