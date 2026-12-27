// WHICH DOORS STAND WHICH WAY FROM A LAMP (render/relight.hpp's RelightDoor): each lamp has a
// square of ways (render/relight_ways.hpp), and each cell of it names the doors that a way out of
// the lamp through that cell can meet, the nearest first, a byte each. A lit pixel looks its own
// cell up and is tested against those alone: none, nearly everywhere, however many doors a map has.
//
// Doors stand still for most of a match, and so do the lamps: a lamp's square is worked out again
// only when a door in its reach comes, goes or moves. A door keeps its number for as long as it
// stands where it is, whatever order the frame's doors are handed over in.
//
// ge:summary The doors each way from a lamp, a byte each on its square of ways, kept while they rest
// ge:keywords relight door shadow direction-map cell stage_door_ways RelightDoorWays per-pixel-cost
// ge:skill render
// ge:test tests/render_relight_door_ways_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "bake/scene.hpp"
#include "render/relight_ways.hpp"

namespace ge::render {

struct RelightDoor;  // render/relight.hpp

inline constexpr uint32_t kRelightDoors = 255;    // doors that stop light, a frame
inline constexpr uint32_t kRelightDoorsAWay = 8;  // relight.wgsl's relight_figures
inline constexpr uint32_t kRelightDoorWords = kRelightWays * kRelightDoorsAWay / 4;  // a lamp's

struct RelightDoorWays {
  struct Box {
    float low[3], high[3];
    bool here = false;
  };
  std::vector<Box> doors;       // by number, kRelightDoors of them
  std::vector<uint32_t> cells;  // kRelightDoorWords a lamp: a byte is a door's number + 1, 0 none
  std::vector<uint8_t> shaded;  // a lamp each: whether any door is in its reach
  std::vector<std::pair<uint32_t, uint32_t>>
      fresh;  // the lamps worked out this frame: first, count
};

// A new world's `lamps`: the still ones, then the guests' places. No door yet.
void reset_door_ways(RelightDoorWays& w, size_t lamps);
// The frame's doors before the frame's lamps; past kRelightDoors the farthest from `eye` go without
// (no eye: the last). `lamps` by their places, null where none shines; those from `moving` on are
// worked out every frame. A door that holds the lamp stops nothing of it, or a lamp set in a
// lift's cage would be out.
void stage_door_ways(RelightDoorWays& w, std::span<const bake::Light* const> lamps, size_t moving,
                     std::span<const RelightDoor> doors, const float* eye);

}  // namespace ge::render
