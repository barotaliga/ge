// THE DOORS THAT HOLD THE BOUNCE BACK (render/relight.hpp's own). The field knows what of its light
// comes through each doorway (relight/doors.hpp). Here a frame's doors are laid over the boxes they
// shut: a doorway is as open as the share of its box that none of them fills. A change of it sets
// the live bounce going, so the light in the next room dies away as the door comes to, over the
// few frames any change of light takes; doors at rest cost the pass nothing.
//
// ge:summary How far each doorway stands open, and what that takes off the live bounce
// ge:keywords relight door doorway openness turn_relight_doors stage_relight_gates closed-door
// ge:keywords light-leak
// ge:skill render
// ge:test tests/render_relight_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "render/relight.hpp"

namespace ge::render {

// The part of `shut` that none of `doors` fills, 0..1.
float relight_open(const bake::DoorBox& shut, std::span<const RelightDoor> doors);

// A new field's doorways, all open, and `r.gates`. After `r.still`.
void set_relight_gates(gpu::Device& device, Relight& r, const relight::Field& field);
// The frame's doors laid over the doorways. True: one has moved.
bool turn_relight_doors(Relight& r, std::span<const RelightDoor> doors);
// Whether any doorway is not wide open.
bool relight_doors_shut(const Relight& r);
// The words behind the lamps' in `Relight::changes`, four floats each: what a lamp's light through
// a gate now is less than its change says, then how open each doorway is.
size_t relight_gate_rows(const Relight& r);
void stage_relight_gates(const Relight& r, std::vector<float>& changes);

}  // namespace ge::render
