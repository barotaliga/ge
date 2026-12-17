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
    {"r_glow", "WWUN",
     "q2: not checked yet; q3: its lamps glow by their own stages in every look, nothing to add"},
    {"scr_upscale", "WWWP",
     "q3: its HUD and menus draw their own pictures, only some from the cache"},
    {"r_rebake", "WWWW", ""},
    {"r_flicker", "WWUN",
     "q2: its light styles not checked yet; q3: no light styles, its torches' light is baked"},
    {"r_shadows_live", "WWWW", ""},  // q2: its lamp panels cast (brush/lights.hpp)
    {"r_ao", "WWWW", ""},
    {"r_decals", "WWUW",
     "q2: not checked yet; q3: scorches, holes, nail holes, the lightning's burn and the rail's, "
     "plasma's and BFG's melts shared; its gibs' stains stay with its own gibs"},
    {"r_water", "WWUW", "q2: not checked yet"},
    {"r_lava", "WWUW", "q2: not checked yet"},
    {"r_slime", "WWUW", "q2: not checked yet"},
    {"r_heathaze", "WWUW", "q2: not checked yet; q3: over the lava its brushes hold"},
    {"r_fumes", "WWUW", "q2: not checked yet; q3: over the lava its brushes hold"},
    {"r_wade", "WWUW", "q2: not checked yet; q3: the liquid read off its brushes"},
    {"r_teleports", "WWUW", "q2: not checked yet"},
    {"r_teleports_lit", "WWUW", "q2: not checked yet"},
    {"r_teleports_view", "WWWW",
     "q2: a column stands over each pad teleporter; q3: its doorways keep their own view"},
    {"r_skies", "WWUW", "q2: not checked yet"},
    {"r_flames", "WWUW",
     "q2: not checked yet; q3: its torches' and braziers' flame faces burn as the shared fire"},
    {"r_bonfires", "WWUW", "q2: not checked yet; q3: a brazier's flame faces are a large flame"},
    {"r_muzzleflash_smoke", "WWUW", "q2: not checked yet"},
    {"r_explosions", "WWUW", "q2: read by its own effects, not checked yet"},
    {"r_trails", "WWUW", "q2: not checked yet"},
    {"r_hits", "WWUW", "q2: read by its own effects, not checked yet"},
    {"r_blood", "WWUW", "q2: not checked yet"},
    {"v_ragdoll", "WWWW", ""},
    {"r_shells", "WWUW", "q2: not checked yet"},
    {"r_flares", "WWUW",
     "q2: not checked yet; q3: its maps' own flares (the compiler's billboards at its lights)"},
    {"r_bubbles", "WWUW",
     "q2: read by its own effects, not checked yet; q3: its shots' and missiles' bubbles under "
     "water, each sent as its line"},
    {"r_beams", "WWUW",
     "q2: read by its own effects, not checked yet; q3: the lightning gun's bolt, sent as its "
     "line"},
    {"r_warps", "WWUW",
     "q2: not checked yet; q3: the dust, the view's warp and its figures dissolving in; one "
     "leaving goes at once, its dust where it stood"},
    {"r_respawns", "WWUW",
     "q2: not checked yet; q3: clocked from each pickup seen by the game's own times (a map's "
     "wait or spread is not known to a client)"},
    {"r_missiles", "WNUN",
     "qw: no monsters; q2: read by its own monsters' effects, not checked yet; q3: no monsters"},
    {"r_burning", "WWUP",
     "q2: not checked yet; q3: its players smoke, catch fire and fume, their skins not charred "
     "(its figures are drawn by its own materials)"},
    {"r_fog", "WWUW",
     "q2: not checked yet; q3: over its figures, marks and sky too; its fog brushes are "
     "r_fog_areas's"},
    {"r_fog_areas", "WWUW", "q2: not checked yet; q3: its fog brushes, in place of its own fog"},
    {"r_clouds", "WWUN",
     "q2: not checked yet; q3: its skies are its own materials, with their own cloud layers"},
    {"r_wind", "WWUW",
     "q2: not checked yet; q3: its fires under an open sky sway, as Quake's (indoors sheltered)"},
    {"r_reflections", "WWUP",
     "q2: not checked yet; q3: traced on its polished floors (r_raytrace 2), no gloss for the "
     "probe at r_raytrace 0 on q3dm1 (M107e)"},
    {"r_bloom", "WWUW", "q2: not checked yet"},
    {"r_models_upscale", "WWUW",
     "q2: not checked yet; q3: its figures', weapons' and items' pictures from the cache's skins"},
    {"r_models_smooth", "WWUN",
     "q2: not checked yet; q3: its models' pictures are always filtered and their frames drawn "
     "between, as the game drew them"},
    {"r_viewmodel_light", "WWUW", "q2: not checked yet"},
    {"s_upscale", "WWUW", "q2: not checked yet; q3: its steps and borrowed voices by their files"},
    {"s_acoustics", "WWUW", "q2: not checked yet"},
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
