// WHAT GOES THROUGH A DOORWAY. The field is worked out with every door open (bake::Scene::doors,
// the box each fills when it is shut), and remembers what of its light came through each: a link
// that crosses a door's box is sent not by the tile it meets but by a stand-in of it (field.hpp's
// `Through`), and a lamp whose light on a tile comes by a door is noted (`DoorLamp`). A door that
// shuts then takes away its own share of the light that goes round the room, and gives it back as
// it opens (render/relight_doors.hpp).
//
// A way that crosses two doors needs both open; past two the others are let be. What starts within
// a door's own box (the sill under it) stands on both sides at once and keeps its light.
//
// ge:summary Which ways of the light cross a shut door's box, and what that door holds back
// ge:keywords relight door closed-door doorway gate gate_between through stand-in light-leak bounce
// ge:keywords door-lamp shut-box
// ge:skill render
// ge:test tests/relight_doors_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "relight/field.hpp"
#include "relight/links.hpp"

namespace ge::relight {

// The doors the way from `a` to `b` crosses, two at the most (field.hpp's gate); kNoGate: none.
uint32_t gate_between(std::span<const bake::DoorBox> doors, const float a[3], const float b[3]);

// The corners' links laid into the field one corner after another, those through a door sent to
// their stand-ins; `ways` gets the way each comes from. The glows have their numbers.
void lay_links(const std::vector<std::vector<Found>>& links, Field& field,
               std::vector<std::array<float, 3>>& ways);

// The stand-ins' light as built: what the tile, the glow or the sky behind each sends.
void light_through(const bake::Scene& scene, std::span<const std::array<float, 3>> sent,
                   Field& field);

// The tiles' named lamps whose light comes by a door.
void find_door_lamps(const bake::Scene& scene, size_t workers, Field& field);

}  // namespace ge::relight
