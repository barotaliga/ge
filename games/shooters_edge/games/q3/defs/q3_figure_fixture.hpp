// A SMALL QUAKE III FIGURE AS FILES, for tests and for labs that run with no install: three
// boxes (legs, torso, head) joined by their tags, a skin file each, an animation table of
// two-frame clips, the pictures the skins name and the head's icon, under
// `models/players/<model>/` as the game lays a figure out (q3_figure_files.hpp opens it).
//
//   auto files = content::q3_figure_fixture("sarge");
//   content::add_archive(path, "pak0.pk3", vfs::write_stored_zip(files), error);
//
// The legs bob a unit on every second frame and lift the torso's tag with them, so a pose
// between two frames can be told from either; the torso's weapon tag is at its right side.
//
// ge:summary A small Quake III figure written as the files a game holds, for tests and labs
// ge:keywords q3 q3-figure fixture q3_figure_fixture player-model skin-file animation-config test
// ge:skill classic morph
// ge:test tests/shooters_edge_q3_figure_files_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ge::classic::content {

// How many frames the fixture's parts hold, and how many each clip plays.
inline constexpr int kFixtureLegsFrames = 36, kFixtureTorsoFrames = 26, kFixtureClipFrames = 2;

// The figure's files, each its path and bytes. `coarser`: legs with one coarser level too.
std::vector<std::pair<std::string, std::vector<uint8_t>>> q3_figure_fixture(
    std::string_view model = "sarge", bool coarser = false);

// A few of the game's things as files, a box each with a picture of its own: an armour, a health
// with its sphere, a power-up with its ring, a weapon with a barrel and a flash on its tags,
// another with a flash alone, a third bare, a rocket, a grenade, and what the effects are drawn
// with (a bullet's flash, the ring, a bolt's crackle, the teleport's flash).
std::vector<std::pair<std::string, std::vector<uint8_t>>> q3_things_fixture();
// The fixture's animation table as text.
std::string q3_table_fixture();

}  // namespace ge::classic::content
