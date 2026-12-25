// THE LIVE MAP's PAWN: the little person that stands for a player whose game sends no model the
// map can draw (one whose look comes in parts its own scene puts together, or in a model family
// the map has no reader for). One plain figure in his side's colour, a weapon held out
// before him, so it reads at a glance who stands where and which way he looks. Units and axes are
// the games': z up, facing +x, the origin 24 over the feet, 56 tall.
//
// ge:summary The live map's plain little person in a side's colour, for a player with no model
// ge:keywords live-map pawn figure person side-colour team-colour no-model red blue axis allies
// ge:skill map-design
// ge:test tests/shooters_edge_live_map_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "overview/mesh_picture.hpp"

namespace shooters_edge::livemap {

// The sides' colours, 0xRRGGBB, the first two red's and blue's; a player's on no side.
inline constexpr std::array<uint32_t, 4> kSideColours = {0xe0493c, 0x4583ec, 0x58b957, 0xe5b93a};
inline constexpr uint32_t kNoSide = 0xf2c230;
// A side's colour by the name the recording's state gives it (`DemoState::teams`); `kNoSide` for a
// name that says no colour.
uint32_t side_colour(std::string_view team);

// The person, his clothes in `colour` (0xRRGGBB).
ge::overview::Mesh pawn_mesh(uint32_t colour);

}  // namespace shooters_edge::livemap
