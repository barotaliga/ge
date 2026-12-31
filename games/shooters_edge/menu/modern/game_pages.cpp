// THE MODERN MENU: Game (the weapon in your hands, the view, the rules, recording, the menu).
//
// ge:summary The modern menu's rows: held weapon, view, ruleset, recording, saving and the menu
// ge:summary itself
// ge:keywords modern-menu menu_modern game-page weapon-switch viewmodel sway camera ruleset
// ge:keywords record screenshots streaming cr_menu
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu::modern {

namespace {

constexpr Choice kHeld[] = {{"Right", "0"}, {"Centre", "1"}, {"Left", "-1"}};
constexpr Choice kLens[] = {{"Same", "0"}, {"60", "60"}, {"70", "70"},   {"80", "80"},
                            {"90", "90"},  {"95", "95"}, {"100", "100"}, {"110", "110"}};
constexpr Choice kMotion[] = {{"Off", "0"}, {"Low", "0.5"}, {"Normal", "1"}};
constexpr Choice kStride[] = {{"Game", "0"}, {"Quake III", "1"}};
constexpr Choice kRulesets[] = {{"None", "default"},
                                {"Competition", "competition"},
                                {"Smackdown", "smackdown"},
                                {"Smackdrive", "smackdrive"},
                                {"QCon", "qcon"},
                                {"Thunderdome", "thunderdome"},
                                {"MTFL", "mtfl"}};
constexpr Choice kPictures[] = {{"JPG", "jpg"}, {"PNG", "png"}, {"AVIF", "avif"}};
constexpr Choice kSaving[] = {{"On Exit", "1"}, {"Per Game", "2"}, {"Never", "0"}};
constexpr Choice kMenu[] = {{"Modern", "1"}, {"Original", "0"}};
constexpr Choice kStands[] = {{"Centre", "0"}, {"Top", "1"}};
constexpr Choice kLooks[] = {{"Game", ""},       {"Shooter's Edge", "se"}, {"Quake", "q1"},
                             {"Quake II", "q2"}, {"Quake III", "q3"},      {"Wolfenstein", "rtcw"}};
constexpr Choice kBehind[] = {{"Off", ""}, {"On", "auto"}};

constexpr std::string_view kPlay = "play";

constexpr Entry kRows[] = {
    heading(kPlay, "head_weapon", "Weapon"),
    advanced(toggle(kPlay, "cl_quickweapon", "Quick Fire",
                    "A weapon's key fires it at once, then the old one comes back.")),
    advanced(toggle(kPlay, "cl_weapongroups", "Weapon Groups",
                    "A key picks the best of its group, again the next.")),
    also(toggle(kPlay, "r_viewmodel", "Show Weapon", "The weapon in your hands."), "gun hide"),
    pick(kPlay, "r_viewmodel_center", "Weapon Position", kHeld, "Where it is held."),
    advanced(dial(kPlay, "r_viewmodel_y", "Weapon Height", -4, 4, 0.5, "Higher or lower.")),
    advanced(percent(kPlay, "r_viewmodel_sway", "Weapon Sway", 0, 2, 0.25,
                     "How much it swings as you walk and turn.")),
    also(advanced(offer(kPlay, "r_viewmodel_fov", "Weapon FOV", kLens,
                        "How large it looks. Same: as wide as your view.")),
         "field of view gun"),
    advanced(toggle(kPlay, "r_viewmodel_hands", "Hands", "The hands and arms that hold it.")),
    heading(kPlay, "head_view", "View"),
    also(offer(kPlay, "v_motion", "Camera Movement", kMotion,
               "The view bobs, leans and dips as you move."),
         "bob roll sway sickness"),
    advanced(pick(kPlay, "v_stride", "Walk Style", kStride, "How the view bobs as you walk.")),
    advanced(percent(kPlay, "v_jolt", "Explosion Shake", 0, 2, 0.25, "Blasts shake the view.")),
    also(advanced(toggle(kPlay, "v_blend", "Screen Tint",
                         "Colour over the view when hurt, under water or powered up.")),
         "flash pain blend"),
    advanced(toggle(kPlay, "v_body", "Own Body", "You see your body when you look down.")),
    also(advanced(percent(kPlay, "r_fullbrightskins", "Bright Players", 0, 1, 0.1,
                          "Players lit in the dark; many rulesets forbid it.")),
         "fullbright skins"),
    heading(kPlay, "head_rules", "Rules and Recording"),
    pick(kPlay, "ruleset", "Ruleset", kRulesets,
         "A league's rules. Changed only while you are on no server."),
    toggle(kPlay, "match_auto_record", "Record Matches", "Every match kept as a demo."),
    advanced(toggle(kPlay, "match_auto_spectating", "Record as Spectator",
                    "The matches you watch too.")),
    {.page = kPlay,
     .id = "screenshots",
     .text = "My Screenshots",
     .hint = "Look through them, delete the ones to go.",
     .needs = "screenshot"},
    advanced(offer(kPlay, "scr_format", "Screenshot Format", kPictures,
                   "PNG loses nothing, AVIF is smallest.")),
    door(kPlay, "stream", "Streaming", "stream", "Your game live on Twitch or YouTube.",
         "stream_service"),
    heading(kPlay, "head_menu", "Menu and Settings"),
    also(pick(kPlay, "menu_modern", "Menu", kMenu,
              "This menu, or the one the game came with. \"menu_modern 1\" brings this back."),
         "classic old"),
    pick(kPlay, "cr_menu", "Menu Look", kLooks, "Whose letters and frames the menu wears."),
    percent(kPlay, "menu_scale", "Menu Size", 0.5, 1, 0.05, "How large the menu is drawn."),
    advanced(toggle(kPlay, "menu_fill", "Use Free Space",
                    "A smaller menu shows more rows instead of standing alone.")),
    percent(kPlay, "menu_padding", "Menu Padding", 0, 0.25, 0.05,
            "Room kept free at the screen's edges by a smaller menu."),
    pick(kPlay, "menu_align", "Menu Position", kStands, "Where a smaller menu stands."),
    advanced(offer(kPlay, "menu_attract", "Demo Behind Menu", kBehind,
                   "A recorded match plays behind the main menu.")),
    advanced(pick(kPlay, "cfg_save_auto", "Save Settings", kSaving,
                  "Per Game: each game keeps its own. Never: only with cfg_save.")),
    advanced(order(kPlay, "console", "Console", "toggleconsole", "toggleconsole",
                   "Type any command or setting.")),
};

}  // namespace

std::span<const Entry> game_rows() { return kRows; }

}  // namespace shooters_edge::menu::modern
