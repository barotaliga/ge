// THE MODERN MENU: Settings, the page that leads to every settings page, and Player.
//
// ge:summary The modern menu's rows: the settings pages' list and the player's page
// ge:keywords modern-menu menu_modern settings-hub player-page name model skin colours clan-tag
// ge:keywords configs reset search
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu::modern {

namespace {

constexpr Choice kColours[] = {{"0", "0"},   {"1", "1"},   {"2", "2"},   {"3", "3"},  {"4", "4"},
                               {"5", "5"},   {"6", "6"},   {"7", "7"},   {"8", "8"},  {"9", "9"},
                               {"10", "10"}, {"11", "11"}, {"12", "12"}, {"13", "13"}};
constexpr Choice kShowHide[] = {{"Show", "0"}, {"Hide", "1"}};
constexpr Choice kFigures[] = {{"Original", "classic"}, {"Warden", "warden"}};
constexpr Choice kTheirOwn[] = {{"Their Own", ""}};

constexpr Entry kRows[] = {
    door("options", "player", "Player", "setup", "Your name and how you look."),
    door("options", "video", "Video", "video", "The screen, the quality and the frame rate."),
    door("options", "audio", "Audio", "audio", "Volumes, headphones and voice chat."),
    door("options", "controls", "Controls", "mouse", "The mouse and your keys."),
    door("options", "play", "Game", "play", "The weapon, the view, the rules and recording."),
    door("options", "hud", "HUD", "hud", "What stands over the picture while you play."),
    door("options", "crosshair", "Crosshair", "crosshair", "Its shape, colour and size."),
    door("options", "online", "Online", "online", "Servers, downloads, chat and Discord."),

    // The names the page's figure and colour picker know their rows by stay as they were.
    typed("setup", "name", "Name", "The name the others see: type it here."),
    pick("setup", "topcolor", "Shirt", kColours, "Your shirt's colour; a team wears the team's."),
    pick("setup", "bottomcolor", "Trousers", kColours,
         "Your trousers' colour; a team wears the team's."),
    {.page = "setup",
     .id = "qwskin",
     .text = "Skin",
     .kind = ItemKind::choice,
     .hint = "The skin you wear. Others need it too to see it.",
     .needs = "skin"},
    pick("setup", "r_player_model", "Figures", kFigures,
         "How you see every player: the game's own figure, or our warden."),
    advanced(pick("setup", "hud_names_short", "Clan Tag", kShowHide,
                  "Clan tags in the names others wear on your screen.")),
    advanced(offer("setup", "enemyskin", "Enemy Skin", kTheirOwn,
                   "One skin for every enemy: type \"enemyskin <name>\" in the console.")),
    advanced(offer("setup", "teamskin", "Team Skin", kTheirOwn,
                   "One skin for your team: type \"teamskin <name>\" in the console.")),
    {.page = "setup",
     .id = "figweapon",
     .text = "Weapon Shown",
     .kind = ItemKind::choice,
     .hint = "What your figure holds here. Click it to fire, drag it to turn."},
};

}  // namespace

std::span<const Entry> player_rows() { return kRows; }

}  // namespace shooters_edge::menu::modern
