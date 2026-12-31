// What flies through Return to Castle Wolfenstein's air, as the shared world meets it: a rocket, a
// grenade, a pack thrown to a friend or a piece of a broken body going by a torch bends its flame,
// and falls into a slime. The people are told as casters; these throw no shadow, so they are told
// apart (ThingsDrawn::touches). What lies still moves nothing.
//
//   rtcw_thing_touches(told, energy, radius, touches); each of the scene's models: shots and items
//   rtcw_piece_touches(piece, now_ms, touches);        each piece thrown
//
// ge:summary Wolfenstein's shots and thrown pieces as small bodies: flames bend, slimes splash
// ge:keywords rtcw rtcw_thing_touches rtcw_piece_touches touches rocket grenade gib flame bend
// ge:skill classic shooter
// ge:test tests/rtcw_touches_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "shooters_edge/client/figures/figure_box.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"

namespace shooters_edge::client {

// The radius, m, of a thing `size` large (map units, in its own axes): half its thickness, not its
// length (a rocket flies nose first).
double rtcw_touch_radius(std::array<float, 3> size);

// A thing of the map's own scenery is none. `energy`: another game's bolt of light worn over the
// shot, which has no body. `radius`: rtcw_touch_radius's, kept by its model.
void rtcw_thing_touches(const RtcwSceneModel& told, bool energy, double radius,
                        std::vector<FigureBox>& out);

// None once it is gone.
void rtcw_piece_touches(const RtcwHits::Piece& piece, int32_t now_ms, std::vector<FigureBox>& out);

}  // namespace shooters_edge::client
