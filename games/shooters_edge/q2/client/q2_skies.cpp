// The skies Quake II's maps stand under in the modern look (q2_skies.hpp).
//
// ge:summary The table of the skies Quake II's maps stand under
// ge:keywords q2 q2-skies q2_sky_rows sky-row map-sky mood per-map per-sky painted-sky
// ge:skill brush shooter
// ge:test tests/brush_sky_moods_test.cpp
#include "shooters_edge/q2/client/q2_skies.hpp"

namespace shooters_edge::client {

namespace {

using ge::brush::SkyRow;

constexpr SkyRow kRows[] = {
    // The red sky, a skyline for each unit.
    {.map = {}, .mood = "blaze", .sky = "unit1_"},
    {.map = {}, .mood = "blaze", .sky = "unit2_"},
    {.map = {}, .mood = "blaze-walls", .sky = "unit3_"},
    {.map = {}, .mood = "blaze-cliffs", .sky = "unit4_"},
    {.map = {}, .mood = "blaze-stacks", .sky = "unit5_"},
    {.map = {}, .mood = "blaze-towers", .sky = "unit6_"},
    {.map = {}, .mood = "blaze-towers", .sky = "unit7_"},
    {.map = {}, .mood = "blaze-city", .sky = "unit8_"},
    {.map = {}, .mood = "blaze-city", .sky = "unit9_"},
    // Space.
    {.map = {}, .mood = "asteroids", .sky = "space"},
    {.map = {}, .mood = "asteroids", .sky = "space1"},
    // The Reckoning.
    {.map = {}, .mood = "embers", .sky = "x1u1"},
    {.map = {}, .mood = "embers", .sky = "x1u2"},
    {.map = {}, .mood = "embers", .sky = "x1u3"},
    {.map = {}, .mood = "embers", .sky = "x1u4"},
    {.map = {}, .mood = "cinders", .sky = "x1u5"},
    {.map = {}, .mood = "airless", .sky = "moon"},
    {.map = {}, .mood = "wisps", .sky = "ship"},
    // Ground Zero.
    {.map = {}, .mood = "maw", .sky = "rogue1"},
    {.map = {}, .mood = "maw", .sky = "rogue2"},
};

}  // namespace

std::span<const ge::brush::SkyRow> q2_sky_rows() { return kRows; }

}  // namespace shooters_edge::client
