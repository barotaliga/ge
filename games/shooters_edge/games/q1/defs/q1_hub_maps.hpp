// Quake's maps in the order the hub's Play page shows them (q1's row, `NetModule::popular_maps` and
// `built_in_maps`): the ones played most, put in order by hand, then the ones that came with the
// game, its deathmatch maps before any other since the page plays a match. Names as the files have
// them, lower case. A hub passes over those it lacks, so a map may be named before any hub has it.
//
// ge:summary Quake's popular maps and its built-in maps, in the hub's order
// ge:keywords q1 hub play-page popular-maps built-in-maps map-order
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_plays_test.cpp
#pragma once

namespace shooters_edge::q1 {

inline constexpr const char* kPopularMaps[] = {
    "dm2",  "dm3",  "dm4",   "dm6",  "e1m2", "ztndm3", "aerowalk", "bravado", "schloss",
    "cmt4", "cmt3", "cmt1b", "e2m2", "e3m7", "skull",  "povdmm4",  "end"};

inline constexpr const char* kBuiltInMaps[] = {
    "dm1",  "dm2",  "dm3",  "dm4",  "dm5",  "dm6",  "start", "e1m1", "e1m2", "e1m3",
    "e1m4", "e1m5", "e1m6", "e1m7", "e1m8", "e2m1", "e2m2",  "e2m3", "e2m4", "e2m5",
    "e2m6", "e2m7", "e3m1", "e3m2", "e3m3", "e3m4", "e3m5",  "e3m6", "e3m7", "e4m1",
    "e4m2", "e4m3", "e4m4", "e4m5", "e4m6", "e4m7", "e4m8",  "end"};

}  // namespace shooters_edge::q1
