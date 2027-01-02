// Quake III Arena's maps in the order the hub's Play page shows them (q3's row,
// `NetModule::popular_maps` and `built_in_maps`): the ones played most, put in order by hand, then
// the ones that came with the game, its deathmatch maps before any other since the page plays a
// match. Names as the files have them, lower case. A hub passes over those it lacks, so a map may
// be named before any hub has it. Its page shows them once a match of the game can be played there
// (`ModuleListen::options`).
//
// ge:summary Quake III Arena's popular maps and its built-in maps, in the hub's order
// ge:keywords q3 hub play-page popular-maps built-in-maps map-order
// ge:skill net shooter
// ge:test tests/shooters_edge_hub_plays_test.cpp
#pragma once

namespace shooters_edge::q3 {

inline constexpr const char* kPopularMaps[] = {
    "q3dm17",       "q3dm6",     "q3tourney4", "q3tourney2",     "q3dm13",
    "ztn3tourney1", "pro-q3dm6", "pro-q3dm13", "pro-q3tourney2", "pro-q3tourney4"};

inline constexpr const char* kBuiltInMaps[] = {
    "q3dm0",      "q3dm1",      "q3dm2",      "q3dm3",      "q3dm4",      "q3dm5",
    "q3dm6",      "q3dm7",      "q3dm8",      "q3dm9",      "q3dm10",     "q3dm11",
    "q3dm12",     "q3dm13",     "q3dm14",     "q3dm15",     "q3dm16",     "q3dm17",
    "q3dm18",     "q3dm19",     "q3tourney1", "q3tourney2", "q3tourney3", "q3tourney4",
    "q3tourney5", "q3tourney6", "q3ctf1",     "q3ctf2",     "q3ctf3",     "q3ctf4"};

}  // namespace shooters_edge::q3
