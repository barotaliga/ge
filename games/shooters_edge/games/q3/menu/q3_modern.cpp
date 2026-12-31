// Quake III Arena's part of the modern menu (menu/modern/modern_menu.hpp): the rows and keys only
// it has, the pages of its own menu that stay, and the shared rows it has no use for.
//
// ge:summary Quake III Arena's own rows, kept pages and weapon keys in the modern menu
// ge:keywords modern-menu menu_modern modern-parts q3 weapon-keys keep-pages
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/crosshair_preview.hpp"
#include "shooters_edge/menu/modern/modern_parts.hpp"
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu {

namespace {

using namespace modern;  // the rows' spellings

constexpr Choice kRulesets[] = {{"None", "default"}, {"Competition", "competition"}};
constexpr Choice kRail[] = {{"Red", "4"},  {"Yellow", "6"},  {"Green", "2"}, {"Teal", "3"},
                            {"Blue", "1"}, {"Magenta", "5"}, {"White", "7"}};
constexpr Choice kHandicap[] = {{"None", "100"}, {"90", "90"}, {"80", "80"}, {"70", "70"},
                                {"60", "60"},    {"50", "50"}, {"40", "40"}, {"30", "30"},
                                {"20", "20"},    {"10", "10"}};
constexpr Choice kOverlay[] = {
    {"Off", "0"}, {"Upper Right", "1"}, {"Lower Right", "2"}, {"Lower Left", "3"}};
constexpr Choice kItems[] = {{"Models", "0"}, {"Pictures", "1"}};
constexpr Choice kShapes[] = {{"Off", "cg_drawcrosshair 0"},
                              {"A", "r_crosshair 0;cg_drawcrosshair 1"},
                              {"B", "r_crosshair 0;cg_drawcrosshair 2"},
                              {"C", "r_crosshair 0;cg_drawcrosshair 3"},
                              {"D", "r_crosshair 0;cg_drawcrosshair 4"},
                              {"E", "r_crosshair 0;cg_drawcrosshair 5"},
                              {"F", "r_crosshair 0;cg_drawcrosshair 6"},
                              {"G", "r_crosshair 0;cg_drawcrosshair 7"},
                              {"H", "r_crosshair 0;cg_drawcrosshair 8"},
                              {"I", "r_crosshair 0;cg_drawcrosshair 9"},
                              {"J", "r_crosshair 0;cg_drawcrosshair 10"},
                              {"Dot", "r_crosshair 1;cg_drawcrosshair 4"},
                              {"Open Cross", "r_crosshair 2;cg_drawcrosshair 4"},
                              {"Cross and Dot", "r_crosshair 3;cg_drawcrosshair 4"},
                              {"T", "r_crosshair 4;cg_drawcrosshair 4"},
                              {"Ring", "r_crosshair 5;cg_drawcrosshair 4"},
                              {"Broken Ring", "r_crosshair 6;cg_drawcrosshair 4"},
                              {"Side Arcs", "r_crosshair 7;cg_drawcrosshair 4"},
                              {"Chevron", "r_crosshair 8;cg_drawcrosshair 4"},
                              {"Needles", "r_crosshair 9;cg_drawcrosshair 4"},
                              {"Horizon", "r_crosshair 10;cg_drawcrosshair 4"}};

constexpr Entry figure(std::string_view id, std::string_view text, std::string_view hint) {
  return {.page = "setup",
          .id = id,
          .text = text,
          .kind = ItemKind::choice,
          .hint = hint,
          .needs = "model"};
}

constexpr ModernRow kRows[] = {
    {door("main", "cinematics", "Cinematics", "cinematics", "The game's films."), "demos"},
    // There only with the mission pack beside the game (build_menu).
    {{.page = "main",
      .id = "pack_missionpack",
      .text = "Team Arena",
      .hint = "The mission pack: its team games, weapons and arenas."},
     "games"},
    {{.page = "main", .id = "mods", .text = "Mods", .hint = "The mods beside the game."}, "games"},

    // The single-player page is the game's own, arenas by picture.
    {{.page = "main",
      .id = "single",
      .text = "Single Player",
      .hint = "The arenas, tier by tier.",
      .opens = "single",
      .needs = "sv",
      .needs_game = true},
     {}},

    {door("game", "start", "Team", "team", "Pick your side and play.", "team"), "back"},
    {door("game", "addbot", "Add Bots", "addbots", "Bots join the arena, by name.", "hostline"),
     "start"},
    {door("game", "removebots", "Remove Bots", "removebots", "Bots leave the arena, by name.",
          "kickbot"),
     "addbot"},
    {door("game", "orders", "Team Orders", "orders", "Tell your team's bots what to do.",
          "teamorder"),
     "removebots"},
    {door("game", "restart", "Restart", "restart", "The match again from its start.", "hostline"),
     "server"},

    {door("multi", "specify", "Join by Address", "specify", "A server you know the address of.",
          "connect"),
     "join"},
    {door("multi", "host", "Host", "hostmap", "Start a match on this computer.", "sv"), {}},

    {figure("model", "Model", "The figure the others see."), "name"},
    {figure("figskin", "Skin", "What that figure wears."), "model"},
    {door("setup", "playermodel", "All Models", "playermodel", "Every figure and skin by its head.",
          "model"),
     "figskin"},
    {pick("setup", "color1", "Rail Colour", kRail, "The colour of your railgun's trail."),
     "playermodel"},
    {toggle("setup", "cg_forcemodel", "Same Model for All", "Everyone drawn as your own figure."),
     "color1"},
    {advanced(offer("setup", "handicap", "Handicap", kHandicap,
                    "Play with less health and do less harm, to even a match.")),
     "cg_forcemodel"},

    {toggle("play", "cg_autoswitch", "Switch on Pickup",
            "A weapon you pick up is taken in hand at once."),
     "head_weapon"},
    {pick("play", "ruleset", "Ruleset", kRulesets,
          "A league's rules. Changed only while you are on no server."),
     {}},
    {pick("graphics", "cg_simpleitems", "Items", kItems, "Items as models, or as flat pictures."),
     "r_textures_upscale"},
    {pick("hud", "cg_drawteamoverlay", "Team List", kOverlay,
          "Your team's health, armour and places."),
     "scr_clock"},
    {pairs("crosshair", kCrosshairStyleRow, "Style", "cg_drawcrosshair", kShapes,
           "The game's own ten marks, A to J, or one drawn sharp on your screen."),
     {}},
    {toggle("crosshair", "cg_crosshairhealth", "Colour by Health", "It turns red as you are hurt."),
     "crosshair_color"},
    {toggle("crosshair", "cg_drawcrosshairnames", "Player Names",
            "The name of whoever you aim at."),
     "cg_crosshairhealth"},
    {toggle("online", "cl_allowdownload", "Downloads", "Arenas you lack, from the server."),
     "rate"},
};
// One renderer drew this game; its figures have no shirt and trousers; an arena is not saved.
constexpr std::string_view kWithout[] = {"video/vid_ref", "setup/topcolor",  "setup/bottomcolor",
                                         "setup/qwskin",  "setup/figweapon", "game/save",
                                         "game/load"};
constexpr PageTitle kKeep[] = {{"single", "Choose Level"},
                               {"spreset", "Reset Game?"},
                               {"skill", "Difficulty"},
                               {"cinematics", "Cinematics"},
                               {"specify", "Join by Address"},
                               {"host", "Host"},
                               {"hostmap", "Host"},
                               {"selectbot", "Select Bot"},
                               {"playermodel", "Player Model"},
                               {"loadconfig", "Load Config"},
                               {"saveconfig", "Save Config"},
                               {"restart", "Restart?"},
                               {"server", "Server"},
                               {"stream", "Streaming"},
                               {"quit", "Quit"},
                               {"team", "Team"},
                               {"addbots", "Add Bots"},
                               {"removebots", "Remove Bots"},
                               {"orders", "Team Orders"}};
constexpr Control kKeys[] = {
    {"weapon 1", "Gauntlet", "Weapons"},
    {"weapon 2", "Machinegun", "Weapons"},
    {"weapon 3", "Shotgun", "Weapons"},
    {"weapon 4", "Grenade Launcher", "Weapons"},
    {"weapon 5", "Rocket Launcher", "Weapons"},
    {"weapon 6", "Lightning Gun", "Weapons"},
    {"weapon 7", "Railgun", "Weapons"},
    {"weapon 8", "Plasma Gun", "Weapons"},
    {"weapon 9", "BFG", "Weapons"},
    {"+gesture", "Gesture", "Chat"},
    {"messagemode3", "Say to Target", "Chat"},
    {"messagemode4", "Say to Attacker", "Chat"},
};
constexpr ModernParts kParts{.rows = kRows, .without = kWithout, .keep = kKeep, .keys = kKeys};

}  // namespace

const ModernParts& q3_modern_parts() { return kParts; }

}  // namespace shooters_edge::menu
