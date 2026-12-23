// The skies Quake III Arena's maps stand under in the modern look (q3_skies.hpp).
//
// ge:summary The table of the skies Quake III Arena's maps stand under
// ge:keywords q3 q3-skies q3_sky_rows sky-row map-sky mood per-map per-sky painted-sky
// ge:skill brush shooter
// ge:test tests/brush_sky_moods_test.cpp
#include "shooters_edge/q3/client/q3_skies.hpp"

namespace shooters_edge::client {

namespace {

using ge::brush::SkyRow;

constexpr SkyRow kRows[] = {
    // Rust and teal fog.
    {.map = {}, .mood = "murk", .sky = "skies/q3dm0"},
    {.map = {}, .mood = "murk", .sky = "skies/mkc_ctf1"},
    {.map = {}, .mood = "murk", .sky = "skies/pj_ctf2_sky"},
    {.map = {}, .mood = "murk", .sky = "skies/pj_dm9sky"},
    {.map = {}, .mood = "murk", .sky = "skies/pj_dm10sky"},
    {.map = {}, .mood = "murk", .sky = "skies/terrain1"},
    {.map = {}, .mood = "murk", .sky = "skies/tim_tourney2"},
    {.map = {}, .mood = "murk", .sky = "skies/toxicskytim_blue"},
    {.map = {}, .mood = "murk", .sky = "skies/toxicskytim_dm2"},
    {.map = {}, .mood = "murk", .sky = "skies/toxicskytim_dm5"},
    {.map = {}, .mood = "murk", .sky = "skies/toxicskytim_dm7"},
    {.map = {}, .mood = "murk", .sky = "skies/xtoxicsky_q3ctf3"},
    {.map = {}, .mood = "murk", .sky = "skies/xtoxicskytim_q3dm5"},
    // Smoky gold.
    {.map = {}, .mood = "smoky-gold", .sky = "skies/toxicskydim"},
    {.map = {}, .mood = "smoky-gold", .sky = "skies/toxicskytim_dm8"},
    {.map = {}, .mood = "smoky-gold", .sky = "skies/toxicskytim_dm9"},
    {.map = {}, .mood = "smoky-gold", .sky = "skies/xtoxicsky_dm9"},
    {.map = {}, .mood = "smoky-gold", .sky = "skies/xtoxicsky_tourney"},
    // Red smoke.
    {.map = {}, .mood = "blood", .sky = "skies/killsky"},
    {.map = {}, .mood = "blood", .sky = "skies/tim_dm14red"},
    {.map = {}, .mood = "blood", .sky = "skies/tim_dm3_red"},
    {.map = {}, .mood = "blood", .sky = "skies/tim_hell"},
    {.map = {}, .mood = "blood", .sky = "skies/tim_km2"},
    {.map = {}, .mood = "blood", .sky = "skies/tim_tourney1"},
    // Torn cloud over violet light.
    {.map = {}, .mood = "violet-storm", .sky = "skies/pj_arena4_sky"},
    {.map = {}, .mood = "violet-storm", .sky = "skies/pjbasesky_arena1_sky"},
    // Dark lids.
    {.map = {}, .mood = "pitch", .sky = "skies/xproto_sky2"},
    {.map = {}, .mood = "pitch", .sky = "skies/xproto_sky_tourney2"},
    // Black, and stars.
    {.map = {}, .mood = "void", .sky = "skies/blacksky"},
    {.map = {}, .mood = "void", .sky = "skies/xblacksky_dm7"},
    {.map = {}, .mood = "starfield", .sky = "skies/nightsky_xian_dm1"},
    {.map = {}, .mood = "moonlight", .sky = "skies/xmkc_ctf5sky"},
    // Team Arena's.
    {.map = {}, .mood = "brown-lid", .sky = "skies2/ctf6sky"},
    {.map = {}, .mood = "slate", .sky = "skies2/ctf6sky_ter"},
    {.map = {}, .mood = "orbit", .sky = "skies2/nebula2"},
    {.map = {}, .mood = "furnaces", .sky = "skies2/nebula3"},
    {.map = {}, .mood = "furnaces", .sky = "skies2/nebula3nolit"},
    {.map = {}, .mood = "furnaces", .sky = "skies2/x_nebula3"},
    // Two skies in one map: rocks under smoke.
    {"q3dm10", "asteroids"},
};

}  // namespace

std::span<const ge::brush::SkyRow> q3_sky_rows() { return kRows; }

}  // namespace shooters_edge::client
