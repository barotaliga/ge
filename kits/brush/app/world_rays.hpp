// THE WORLD AS RAYS SEE IT (r_raytrace, bsp_draw.hpp's BspDraw::trace): the map's own faces of its
// world model, in metres, as the tree of boxes the rays walk (render/trace.hpp), and each frame's
// moving casters as capsules round their boxes. The sky and the liquids are left out: a ray
// through either reaches the light; the brush models (doors, lifts) move, so they are left out too.
//
// ge:summary The map's faces and the figures' boxes made into r_raytrace's rays' world
// ge:keywords raytrace r_raytrace ray-traced-shadows world-trace trace-bodies capsule bvh
// ge:skill brush render
// ge:test tests/brush_world_rays_test.cpp
#pragma once

#include <span>
#include <vector>

#include "brush/app/casters.hpp"
#include "brush/map.hpp"
#include "render/trace.hpp"

namespace ge::brush::app {

// The world model's drawn faces (not sky, not liquid) as triangles in the engine's frame, metres:
// `positions` three floats a corner, `indices` three a triangle, each wound so its normal (the
// first edge across the second) is its face's, the side the face is seen from.
void world_triangles(const Map& map, std::vector<float>& positions, std::vector<uint32_t>& indices);

// The rays' world for `map` (world_triangles through render::build_trace).
render::TracePack world_trace(const Map& map);

// A capsule a box that casts (not a lamp, render::kTraceBodies at most, the first ones kept):
// along the box's longest side, as thick as the box's thinner sides, so a standing figure is a
// tall pill and a body on the floor a long one.
std::vector<render::TraceBody> caster_bodies(std::span<const CasterBox> boxes);

// `boxes`' capsules written as the world's pass reads them (bsp_draw.hpp's GpuBsp::ray_bodies:
// two rows a capsule, the radius in the first's w), kRayBodies at most; how many.
int ray_bodies(std::span<const CasterBox> boxes, float (*rows)[4]);

}  // namespace ge::brush::app
