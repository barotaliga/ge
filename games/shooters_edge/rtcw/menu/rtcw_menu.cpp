// Return to Castle Wolfenstein's menu table (rtcw_menu.hpp).
//
// ge:summary Return to Castle Wolfenstein's menu rows, its key pages, save slots and menu sounds
// ge:keywords rtcw menu rtcw_menu rows weaponbank leanleft notebook quicksave menu-sounds
// ge:skill ui
// ge:test tests/rtcw_look_test.cpp
#include "shooters_edge/rtcw/menu/rtcw_menu.hpp"

#include <iterator>
#include <span>
#include <string_view>
#include <vector>

#include "shooters_edge/menu/controls_page.hpp"
#include "shooters_edge/rtcw/menu/rtcw_look.hpp"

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
    {"weaponbank 1", "Knife", "Shoot"},
    {"weaponbank 2", "Pistols", "Shoot"},
    {"weaponbank 3", "Light Machineguns", "Shoot"},
    {"weaponbank 4", "Rifles", "Shoot"},
    {"weaponbank 5", "Heavy Machineguns", "Shoot"},
    {"weaponbank 6", "Grenades", "Shoot"},
    {"weaponbank 7", "Rockets", "Shoot"},
    {"weaponbank 8", "Venom", "Shoot"},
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
};

constexpr Choice kHints[] = {
    {"OFF", "0"}, {"SIZE PULSE", "1"}, {"STROBE", "2"}, {"FADE", "3"}, {"SOLID", "4"}};
constexpr Choice kCrosshairSizes[] = {
    {"TINY", "12"}, {"SMALL", "24"}, {"MEDIUM", "32"}, {"LARGE", "48"}, {"HUGE", "64"}};
constexpr Choice kAutoswitch[] = {{"OFF", "0"},           {"ALWAYS", "1"},
                                  {"IF NEW", "2"},        {"IF BETTER", "3"},
                                  {"NEW OR BETTER", "4"}, {"NEW AND BETTER", "5"}};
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
    {.page = "game", .id = "controls", .text = "CONTROLS", .opens = "controls"},
    {.page = "game", .id = "options", .text = "OPTIONS", .opens = "options"},
    {.page = "game", .id = "video", .text = "VIDEO", .opens = "video"},
    {.page = "game", .id = "leave", .text = "EXIT", .opens = "leave"},

    // What the player sees of the game round the view, and what the weapon keys do.
    {.page = "view",
     .id = "cg_cursorHints",
     .text = "CURSOR HINTS",
     .kind = ItemKind::choice,
     .hint = "How the sign for what you look at (a door, an item) is shown.",
     .needs = "cg_cursorHints",
     .target = Target::client,
     .choices = kHints},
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

// A shared row with no place here: the root's own, the status bars and the renderer the older games
// choose between.
bool left_out(const Entry& e) {
  return e.page == "main" || e.page == "single" || e.id.starts_with("hud_") || e.id == "vid_ref";
}

constexpr std::string_view kSlots[] = {"quicksave", "s0", "s1", "s2", "s3",  "s4", "s5",
                                       "s6",        "s7", "s8", "s9", "s10", "s11"};

// One click for all it does, as its menus have.
constexpr std::string_view kClick = "misc/menu2.wav";
constexpr MenuSoundNames kSounds{
    .move = kClick, .change = kClick, .enter = kClick, .back = kClick, .blocked = {}};

}  // namespace

const MenuTable& rtcw_menu() {
  static const MenuTable& shared = classic_menu();
  static const std::vector<PageTitle> pages = [] {
    std::vector<PageTitle> out(shared.pages.begin(), shared.pages.end());
    out.push_back({"game", ""});
    out.push_back({"view", "VIEW OPTIONS"});
    out.push_back({"leave", "EXIT"});
    return out;
  }();
  static const std::vector<Entry> rows = [] {
    std::vector<Entry> out(std::begin(kRows), std::end(kRows));
    for (const Entry& e : shared.entries)
      if (!left_out(e)) {
        out.push_back(e);
        if (e.page == "options" && e.id == "video") out.push_back(kViewDoor);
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
    return t;
  }();
  return table;
}

}  // namespace shooters_edge::menu
