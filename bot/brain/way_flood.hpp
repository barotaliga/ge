// The way through a pit that has been flooded (way_through.hpp): water a mover brought (base3's
// pool, filled by the button on its bed) is in none of the map's nodes, which were proved over a
// dry pit, so no route leaves it. He swims up to its top and climbs out on the nearest floor there.
//
// ge:summary Out of a pit a mover has flooded: up to the water's top and onto the floor beside it
// ge:keywords way_flood_out flood func_water rising-water pit pool climb-out float
// ge:skill shooterbots bots
// ge:test tests/bot_way_flood_test.cpp
#pragma once

#include "bot/brain/way_through.hpp"

namespace ge::shooterbots {

constexpr float kFloodUp = 48;      // a floor this far over his origin is climbed onto, units
constexpr float kFloodDown = 16;    // and one this far under it
constexpr float kFloodReach = 640;  // no farther off than this, units

// Whether he is afloat where the world's own contents are dry: a mover's water.
bool way_flooded(const BotView& s, int me);

// The nearest dry node level with a swimmer at `self` that he can reach in a straight line at its
// own height; -1 with none (still too deep, or walls all round).
int32_t way_flood_shore(const NavGraph& g, const BotView& s, int me, sh::Vec3f self);

// With nothing left to do where he is (the plan explores), the keys out of the flood: jump held to
// rise, and forward to the shore once he is level with one. True when it turned the keys.
bool way_flood_out(const WayThrough& w, const MapNav& nav, const BotView& s, int me,
                   sh::MoveCmd& cmd);

}  // namespace ge::shooterbots
