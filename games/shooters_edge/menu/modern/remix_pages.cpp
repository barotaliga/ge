// THE MODERN MENU: Remix, what is taken from the other games.
//
// ge:summary The modern menu's rows: classic remix
// ge:keywords modern-menu menu_modern remix cr_enabled items monsters players movement sounds
// ge:keywords announcer grapple techs
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu::modern {

namespace {

constexpr Choice kMonsters[] = {
    {"Game", ""}, {"Quake", "q1"}, {"Quake II", "q2"}, {"Wolfenstein", "rtcw"}};
constexpr Choice kItems[] = {
    {"Game", ""},        {"Quake", "q1"},         {"Quake II", "q2"},
    {"Quake III", "q3"}, {"Wolfenstein", "rtcw"}, {"Shooter's Edge", "se"}};
constexpr Choice kGames[] = {{"Game", ""},
                             {"Quake", "q1"},
                             {"Quake II", "q2"},
                             {"Quake III", "q3"},
                             {"Wolfenstein", "rtcw"}};
constexpr Choice kThird[] = {{"Game", ""}, {"Quake III", "q3"}};
constexpr Choice kFlag[] = {{"Off", ""}, {"On", "q2"}};

constexpr std::string_view kRemix = "remix";

constexpr Entry kRows[] = {
    pick(kRemix, "cr_enabled", "Remix", kOffOn, "Play with things from the other games you have."),
    pick(kRemix, "cr_items", "Weapons and Items", kItems, "Whose lie on the map."),
    pick(kRemix, "cr_monsters", "Monsters", kMonsters, "Whose you fight."),
    pick(kRemix, "cr_player", "Players", kGames, "Whose figures everyone is."),
    pick(kRemix, "cr_physics", "Movement", kGames, "Whose running, jumping and strafing."),
    pick(kRemix, "cr_bots", "Bots", kThird, "Whose bots join."),
    pick(kRemix, "cr_sounds", "Sounds", kGames, "Whose shots, blasts and voices."),
    pick(kRemix, "cr_announcer", "Announcer", kThird, "Whose voice counts the match down."),
    advanced(pick(kRemix, "cr_awards", "Awards", kThird, "Whose medals a match gives.")),
    advanced(pick(kRemix, "cr_hitsound", "Hit Sound", kThird, "Whose beep when you hit.")),
    advanced(pick(kRemix, "cr_hurt", "Pain", kThird, "Whose blood on the screen when hurt.")),
    advanced(pick(kRemix, "cr_crosshair", "Crosshairs", kGames, "Whose marks you aim with.")),
    pick(kRemix, "cr_menu", "Menu Look", kItems, "Whose letters and frames the menu wears."),
    pick(kRemix, "cr_grapple", "Grapple", kFlag, "Quake II's hook on a cable, on its own key."),
    pick(kRemix, "cr_techs", "Techs", kFlag, "Quake II's four lasting powers on the map."),
    advanced(pick(kRemix, "cr_expansions", "Mission Packs", kOffOn, "Their things join in.")),
    advanced(pick(kRemix, "cr_over_mods", "Over Mods", kOffOn, "The movement holds in mods too.")),
    also(advanced(dial(kRemix, "cr_items_strong_min", "Strong Weapons Min", 0, 8, 1,
                       "How many strong weapons a map keeps at least.")),
         "balance"),
    also(advanced(percent(kRemix, "cr_items_strong_share", "Strong Weapons Max", 0, 1, 0.1,
                          "The share of a map's weapons that may be strong.")),
         "balance"),
    also(advanced(dial(kRemix, "cr_items_strong_same", "Same Strong Weapon", 0, 8, 1,
                       "How many of one a map keeps; 0 no limit.")),
         "balance"),
    also(advanced(dial(kRemix, "cr_items_weak_same", "Same Weak Weapon", 0, 16, 1,
                       "How many of one a map keeps; 0 no limit.")),
         "balance"),
    also(advanced(dial(kRemix, "cr_items_pool_radius", "Gather Pickups", 0, 512, 32,
                       "How near small pickups lie to become one large.")),
         "balance"),
};

}  // namespace

std::span<const Entry> remix_rows() { return kRows; }

}  // namespace shooters_edge::menu::modern
