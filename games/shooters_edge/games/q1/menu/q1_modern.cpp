// Quake's part of the modern menu (menu/modern/modern_menu.hpp): the rows and keys only it has, the
// pages of its own menu that stay, and the shared rows it has no use for.
//
// ge:summary Quake's own rows, kept pages and weapon keys in the modern menu
// ge:keywords modern-menu menu_modern modern-parts q1 weapon-keys keep-pages
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/menu/modern/modern_parts.hpp"
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu {

namespace {

using namespace modern;  // the rows' spellings

constexpr Choice kSwitch[] = {{"Server", ""},         {"Never", "1"},   {"Shotgun", "2"},
                              {"Super Shotgun", "3"}, {"Nailgun", "4"}, {"Super Nailgun", "5"},
                              {"Grenades", "6"},      {"Rockets", "7"}, {"Lightning", "8"}};

constexpr ModernRow kRows[] = {
    {also(offer("play", "w_switch", "Switch on Pickup", kSwitch,
                "The best weapon a pickup may put in your hands. Server: as its rules say."),
          "autoswitch auto weapon"),
     "head_weapon"},
};
constexpr PageTitle kKeep[] = {
    {"host", "Host"}, {"server", "Server"}, {"stream", "Streaming"}, {"quit", ""}, {"newgame", ""}};
constexpr Control kKeys[] = {
    {"+moveup", "Swim Up", "Movement"},          {"weapon 1", "Axe", "Weapons"},
    {"weapon 2", "Shotgun", "Weapons"},          {"weapon 3", "Super Shotgun", "Weapons"},
    {"weapon 4", "Nailgun", "Weapons"},          {"weapon 5", "Super Nailgun", "Weapons"},
    {"weapon 6", "Grenade Launcher", "Weapons"}, {"weapon 7", "Rocket Launcher", "Weapons"},
    {"weapon 8", "Thunderbolt", "Weapons"},
};
// Nobody crouches in Quake: that key swims down, while it is held.
constexpr std::string_view kWithout[] = {"mouse/cl_crouch_toggle"};
constexpr ModernParts kParts{.rows = kRows, .without = kWithout, .keep = kKeep, .keys = kKeys};

}  // namespace

const ModernParts& q1_modern_parts() { return kParts; }

}  // namespace shooters_edge::menu
