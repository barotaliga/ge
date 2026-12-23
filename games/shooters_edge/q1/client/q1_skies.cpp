// The skies Quake's maps stand under in the modern look (q1_skies.hpp).
//
// ge:summary The table of the skies Quake's maps stand under
// ge:keywords q1 q1-skies q1_sky_rows sky-row map-sky mood per-map
// ge:skill brush shooter
// ge:test tests/brush_sky_moods_test.cpp
#include "shooters_edge/q1/client/q1_skies.hpp"

namespace shooters_edge::client {

namespace {

using ge::brush::SkyRow;

constexpr SkyRow kRows[] = {
    // Violet cloud in the original: a day's end over the bases, dusk and night over the realms.
    {"e1m1", "sunset"},
    {"e1m5", "moonlit"},
    {"e1m6", "violet-night"},
    {"e1m7", "furnace"},
    {"e2m1", "dusk"},
    {"e2m3", "violet-dusk"},
    {"e2m7", "milky-way"},
    {"e3m1", "gold"},
    {"e3m2", "violet-dusk"},
    {"e3m3", "dusk"},
    {"e3m4", "violet-night"},
    {"e3m5", "storm"},
    {"e3m6", "moonlit"},
    {"e3m7", "furnace"},
    {"e4m1", "violet-day"},
    {"e4m2", "sunset"},
    {"e4m3", "violet-dusk"},
    {"e4m7", "space"},
    {"e4m8", "violet-night"},
    {"dm2", "dusk"},
    {"dm3", "sunset"},
    {"dm4", "violet-night"},
    {"dm5", "moonlit"},
    {"dm6", "violet-dusk"},
    // Red smoke in the original: fire, embers and the weather that goes with them.
    {"start", "ember-night"},
    {"e1m2", "ember"},
    {"e1m3", "ember-night"},
    {"e1m4", "storm"},
    {"e2m2", "ember"},
    {"e2m4", "ash"},
    {"e2m5", "blue-hour"},
    {"e2m6", "ember-night"},
    {"e4m5", "ember-night"},
    // Scourge of Armagon.
    {"hip1m1", "sunset"},
    {"hip1m2", "toxic"},
    {"hip1m3", "storm"},
    {"hip1m4", "toxic"},
    {"hip1m5", "violet-dusk"},
    {"hip2m1", "dusk"},
    {"hip2m2", "ember"},
    {"hip2m4", "violet-night"},
    {"hip2m5", "ember-night"},
    {"hip2m6", "ember"},
    {"hip3m1", "moonlit"},
    {"hip3m2", "violet-dusk"},
    {"hip3m3", "storm"},
    {"hip3m4", "violet-night"},
    {"hipend", "furnace"},
    // Dissolution of Eternity.
    {"r1m1", "ember"},
    {"r1m2", "sunset"},
    {"r1m5", "ember-night"},
    {"r1m6", "ash"},
    {"r2m1", "ember-night"},
    {"r2m2", "furnace"},
    {"r2m3", "storm"},
    {"r2m4", "ember"},
    {"r2m5", "blue-hour"},
    {"r2m6", "moonlit"},
    {"r2m7", "ember-night"},
    {"ctf1", "sunset"},
};

}  // namespace

std::span<const ge::brush::SkyRow> q1_sky_rows() { return kRows; }

}  // namespace shooters_edge::client
