// Quake II's maps in the order the hub's Play page shows them (q2's row, `NetModule::popular_maps`
// and `built_in_maps`): the ones played most, put in order by hand, then the ones that came with
// the game, its deathmatch maps before any other since the page plays a match. Names as the files
// have them, lower case. A hub passes over those it lacks, so a map may be named before any hub has
// it.
//
// ge:summary Quake II's popular maps and its built-in maps, in the hub's order
// ge:keywords q2 hub play-page popular-maps built-in-maps map-order
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_plays_test.cpp
#pragma once

namespace shooters_edge::q2 {

inline constexpr const char* kPopularMaps[] = {"q2dm1",   "q2dm8",  "q2dm3",   "q2dm2",  "q2dm6",
                                               "q2duel1", "q2rdm2", "ztn2dm3", "ztn2dm2"};

inline constexpr const char* kBuiltInMaps[] = {
    "q2dm1",  "q2dm2",  "q2dm3",  "q2dm4",  "q2dm5",    "q2dm6",   "q2dm7",  "q2dm8",
    "base1",  "base2",  "base3",  "train",  "bunk1",    "ware1",   "ware2",  "jail1",
    "jail2",  "jail3",  "jail4",  "jail5",  "security", "mintro",  "mine1",  "mine2",
    "mine3",  "mine4",  "fact1",  "fact2",  "fact3",    "power1",  "power2", "cool1",
    "waste1", "waste2", "waste3", "biggun", "hangar1",  "hangar2", "lab",    "command",
    "strike", "space",  "city1",  "city2",  "city3",    "boss1",   "boss2"};

}  // namespace shooters_edge::q2
