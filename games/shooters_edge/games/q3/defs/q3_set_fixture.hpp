// A SMALL QUAKE III SET AS FILES, for tests and for labs that run with no install: the map
// `halls` (the bsp plugin's sample halls written as a 46 map), the three pictures its walls
// name, one script with two materials (a ceiling that adds a pulsing glow over its lightmap, and
// a floor that is a mirror with a portal surface entity standing at it), the fixture figure and
// a few of the game's things (q3_figure_fixture.hpp).
//
//   auto files = content::q3_set_fixture(error);
//   content::add_archive(path, "pak0.pk3", vfs::write_stored_zip(files), error);
//
// So one small set shows a map's plain faces, a stage that adds light, a view through a mirror,
// a figure, and items, weapons and a rocket to stand in it.
//
// ge:summary A small Quake III set (map, pictures, a script, a figure) as files, for tests and labs
// ge:keywords q3 fixture q3_set_fixture halls mirror portal glow script pictures test lab smoke
// ge:skill classic bsp
// ge:test tests/shooters_edge_q3_set_fixture_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace ge::classic::content {

// The map's name in the set.
inline constexpr const char* kFixtureMap = "halls";

// The set's files, each its path and bytes; empty with the reason in `error` when the map did
// not write.
std::vector<std::pair<std::string, std::vector<uint8_t>>> q3_set_fixture(std::string& error);

}  // namespace ge::classic::content
