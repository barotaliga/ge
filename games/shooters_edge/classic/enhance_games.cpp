// Every classic-enhance switch against every classic game (enhance_games.hpp).
//
// ge:summary The table of every classic-enhance switch against every classic game
// ge:keywords classicenhance switches matrix every-game m107 game-reach
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_games_test.cpp
#include "shooters_edge/classic/enhance_games.hpp"

namespace ge::classic {

namespace {

// q1 qw q2 q3. The world's cells as the ce-games lab measured them at the first start of dm2,
// q2dm1 and q3dm1 (each switch off against quality 10, in mean levels: textures 0.9 / 3.5 / 2.6,
// relief 0.8 / 3.5 / 2.6, parallax 0.8 / 2.6 / 2.5, rebake 1.0 / 2.4 / 0.4, AO 0.2 / 0.2 / 0.5);
// a switch whose thing is not at those spots (water, sky, flames) is checked by reading the game.
constexpr GameReach kReach[] = {
    {"r_textures_upscale", "WWWW", ""},
    {"r_upscaler", "WWWW", ""},  // the bake's, the same enhancer for every pack
    {"r_relief", "WWWW", ""},
    {"r_parallax", "WWWW", ""},
    {"r_glow", "WWWN",
     "q2: glows over mine1's lava and its lamps in demo1; q3: its lamps glow by their own "
     "stages in every look, nothing to add"},
    {"scr_upscale", "WWWP",
     "q3: its HUD and menus draw their own pictures, only some from the cache"},
    {"r_rebake", "WWWW", ""},
    {"r_flicker", "WWWN",
     "q2: its light styles glide between steps as Quake's (base1's flickering lamps); q3: no "
     "light styles, its torches' light is baked"},
    {"r_shadows_live", "WWWW", ""},  // q2: its lamp panels cast (brush/lights.hpp)
    {"r_ao", "WWWW", ""},
    {"r_decals", "WWWW",
     "q3: scorches, holes, nail holes, the lightning's burn and the rail's, plasma's and BFG's "
     "melts shared; its gibs' stains stay with its own gibs"},
    {"r_water", "WWWW", ""},
    {"r_lava", "WWWW", "q2: mine1's lava"},
    {"r_slime", "WWNW", "q2: no slime in its maps"},
    {"r_heathaze", "WWWW", "q2: over mine1's lava; q3: over the lava its brushes hold"},
    {"r_fumes", "WWWW", "q2: over mine1's lava; q3: over the lava its brushes hold"},
    {"r_wade", "WWWW", "q2: mine1's lava; q3: the liquid read off its brushes"},
    {"r_teleports", "WWWW", "q2: its misc_teleporter pads (base3)"},
    {"r_teleports_lit", "WWWW", "q2: its pads (base3)"},
    {"r_teleports_view", "WWWW",
     "q2: a column stands over each pad teleporter; q3: its doorways keep their own view"},
    {"r_skies", "WWWW", ""},
    {"r_flames", "WWNW",
     "q2: no torch or brazier flames in its maps; q3: its torches' and braziers' flame faces "
     "burn as the shared fire"},
    {"r_bonfires", "WWNW",
     "q2: no braziers in its maps; q3: a brazier's flame faces are a large flame"},
    {"r_muzzleflash_smoke", "WWWW",
     "q2: its powder guns' fire and smoke at the held weapon's muzzle (the blaster, hyperblaster, "
     "railgun and BFG throw none)"},
    {"r_explosions", "WWWW", "q2: its blasts (demo1)"},
    {"r_trails", "WWWW", ""},
    {"r_hits", "WWWW", ""},
    {"r_blood", "WWWW", ""},
    {"v_ragdoll", "WWWW", ""},
    {"r_shells", "WWWW", ""},
    {"r_flares", "WWNW",
     "q2: no light sprites in its maps; q3: its maps' own flares (the compiler's billboards at "
     "its lights)"},
    {"r_bubbles", "WWWW",
     "q2: its bullets' and pellets' trails through water, as its rules send them; q3: its shots' "
     "and missiles' bubbles under water, each sent as its line"},
    {"r_beams", "WWWW", "q3: the lightning gun's bolt, sent as its line"},
    {"r_warps", "WWWW",
     "q2: its spawn rings (demo1); q3: the dust, the view's warp and its figures dissolving "
     "in; one leaving goes at once, its dust where it stood"},
    {"r_respawns", "WWWW",
     "q1/qw: from our servers' word, else clocked from each pickup heard (a recording, a classic "
     "server); q2: its items' holograms (the se-q2-models lab); q3: clocked from each pickup seen "
     "by "
     "the game's own times (a map's wait or spread is not known to a client)"},
    {"r_missiles", "WNWN", "q2: its monsters' bolts (demo1); qw: no monsters; q3: no monsters"},
    {"r_burning", "WWWW",
     "q2: its figures and gibs, read off its map's leaves as Quake's (mine1's lava); q3: its "
     "players smoke, catch fire and fume, and their "
     "skins char"},
    {"r_fog", "WWNW",
     "q2: its maps set no fog; q3: over its figures, marks and sky too; its fog brushes are "
     "r_fog_areas's"},
    {"r_fog_areas", "WWWW", "q2: mine1's lava; q3: its fog brushes, in place of its own fog"},
    {"r_clouds", "WWWN", "q3: its skies are its own materials, with their own cloud layers"},
    {"r_wind", "WWWW",
     "q2: smoke under its open sky (demo1); q3: its fires under an open sky sway, as Quake's "
     "(indoors sheltered)"},
    {"r_reflections", "WWWW",
     "q2: over mine1's lava; q3: traced on its polished floors (r_raytrace 2); at r_raytrace 0 "
     "the probe's gloss is as faint as Quake's, its metal floors as rough in the cache"},
    {"r_bloom", "WWWW", ""},
    {"r_models_upscale", "WWWW",
     "q2: its figures' skins from the cache's models stage; q3: its figures', weapons' and "
     "items' pictures from the cache's skins"},
    {"r_models_smooth", "WWWN",
     "q3: its models' pictures are always filtered and their frames drawn between, as the game "
     "drew them"},
    {"r_viewmodel_light", "WWWW",
     "q1/qw/q2: lit only by the lamps its grip sees (a wall shades it); q3: its light grid"},
    {"s_upscale", "WWWW",
     "q2: its sounds from the cache's sound stage (demo1's top band twice as full); q3: its steps "
     "and borrowed voices by their files"},
    {"s_acoustics", "WWWW", "q2: base1's rooms ring 1.5 to 2.8 s by their size"},
};

}  // namespace

std::span<const GameReach> game_reach() { return kReach; }

const GameReach* find_reach(std::string_view id) {
  for (const GameReach& r : kReach)
    if (r.id == id) return &r;
  return nullptr;
}

char reach_of(const GameReach& row, std::string_view game) {
  for (size_t k = 0; k < kReachGameCount && k < row.reach.size(); ++k)
    if (kReachGames[k] == game) return row.reach[k];
  return '?';
}

}  // namespace ge::classic
