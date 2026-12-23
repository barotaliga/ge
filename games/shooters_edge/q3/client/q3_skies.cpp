// The skies Quake III Arena's maps stand under in the modern look (q3_skies.hpp).
//
// ge:summary The table of the skies Quake III Arena's maps stand under
// ge:keywords q3 q3-skies q3_sky_rows sky-row map-sky mood per-map
// ge:skill brush shooter
// ge:test tests/brush_sky_moods_test.cpp
#include "shooters_edge/q3/client/q3_skies.hpp"

namespace shooters_edge::client {

namespace {

using ge::brush::SkyRow;

constexpr SkyRow kRows[] = {
    // Red skies in the original.
    {"q3dm1", "burning"},
    {"q3dm3", "ember-night"},
    {"q3dm13", "ember-night"},
    {"q3dm15", "burning"},
    {"q3tourney3", "burning"},
    {"pro-q3dm13", "ember-night"},
    // Dim cloud.
    {"q3dm0", "dusk"},
    {"q3dm2", "moonlit"},
    {"q3dm5", "storm"},
    {"q3dm6", "sunset"},
    {"pro-q3dm6", "sunset"},
    {"q3dm9", "storm"},
    {"q3dm11", "moonlit"},
    {"q3dm12", "dusk"},
    {"q3ctf1", "sunset"},
    {"q3ctf2", "storm"},
    {"q3ctf3", "moonlit"},
    // Poisoned gold.
    {"q3dm4", "sunset"},
    {"q3dm7", "amber"},
    {"q3dm14", "amber"},
    {"q3tourney2", "amber"},
    {"pro-q3tourney2", "amber"},
    {"q3tourney5", "amber"},
    // Bright broken cloud, and stars.
    {"q3dm8", "storm"},
    {"q3tourney4", "violet-day"},
    {"pro-q3tourney4", "violet-day"},
    {"q3tourney1", "milky-way"},
    {"q3dm10", "moonlit"},
    // The arenas in the void.
    {"q3dm16", "space"},
    {"q3dm17", "space"},
    {"q3dm18", "space"},
    {"q3dm19", "space"},
    {"q3ctf4", "space"},
    {"q3tourney6", "space"},
    {"q3tourney6_ctf", "space"},
    // Team Arena.
    {"mpterra1", "sunset"},
    {"mpterra2", "storm"},
    {"mpterra3", "dusk"},
    {"mpq3ctf1", "sunset"},
    {"mpq3ctf2", "storm"},
    {"mpq3ctf3", "moonlit"},
    {"mpq3ctf4", "space"},
    {"mpq3tourney6", "space"},
    {"mpteam1", "overcast"},
    {"mpteam2", "ember"},
    {"mpteam3", "storm"},
    {"mpteam4", "space"},
    {"mpteam5", "dusk"},
    {"mpteam6", "ember-night"},
    {"mpteam7", "space"},
    {"mpteam8", "blue-hour"},
    {"mptourney1", "moonlit"},
    {"mptourney2", "ember"},
    {"mptourney3", "space"},
    {"mptourney4", "storm"},
};

}  // namespace

std::span<const ge::brush::SkyRow> q3_sky_rows() { return kRows; }

}  // namespace shooters_edge::client
