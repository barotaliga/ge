// Every classic-enhance switch against every classic game (enhance_games.hpp).
//
// ge:summary The table of every classic-enhance switch against every classic game
// ge:keywords classicenhance switches matrix every-game m107 game-reach
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_games_test.cpp
#include "shooters_edge/classic/enhance_games.hpp"

namespace ge::classic {

namespace {

// q1 qw q2 q3 rtcw. The world's cells as the ce-games lab measured them at the first start of dm2,
// q2dm1 and q3dm1 (each switch off against quality 10, in mean levels: textures 0.9 / 3.5 / 2.6,
// relief 0.8 / 3.5 / 2.6, parallax 0.8 / 2.6 / 2.5, rebake 1.0 / 2.4 / 0.4, AO 0.2 / 0.2 / 0.5);
// a switch whose thing is not at those spots (water, sky, flames) is checked by reading the game.
constexpr GameReach kReach[] = {
    {"r_textures_upscale", "WWWWW", ""},
    {"r_relief", "WWWWW", ""},
    {"r_parallax", "WWWWW", ""},
    {"r_glow", "WWWNN",
     "q2: glows over mine1's lava and its lamps in demo1; q3: its lamps glow by their own stages "
     "in every look, nothing to add; rtcw: its lamps glow by their own stages in every look"},
    {"scr_upscale", "WWWWW", ""},
    {"r_rebake", "WWWWW", ""},
    {"r_flicker", "WWWNN",
     "q2: its light styles glide between steps as Quake's (base1's flickering lamps); q3: no light "
     "styles, its torches' light is baked; rtcw: no light styles, its lamps' light is baked"},
    {"r_shadows_live", "WWWWW", ""},  // q2: its lamp panels cast (brush/lights.hpp)
    {"r_ao", "WWWWW", ""},
    {"r_decals", "WWWWW",
     "q3: scorches, holes, nail holes, the lightning's burn and the rail's, plasma's and BFG's "
     "melts shared; its gibs' stains stay with its own gibs"},
    {"r_water", "WWWWW", ""},
    {"r_lava", "WWWWN", "q2: mine1's lava; rtcw: no lava in its maps"},
    {"r_slime", "WWNWN", "q2: no slime in its maps; rtcw: no slime in its maps"},
    {"r_heathaze", "WWWWN",
     "q2: over mine1's lava; q3: over the lava its brushes hold; rtcw: no lava in its maps to stir "
     "the air"},
    {"r_fumes", "WWWWN",
     "q2: over mine1's lava; q3: over the lava its brushes hold; rtcw: no lava or slime in its "
     "maps"},
    {"r_wade", "WWWWN",
     "q2: mine1's lava; q3: the liquid read off its brushes; rtcw: no lava or slime in its maps"},
    {"r_teleports", "WWWWN", "q2: its misc_teleporter pads (base3); rtcw: no teleporter pads"},
    {"r_teleports_lit", "WWWWN", "q2: its pads (base3); rtcw: no teleporter pads"},
    {"r_teleports_view", "WWWWN",
     "q2: a column stands over each pad teleporter; q3: its doorways keep their own view; rtcw: no "
     "teleporter pads"},
    {"r_skies", "WWWWW",
     "each map's sky by its game's own table (q1_skies.cpp, q2_skies.cpp, q3_skies.cpp)"},
    {"r_flames", "WWNWW",
     "q2: no torch or brazier flames in its maps; q3: its torches' and braziers' flame faces burn "
     "as the shared fire; rtcw: its torches' and fires' flame faces, as Quake III Arena's"},
    {"r_bonfires", "WWNWW",
     "q2: no braziers in its maps; q3: a brazier's flame faces are a large flame; rtcw: its tall "
     "flame faces (chateau's hearth, village2's fires)"},
    {"r_muzzleflash_smoke", "WWWWW",
     "q2: its powder guns' fire and smoke at the held weapon's muzzle (the blaster, hyperblaster, "
     "railgun and BFG throw none); rtcw: the smoke; its flash stays its own"},
    {"r_explosions", "WWWWW", "q2: its blasts (demo1)"},
    {"r_trails", "WWWWW", ""},
    {"r_hits", "WWWWW", ""},
    {"r_blood", "WWWWW", ""},
    {"v_ragdoll", "WWWWW", ""},
    {"r_shells", "WWWWW", ""},
    {"r_flares", "WWNWW",
     "q2: no light sprites in its maps; q3: its maps' own flares (the compiler's billboards at its "
     "lights)"},
    {"r_bubbles", "WWWWW",
     "q2: its bullets' and pellets' trails through water, as its rules send them; q3: its shots' "
     "and missiles' bubbles under water, each sent as its line"},
    {"r_beams", "WWWWN",
     "q3: the lightning gun's bolt, sent as its line; rtcw: its own lightning is its branching "
     "bolt in every look; a borrowed lightning gun's bolt follows the switch"},
    {"r_warps", "WWWWN",
     "q2: its spawn rings (demo1); q3: the dust, the view's warp and its figures dissolving in; "
     "one leaving goes at once, its dust where it stood; rtcw: nobody warps in"},
    {"r_respawns", "WWWWN",
     "q1/qw: from our servers' word, else clocked from each pickup heard (a recording, a classic "
     "server); q2: its items' holograms (the se-q2-models lab); q3: clocked from each pickup seen "
     "by the game's own times (a map's wait or spread is not known to a client); rtcw: it shows "
     "nothing where an item will come back"},
    {"r_powerups", "WWWWN",
     "q1: a carrier is told by QuakeWorld's own bits; q2: by its powers' effect bits; q3: by the "
     "powers each player's entity names; rtcw: its players hide, and a look would give them away"},
    {"r_missiles", "WNWNN",
     "q2: its monsters' bolts (demo1); qw: no monsters; q3: no monsters; rtcw: none of its "
     "creatures throws a shared bolt"},
    {"r_burning", "WWWWN",
     "q2: its figures and gibs, read off its map's leaves as Quake's (mine1's lava); q3: its "
     "players smoke, catch fire and fume, and their skins char; rtcw: no lava in its maps; what "
     "its flamethrower lights is its own fire"},
    {"r_fog", "WWNWW",
     "q2: its maps set no fog; q3: over its figures, marks and sky too; its fog brushes stay with "
     "it off"},
    {"r_clouds", "WWWWW", "q3: with r_skies off its skies are its own materials, cloud and all"},
    {"r_wind", "WWWWW",
     "q2: smoke under its open sky (demo1); q3: its fires under an open sky sway, as Quake's "
     "(indoors sheltered)"},
    {"r_reflections", "WWWWW",
     "q2: over mine1's lava; q3: traced on its polished floors (r_raytrace 2); at r_raytrace 0 the "
     "probe's gloss is as faint as Quake's, its metal floors as rough in the cache"},
    {"r_bloom", "WWWWW", ""},
    {"r_models_upscale", "WWWWW",
     "q2: its figures' skins from the cache's models stage; q3: its figures', weapons' and items' "
     "pictures from the cache's skins"},
    {"r_models_smooth", "WWWNN",
     "q3: its models' pictures are always filtered and their frames drawn between, as the game "
     "drew them; rtcw: its models' pictures are always filtered and their frames drawn between"},
    {"r_viewmodel_light", "WWWWW",
     "q1/qw/q2: lit only by the lamps its grip sees (a wall shades it); q3: its light grid"},
    {"s_upscale", "WWWWW",
     "q2: its sounds from the cache's sound stage (demo1's top band twice as full); q3: its steps "
     "and borrowed voices by their files"},
    {"s_acoustics", "WWWWW", "q2: base1's rooms ring 1.5 to 2.8 s by their size"},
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
