// Quake II's part of the modern menu (menu/modern/modern_menu.hpp): the rows and keys only it has,
// the pages of its own menu that stay, and the shared rows it has no use for.
//
// ge:summary Quake II's own rows, kept pages and weapon keys in the modern menu
// ge:keywords modern-menu menu_modern modern-parts q2 weapon-keys keep-pages
// ge:skill ui console
// ge:test tests/shooters_edge_menu_modern_test.cpp
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/menu/crosshair_preview.hpp"
#include "shooters_edge/menu/modern/modern_parts.hpp"
#include "shooters_edge/menu/modern/modern_rows.hpp"

namespace shooters_edge::menu {

namespace {

using namespace modern;  // the rows' spellings

constexpr Choice kHand[] = {{"Right", "0"}, {"Left", "1"}, {"Centre", "2"}};
constexpr Choice kHits[] = {{"Off", "0"}, {"Mark", "1"}, {"Mark and Sound", "2"}};
constexpr Choice kRulesets[] = {
    {"None", "default"}, {"Competition", "competition"}, {"Duel", "duel"}};
constexpr Choice kMaxFps[] = {{"Off", "0"},   {"60", "60"},   {"77", "77"},   {"120", "120"},
                              {"144", "144"}, {"240", "240"}, {"360", "360"}, {"500", "500"}};
constexpr Choice kShapes[] = {{"Off", "crosshair 0"},
                              {"Cross", "r_crosshair 0;crosshair 1"},
                              {"Small Dot", "r_crosshair 0;crosshair 2"},
                              {"Angle", "r_crosshair 0;crosshair 3"},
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

// The shared row's picks, over this game's own resting place: no slant samples.
constexpr Choice kFilter[] = {{"Game", "r_texturemode \"\";r_anisotropy 1"},
                              {"Nearest", "r_texturemode GL_NEAREST;r_anisotropy 1"},
                              {"Smooth", "r_texturemode GL_LINEAR_MIPMAP_LINEAR;r_anisotropy 1"},
                              {"2x", "r_texturemode GL_LINEAR_MIPMAP_LINEAR;r_anisotropy 2"},
                              {"4x", "r_texturemode GL_LINEAR_MIPMAP_LINEAR;r_anisotropy 4"},
                              {"8x", "r_texturemode GL_LINEAR_MIPMAP_LINEAR;r_anisotropy 8"},
                              {"16x", "r_texturemode GL_LINEAR_MIPMAP_LINEAR;r_anisotropy 16"}};

constexpr Entry start(std::string_view id, std::string_view text, std::string_view line,
                      std::string_view hint) {
  return order("single", id, text, line, "newgame", hint);
}
constexpr Entry figure(std::string_view id, std::string_view text, std::string_view hint) {
  return {.page = "setup",
          .id = id,
          .text = text,
          .kind = ItemKind::choice,
          .hint = hint,
          .needs = "skin"};
}

constexpr ModernRow kRows[] = {
    {start("new", "New Game: Easy", "sv skill 0; newgame", "The campaign from its start."), {}},
    {start("medium", "New Game: Medium", "sv skill 1; newgame", "The campaign from its start."),
     "new"},
    {start("hard", "New Game: Hard", "sv skill 2; newgame", "The campaign from its start."),
     "medium"},
    {start("nightmare", "New Game: Nightmare", "sv skill 3; newgame",
           "The campaign from its start, for the few."),
     "hard"},
    {door("main", "credits", "Credits", "credits", "Who made the game."), "games"},
    {door("multi", "addresses", "Favourites", "addresses", "Servers you keep by address.", "adr0"),
     "join"},

    {figure("model", "Model", "The figure the others see."), "name"},
    {figure("figskin", "Skin", "What that figure wears."), "model"},
    {pick("setup", "hand", "Weapon Hand", kHand, "The hand your weapon is held in."), "figskin"},

    {offer("video", "r_maxfps", "Max FPS", kMaxFps, "The most pictures a second."), "vid_vsync"},
    {also(pairs("graphics", "filter", "Texture Filter", "r_texturemode", kFilter,
                "How floors and walls look at a slant. Game: as the look draws them."),
          "anisotropic bilinear trilinear blocky pixels"),
     {}},
    {toggle("audio", "cl_footsteps", "Footsteps", "The steps of everyone near you."),
     "s_ambientvolume"},
    {pick("crosshair", "cl_hit_markers", "Hit Marker", kHits,
          "A mark when your shot hurts someone, on servers that tell."),
     "crosshair_alpha"},
    {pairs("crosshair", kCrosshairStyleRow, "Style", "crosshair", kShapes,
           "The game's own three marks, or one drawn sharp on your screen."),
     {}},
    {toggle("crosshair", "ch_health", "Colour by Health", "It turns red as you are hurt."),
     "crosshair_color"},
    {pick("play", "ruleset", "Ruleset", kRulesets,
          "A league's rules. Changed only while you are on no server."),
     {}},
    {toggle("online", "allow_download", "Downloads", "Maps and models you lack, from the server."),
     "rate"},
    {advanced(toggle("online", "allow_download_maps", "Get Maps", "With Downloads on.")),
     "allow_download"},
    {advanced(
         toggle("online", "allow_download_players", "Get Player Models", "With Downloads on.")),
     "allow_download_maps"},
    {advanced(toggle("online", "allow_download_models", "Get Models", "With Downloads on.")),
     "allow_download_players"},
    {advanced(toggle("online", "allow_download_sounds", "Get Sounds", "With Downloads on.")),
     "allow_download_models"},
    {advanced(toggle("online", "allow_download_textures", "Get Textures", "With Downloads on.")),
     "allow_download_sounds"},
    {advanced(toggle("online", "allow_download_pics", "Get Pictures", "With Downloads on.")),
     "allow_download_textures"},
};
// One campaign row a difficulty; the shirt and trousers are the figure's skin here; its
// `cl_maxfps` is the moves a second.
constexpr std::string_view kWithout[] = {"setup/menu_advanced", "setup/topcolor",
                                         "setup/bottomcolor",   "setup/qwskin",
                                         "video/maxfps",        "hud/hud_guns_all"};
constexpr PageTitle kKeep[] = {{"host", "Host"},
                               {"hostmore", "More Rules"},
                               {"gameflags", "Match Rules"},
                               {"addresses", "Favourites"},
                               {"moreaddresses", "More Favourites"},
                               {"server", "Server"},
                               {"stream", "Streaming"},
                               {"credits", ""},
                               {"quit", ""},
                               {"newgame", ""}};
constexpr Control kKeys[] = {
    {"weapon 1", "Blaster", "Weapons"},
    {"weapon 2", "Shotgun", "Weapons"},
    {"weapon 3", "Super Shotgun", "Weapons"},
    {"weapon 4", "Machinegun", "Weapons"},
    {"weapon 5", "Chaingun", "Weapons"},
    {"weapon 6", "Grenade Launcher", "Weapons"},
    {"weapon 7", "Rocket Launcher", "Weapons"},
    {"weapon 8", "HyperBlaster", "Weapons"},
    {"weapon 9", "Railgun", "Weapons"},
    {"use BFG10K", "BFG10K", "Weapons"},
    {"use Grenades", "Hand Grenades", "Weapons"},
    {"inven", "Inventory", "Items"},
    {"invuse", "Use Selected", "Items"},
    {"invprev", "Previous Item", "Items"},
    {"invnext", "Next Item", "Items"},
    {"invdrop", "Drop Selected", "Items"},
    {"cmd help", "Help Computer", "Items"},
    {"score", "Server's Scores", "View", true},
};
constexpr ModernParts kParts{.rows = kRows, .without = kWithout, .keep = kKeep, .keys = kKeys};

}  // namespace

const ModernParts& q2_modern_parts() { return kParts; }

}  // namespace shooters_edge::menu
