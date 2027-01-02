// FIXTURES FOR THE KIT'S READERS: lumps written from the same views the readers fill, and one
// small map of two rooms to start a test from. Tests and labs use them where no archive is open;
// a game never writes a lump.
//
// ge:summary Writes map, picture, wall picture and sound lumps for tests, and a two-room map
// ge:keywords fixture write lump sample-map two-rooms write_map write_picture write_textures
// ge:keywords write_sound write_patch_names map_lumps test-data
// ge:skill gen1
// ge:test tests/gen1_map_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "gen1/map.hpp"
#include "gen1/picture.hpp"
#include "gen1/read_map.hpp"
#include "gen1/texture.hpp"

namespace ge::gen1 {

using LumpBytes = std::vector<uint8_t>;
using MapFixture = std::array<LumpBytes, kMapLumps>;

// Two rooms side by side, 256 units deep: the west one 256 wide with its floor at 0, the east one
// 128 wide and a step of 16 up, joined by line 6 (corners 1 and 2, from south to north). One
// branch along that line, two leaves, a start in the west and a thing in the east; neither room's
// bit is set in the sight table but "the east never sees itself", so both answers are there.
Map sample_map();
// Ten lumps that read back into `map`. Places are cut to whole units.
MapFixture write_map(const Map& map);
MapLumps map_lumps(const MapFixture& fixture);

LumpBytes write_picture(const Pixels& pixels, int left, int top);
LumpBytes write_patch_names(std::span<const std::string> names);
LumpBytes write_textures(std::span<const Texture> textures);
LumpBytes write_sound(int rate, std::span<const uint8_t> samples);

}  // namespace ge::gen1
