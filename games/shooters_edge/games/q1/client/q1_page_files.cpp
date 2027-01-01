// Quake's row of client/hud/page_files.hpp: a model and a sound go by their own names, so only what
// every picture reads is listed, the sounds the client starts by itself, and the map's coloured
// light.
//
// ge:summary The files any picture of Quake reads, for a hub's page
// ge:keywords page_files q1 qw palette colormap gfx-wad basics
// ge:skill shooter net
// ge:test tests/shooters_edge_demo_content_test.cpp
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"

namespace shooters_edge::client {

namespace {

constexpr std::string_view kBasics[] = {
    "gfx/palette.lmp",
    "gfx/colormap.lmp",
    "progs/player.mdl",
    "progs/h_player.mdl",
    "progs/gib1.mdl",
    "progs/gib2.mdl",
    "progs/gib3.mdl",
    "progs/missile.mdl",
    "progs/grenade.mdl",
    "progs/spike.mdl",
    "progs/s_spike.mdl",
    "particles/",
    "gfx.wad",  // the status bar's pictures and letters
    // The scoreboard and the level's end, and the menu strips their letters are cut from.
    "gfx/mainmenu.lmp",
    "gfx/sp_menu.lmp",
    "gfx/mp_menu.lmp",
    "gfx/ranking.lmp",
    "gfx/inter.lmp",
    "gfx/complete.lmp",
    "gfx/finale.lmp",
    "gfx/pause.lmp",
    // What the client starts by itself: a hit's ricochet, a blast, a body's piece landing, water
    // and sky near the ears.
    "sound/weapons/tink1.wav",
    "sound/weapons/ric1.wav",
    "sound/weapons/ric2.wav",
    "sound/weapons/ric3.wav",
    "sound/weapons/r_exp3.wav",
    "sound/zombie/z_fall.wav",
    "sound/zombie/z_miss.wav",
    "sound/wizard/hit.wav",
    "sound/hknight/hit.wav",
    "sound/ambience/water1.wav",
    "sound/ambience/wind2.wav",
    "sound/ambience/fire1.wav",
};

constexpr std::string_view kHeard[] = {"sound/items/", "sound/misc/", "sound/player/",
                                       "sound/weapons/"};

// The whole game's models and sounds are smaller than one of its maps' packs. Health, ammunition
// and the exploding boxes are kept as maps.
constexpr std::string_view kMatch[] = {"progs/",
                                       "sound/",
                                       "gfx/",
                                       "maps/b_bh10.bsp",
                                       "maps/b_bh25.bsp",
                                       "maps/b_bh100.bsp",
                                       "maps/b_shell0.bsp",
                                       "maps/b_shell1.bsp",
                                       "maps/b_nail0.bsp",
                                       "maps/b_nail1.bsp",
                                       "maps/b_rock0.bsp",
                                       "maps/b_rock1.bsp",
                                       "maps/b_batt0.bsp",
                                       "maps/b_batt1.bsp",
                                       "maps/b_explob.bsp",
                                       "maps/b_exbox2.bsp"};

// The map's coloured light, where a pack has one.
void recorded(const DemoState& s, std::vector<std::string>& out) {
  if (!s.map.empty()) out.push_back("maps/" + s.map + ".lit");
}

}  // namespace

const PageFiles kQwPageFiles{
    .basics = kBasics, .recorded = recorded, .heard = kHeard, .match = kMatch};

}  // namespace shooters_edge::client
