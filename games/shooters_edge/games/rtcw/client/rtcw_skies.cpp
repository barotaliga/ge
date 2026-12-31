// The skies Return to Castle Wolfenstein's maps stand under in the modern look (rtcw_skies.hpp).
//
// ge:summary The table of the skies Return to Castle Wolfenstein's maps stand under
// ge:keywords rtcw rtcw-skies rtcw_sky_rows sky-row map-sky mood per-sky painted-sky wartime
// ge:skill bsp shooter
// ge:test tests/rtcw_looks_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_skies.hpp"

namespace shooters_edge::client {

namespace {

using ge::bsp::SkyRow;

constexpr SkyRow kRows[] = {
    // Night, torn cloud and a moon.
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/sky_baseout_night"},
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/sky_dam_night"},
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/sky_dam_night_skybox"},
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/sky_village2_night"},
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/sky_chateau_night2"},
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/sky_baseout"},
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/sky_baseout2"},
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/km_beachsky"},
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/sky_boss1_night"},
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/sky_boss1_skybox"},
    {.map = {}, .mood = "moonlit-cloud", .sky = "skies/sky_boss1_b25"},
    // Night, a silver lid.
    {.map = {}, .mood = "silver-night", .sky = "skies/sky_castle_night"},
    {.map = {}, .mood = "silver-night", .sky = "skies/sky_castle_night_skybox"},
    {.map = {}, .mood = "silver-night", .sky = "skies/sky_end_night"},
    {.map = {}, .mood = "silver-night", .sky = "skies/sky_dark"},
    // Grey night, seen over roofs and out of a yard.
    {.map = {}, .mood = "slate", .sky = "skies/nerve_castlesky"},
    // Shut in: seen from a shaft, or behind thick fog.
    {.map = {}, .mood = "pitch", .sky = "skies/sky_boss2_2"},
    {.map = {}, .mood = "pitch", .sky = "skies/sky_dig"},
    {.map = {}, .mood = "pitch", .sky = "skies/sky_newcrypt"},
    {.map = {}, .mood = "pitch", .sky = "skies/sky_swf"},
    {.map = {}, .mood = "pitch", .sky = "skies/sky_xlabs"},
    // A grey winter's day.
    {.map = {}, .mood = "overcast", .sky = "skies/sky_escape1"},
    {.map = {}, .mood = "overcast", .sky = "skies/sky_escape2"},
    {.map = {}, .mood = "overcast", .sky = "skies/town_skydak"},
    {.map = {}, .mood = "overcast", .sky = "skies/town_sky"},
    {.map = {}, .mood = "overcast", .sky = "skies/sky_norway"},
    {.map = {}, .mood = "overcast", .sky = "skies/sky_tram"},
    // Blue, with cloud.
    {.map = {}, .mood = "summer-day", .sky = "skies/sky_forest"},
    {.map = {}, .mood = "summer-day", .sky = "skies/sky_osa"},
    // Grey cloud with the day's last glow low down, between the hills where the game has it.
    {.map = {}, .mood = "last-light", .sky = "skies/mx_assaultsky", .light_yaw = 278},
    // Orange dusk.
    {.map = {}, .mood = "burning-dusk", .sky = "skies/sky_fac"},
    {.map = {}, .mood = "burning-dusk", .sky = "skies/sky_trainyard"},
    {.map = {}, .mood = "burning-dusk", .sky = "skies/sky_wreck"},
};

}  // namespace

std::span<const SkyRow> rtcw_sky_rows() { return kRows; }

}  // namespace shooters_edge::client
