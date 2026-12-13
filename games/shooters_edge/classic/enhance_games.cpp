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
    {"r_glow", "WWUU", "q2: q3: no glowing texel on the lab's spot, not checked yet"},
    {"scr_upscale", "WWWP",
     "q3: its HUD and menus draw their own pictures, only some from the cache"},
    {"r_rebake", "WWWW", ""},
    {"r_flicker", "WWUU",
     "q2: its light styles not checked yet; q3: its own lights not checked yet"},
    {"r_shadows_live", "WWUU", "q2: q3: not checked yet (q3: M107b)"},
    {"r_ao", "WWWW", ""},
    {"r_decals", "WWUM", "q2: not checked yet; q3: its own marks, the switch not read (M107f)"},
    {"r_water", "WWUM", "q2: not checked yet; q3: its liquids are shader stages (M107f)"},
    {"r_lava", "WWUM", "q2: not checked yet; q3: its liquids are shader stages (M107f)"},
    {"r_slime", "WWUM", "q2: not checked yet; q3: its liquids are shader stages (M107f)"},
    {"r_heathaze", "WWUM", "q2: not checked yet; q3: its liquids are shader stages (M107f)"},
    {"r_fumes", "WWUM", "q2: not checked yet; q3: its liquids are shader stages (M107f)"},
    {"r_wade", "WWUM", "q2: not checked yet; q3: its liquids are shader stages (M107f)"},
    {"r_teleports", "WWUM", "q2: not checked yet; q3: its portals are its own (M107f)"},
    {"r_skies", "WWUW", "q2: not checked yet"},
    {"r_flames", "WWUM", "q2: not checked yet; q3: its flames are shader stages (M107f)"},
    {"r_bonfires", "WWUM", "q2: not checked yet; q3: its flames are shader stages (M107f)"},
    {"r_muzzleflash_smoke", "WWUM", "q2: not checked yet; q3: no effects of ours (M107f)"},
    {"r_explosions", "WWUM",
     "q2: read by its own effects, not checked yet; q3: no effects of ours (M107f)"},
    {"r_trails", "WWUM", "q2: not checked yet; q3: no effects of ours (M107f)"},
    {"r_hits", "WWUM",
     "q2: read by its own effects, not checked yet; q3: no effects of ours (M107f)"},
    {"r_blood", "WWUP",
     "q2: not checked yet; q3: its wounds read it, its blood effects are its own"},
    {"v_ragdoll", "WWWW", ""},
    {"r_shells", "WWUM", "q2: not checked yet; q3: no effects of ours (M107f)"},
    {"r_flares", "WWUM", "q2: not checked yet; q3: its flares are its own (M107f)"},
    {"r_bubbles", "WWUM",
     "q2: read by its own effects, not checked yet; q3: no effects of ours (M107f)"},
    {"r_beams", "WWUM",
     "q2: read by its own effects, not checked yet; q3: no effects of ours (M107f)"},
    {"r_warps", "WWUM", "q2: not checked yet; q3: no effects of ours (M107f)"},
    {"r_respawns", "WWUM", "q2: not checked yet; q3: no effects of ours (M107f)"},
    {"r_missiles", "WNUN",
     "qw: no monsters; q2: read by its own monsters' effects, not checked yet; q3: no monsters"},
    {"r_burning", "WWUM", "q2: not checked yet; q3: no effects of ours (M107f)"},
    {"r_fog", "WWUP", "q2: not checked yet; q3: its fog volumes are its own (M107f)"},
    {"r_clouds", "WWUU", "q2: q3: not checked yet"},
    {"r_wind", "WWUU", "q2: q3: not checked yet"},
    {"r_reflections", "WWUU", "q2: q3: not checked yet (q3: M107e)"},
    {"r_bloom", "WWUU", "q2: q3: not checked yet"},
    {"r_models_upscale", "WWUM",
     "q2: not checked yet; q3: its models are md3s, not enhanced (M107f)"},
    {"r_models_smooth", "WWUP",
     "q2: not checked yet; q3: read, md3s not smoothed as Quake's (M107f)"},
    {"r_models_rounded", "WWUM", "q2: not checked yet; q3: md3s not rounded (M107f)"},
    {"r_viewmodel_light", "WWUW", "q2: not checked yet"},
    {"s_upscale", "WWUU", "q2: q3: not checked yet (q3: M107f)"},
    {"s_acoustics", "WWUU", "q2: q3: not checked yet (q3: M107f)"},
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
