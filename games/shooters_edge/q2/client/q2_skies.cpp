// The skies Quake II's maps stand under in the modern look (q2_skies.hpp).
//
// ge:summary The table of the skies Quake II's maps stand under
// ge:keywords q2 q2-skies q2_sky_rows sky-row map-sky mood per-map
// ge:skill brush shooter
// ge:test tests/brush_sky_moods_test.cpp
#include "shooters_edge/q2/client/q2_skies.hpp"

namespace shooters_edge::client {

namespace {

using ge::brush::SkyRow;

constexpr SkyRow kRows[] = {
    // Stroggos burns in the original: its sun goes down over the landing and the city is taken at
    // night.
    {"mintro", "burning"},
    {"base1", "burning"},
    {"base2", "burning"},
    {"base3", "furnace"},
    {"bunk1", "sunset"},
    {"ware1", "burning"},
    {"ware2", "ember-night"},
    {"jail1", "ember-night"},
    {"jail2", "ash"},
    {"jail3", "ember-night"},
    {"jail4", "ember"},
    {"jail5", "ash"},
    {"security", "ember-night"},
    {"mine1", "burning"},
    {"mine2", "furnace"},
    {"mine3", "burning"},
    {"mine4", "ember"},
    {"fact1", "amber"},
    {"fact2", "amber"},
    {"fact3", "toxic"},
    {"power1", "toxic"},
    {"power2", "amber"},
    {"cool1", "amber"},
    {"waste1", "toxic"},
    {"waste2", "amber"},
    {"waste3", "toxic"},
    {"biggun", "furnace"},
    {"hangar1", "dusk"},
    {"hangar2", "dusk"},
    {"lab", "dusk"},
    {"command", "ember-night"},
    {"strike", "burning"},
    {"city1", "burning"},
    {"city2", "ember-night"},
    {"city3", "sunset"},
    {"boss1", "furnace"},
    {"boss2", "space"},
    {"space", "space"},
    // The deathmatch maps.
    {"q2dm1", "sunset"},
    {"q2dm2", "burning"},
    {"q2dm3", "amber"},
    {"q2dm4", "ember-night"},
    {"q2dm5", "ash"},
    {"q2dm6", "dusk"},
    {"q2dm7", "ember-night"},
    {"q2dm8", "furnace"},
    {"q2ctf1", "sunset"},
    {"q2ctf2", "burning"},
    {"q2ctf3", "ember-night"},
    {"q2ctf4", "ash"},
    {"q2ctf5", "space"},
    // The Reckoning.
    {"xswamp", "toxic"},
    {"xsewer1", "toxic"},
    {"xsewer2", "toxic"},
    {"xcompnd1", "burning"},
    {"xcompnd2", "ember-night"},
    {"xreactor", "furnace"},
    {"xware", "ember"},
    {"xintell", "ember-night"},
    {"industry", "amber"},
    {"outbase", "sunset"},
    {"refinery", "furnace"},
    {"w_treat", "toxic"},
    {"badlands", "burning"},
    {"xhangar1", "dusk"},
    {"xhangar2", "dusk"},
    {"xship", "space"},
    {"xmoon1", "space", "rime"},
    {"xmoon2", "space", "rime"},
    {"xdm1", "burning"},
    {"xdm2", "sunset"},
    {"xdm3", "toxic"},
    {"xdm4", "toxic"},
    {"xdm5", "ember-night"},
    {"xdm6", "ash"},
    {"xdm7", "dusk"},
    // Ground Zero.
    {"rmine1", "burning"},
    {"rmine2", "ember"},
    {"rlava1", "furnace"},
    {"rlava2", "furnace"},
    {"rware1", "burning"},
    {"rware2", "amber"},
    {"rbase1", "sunset"},
    {"rbase2", "ember-night"},
    {"rhangar1", "dusk"},
    {"rhangar2", "ember"},
    {"rsewer1", "toxic"},
    {"rsewer2", "toxic"},
    {"rammo1", "burning"},
    {"rammo2", "ember-night"},
    {"rboss", "furnace"},
    {"runit2", "burning"},
    {"runit3", "amber"},
    {"runit4", "ember-night"},
    {"rdm1", "burning"},
    {"rdm2", "sunset"},
    {"rdm3", "ember-night"},
    {"rdm4", "space"},
    {"rdm5", "amber"},
    {"rdm6", "ash"},
    {"rdm7", "toxic"},
    {"rdm8", "burning"},
    {"rdm9", "dusk"},
    {"rdm10", "furnace"},
    {"rdm11", "ember-night"},
    {"rdm12", "ember-night"},
    {"rdm13", "amber"},
    {"rdm14", "sunset"},
};

}  // namespace

std::span<const ge::brush::SkyRow> q2_sky_rows() { return kRows; }

}  // namespace shooters_edge::client
