// THE MODERN MENU: HUD, Crosshair and Online.
//
// ge:summary The modern menu's rows: the HUD, the crosshair and online play
// ge:keywords modern-menu menu_modern hud-page crosshair-page online-page kill-feed clock ping
// ge:keywords downloads discord chat
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/menu/crosshair_page.hpp"
#include "shooters_edge/menu/crosshair_preview.hpp"
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu::modern {

namespace {

constexpr Choice kHud[] = {{"Full", "2"}, {"No Status Bar", "1"}, {"Off", "0"}};
constexpr Choice kStyle[] = {{"Classic", "classic"}, {"Modern", "modern"},
                             {"Arena", "arena"},     {"Tactical", "tactical"},
                             {"Minimal", "minimal"}, {"Compact", "compact"}};
constexpr Choice kSides[] = {{"Left", "left"}, {"Right", "right"}};
constexpr Choice kOwned[] = {{"Owned", "0"}, {"All", "1"}};
constexpr Choice kGuns[] = {
    {"Style's Own", "look"}, {"By Ammo", "ammo"}, {"Pairs", "pairs"}, {"One Row", "row"}};
constexpr Choice kSpeed[] = {{"Off", "0"}, {"On", "1"}, {"With Falling", "2"}};
constexpr Choice kClock[] = {{"Off", "0"}, {"Time of Day", "1"}, {"Match", "2"}};
constexpr Choice kConnection[] = {{"Off", "0"}, {"Always", "1"}};
constexpr Choice kFeed[] = {{"1", "1"}, {"2", "2"}, {"3", "3"}, {"4", "4"}, {"6", "6"}, {"8", "8"}};
constexpr Choice kLines[] = {{"Off", "scr_chathud 0"},
                             {"2", "scr_chathud 1;scr_chathud_lines 2"},
                             {"4", "scr_chathud 1;scr_chathud_lines 4"},
                             {"6", "scr_chathud 1;scr_chathud_lines 6"},
                             {"8", "scr_chathud 1;scr_chathud_lines 8"}};

constexpr Choice kShapes[] = {{"Off", "crosshair 0"},
                              {"Game", "r_crosshair 0;crosshair 1"},
                              {"Dot", "r_crosshair 1;crosshair 1"},
                              {"Open Cross", "r_crosshair 2;crosshair 1"},
                              {"Cross and Dot", "r_crosshair 3;crosshair 1"},
                              {"T", "r_crosshair 4;crosshair 1"},
                              {"Ring", "r_crosshair 5;crosshair 1"},
                              {"Broken Ring", "r_crosshair 6;crosshair 1"},
                              {"Side Arcs", "r_crosshair 7;crosshair 1"},
                              {"Chevron", "r_crosshair 8;crosshair 1"},
                              {"Needles", "r_crosshair 9;crosshair 1"},
                              {"Horizon", "r_crosshair 10;crosshair 1"}};
constexpr Choice kColour[] = {{"Game", ""},
                              {"White", "255 255 255"},
                              {"Red", "255 0 0"},
                              {"Orange", "255 128 0"},
                              {"Yellow", "255 255 0"},
                              {"Green", "0 255 0"},
                              {"Cyan", "0 255 255"},
                              {"Blue", "64 128 255"},
                              {"Pink", "255 64 255"}};

constexpr Choice kPing[] = {{"Any", "0"},   {"50", "50"},   {"80", "80"},  {"100", "100"},
                            {"150", "150"}, {"200", "200"}, {"300", "300"}};
constexpr Choice kRate[] = {
    {"Low", "5000"}, {"Normal", "20000"}, {"High", "50000"}, {"LAN", "1000000"}};
constexpr Choice kChat[] = {{"All", "0"}, {"Team Only", "1"}, {"Off", "3"}};
constexpr Choice kHitMarks[] = {{"Off", "0"}, {"Mark", "1"}, {"Mark and Sound", "2"}};
constexpr Choice kWeb[] = {{"Web First", "1"}, {"Server", "0"}};
constexpr Choice kDiscord[] = {{"Off", "0"}, {"Show", "1"}, {"Show and Join", "2"}};
constexpr Choice kSnaps[] = {{"Refuse", "0"}, {"Allow", "1"}};

constexpr Entry kRows[] = {
    pick("hud", "scr_draw2d", "HUD", kHud, "All of it, all but the status bar, or nothing."),
    pick("hud", "hud_style", "Style", kStyle, "The game's own status bar, or a newer layout."),
    percent("hud", "hud_scale", "Size", 0.5, 2, 0.05, "How large it is."),
    also(percent("hud", "hud_alpha", "Opacity", 0, 1, 0.05, "How solid it is."), "transparent"),
    advanced(dial("hud", "hud_margin", "Edge Distance", 0, 200, 5,
                  "How far from the screen's edges it stands.")),
    advanced(pick("hud", "hud_vitals", "Health Side", kSides, "In the newer styles.")),
    advanced(pick("hud", "hud_guns_all", "Weapon List", kOwned,
                  "Only the weapons you carry, or every one.")),
    advanced(pick("hud", "hud_guns", "Weapon List Form", kGuns, "How the list is laid out.")),
    advanced(order("hud", "edit", "Move Parts", "hud_edit", "hud_edit",
                   "Drag each part where you want it.")),
    advanced(pick("hud", "scr_showspeed", "Speed", kSpeed, "How fast you move.")),
    also(pick("hud", "scr_clock", "Clock", kClock, "The time of day, or the match's."), "timer"),
    also(pick("hud", "scr_netgraph", "Connection", kConnection,
              "A graph of your ping and what got lost."),
         "netgraph lagometer ping loss"),
    also(offer("hud", "hud_fragfeed_lines", "Kill Feed", kFeed, "How many lines it keeps."),
         "frags obituaries"),
    also(pairs("hud", "chatlines", "Chat Lines", "scr_chathud", kLines,
               "Chat on lines of its own instead of among the messages."),
         "messages"),

    // `r_crosshair` is the id the page's drawn preview stands on.
    also(pairs("crosshair", kCrosshairStyleRow, "Style", "crosshair", kShapes,
               "The game's own mark, or one drawn sharp on your screen."),
         "shape type"),
    offer("crosshair", "crosshair_color", "Colour", kColour,
          "Your own: crosshair_color and red, green, blue in the console."),
    percent("crosshair", "crosshair_size", "Size", 0.5, 3, 0.1, "How large it is."),
    also(percent("crosshair", "crosshair_alpha", "Opacity", 0, 1, 0.05, "How solid it is."),
         "transparent"),
    also(pick("crosshair", "cl_hit_markers", "Hit Marker", kHitMarks,
              "Tells you your shot hurt someone, on servers that say so."),
         "hitmarker hit sound damage"),
    advanced(also(dial("crosshair", "crosshair_gap", "Gap", -20, 40, 1,
                       "How far its parts stand from the middle. 0 is the style's own."),
                  "spread distance")),
    advanced(also(percent("crosshair", "crosshair_thickness", "Thickness", 0.25, 5, 0.25,
                          "How thick its lines are."),
                  "width")),
    advanced(also(percent("crosshair", "crosshair_outline", "Outline", 0, 5, 0.25,
                          "The dark edge that shows it on a bright wall. 0 takes it off."),
                  "border edge")),
    // What the two do is the page's (crosshair_page.hpp).
    advanced(
        also(order("crosshair", kCopyCode, "Copy Code", "", "crosshair_code",
                   "Your crosshair as a short text, to share or to use in another game.", true),
             "crosshair_code share export")),
    advanced(also(order("crosshair", kPasteCode, "Paste Code", "", "crosshair_code",
                        "Puts on the crosshair of a code you copied.", true),
                  "crosshair_code share import")),
    advanced(
        typed("crosshair", "crosshair_image", "Picture", "A picture of your own, by its name.")),

    offer("online", "sb_maxping", "Max Ping", kPing, "Servers slower than this are not listed."),
    also(offer("online", "rate", "Bandwidth", kRate, "How much the server may send you."),
         "rate speed"),
    advanced(pick("online", "cl_http", "Download From", kWeb, "Where missing maps come from.")),
    pick("online", "msg_filter", "Show Chat", kChat, "Whose lines you see."),
    pick("online", "cl_discord", "Discord", kDiscord,
         "Your friends see what you play, and may ask to join."),
    advanced(pick("online", "cl_anonymous", "Hide My Name", kOffOn,
                  "Servers tell others you play, not who you are.")),
    advanced(pick("online", "cl_predict", "Prediction", kOffOn,
                  "Your own steps shown at once, before the server answers.")),
    advanced(pick("online", "scr_allowsnap", "Server Pictures", kSnaps,
                  "A server may ask for a picture of your screen.")),
};

}  // namespace

std::span<const Entry> hud_rows() { return kRows; }

}  // namespace shooters_edge::menu::modern
