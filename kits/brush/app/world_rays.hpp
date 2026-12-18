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

#include <array>
#include <span>
#include <vector>

#include "bake/trace.hpp"
#include "brush/app/casters.hpp"
#include "brush/map.hpp"
#include "render/trace.hpp"

namespace ge::brush::app {

// The world model's drawn faces (not sky, not liquid, none that lets light through: `Texture::
// clear`) as triangles in the engine's frame, metres:
// `positions` three floats a corner, `indices` three a triangle, each wound so its normal (the
// first edge across the second) is its face's, the side the face is seen from; `textures`, when
// given, each triangle's Map::textures entry.
void world_triangles(const Map& map, std::vector<float>& positions, std::vector<uint32_t>& indices,
                     std::vector<uint32_t>* textures = nullptr);

// The rays' world for `map` (world_triangles, built as render::build_trace builds it), each
// triangle's texture in the spare fourth float of its first corner (the GPU's walk reads none).
render::TracePack world_trace(const Map& map);
// Each of the pack's triangles' texture, in the pack's order (world_trace wrote them).
std::vector<uint32_t> world_textures(const render::TracePack& pack);

// A capsule a box that casts (not a lamp, render::kTraceBodies at most, the first ones kept):
// along the box's longest side, as thick as the box's thinner sides, so a standing figure is a
// tall pill and a body on the floor a long one.
std::vector<render::TraceBody> caster_bodies(std::span<const CasterBox> boxes);

// `boxes`' capsules written as the world's pass reads them (bsp_draw.hpp's GpuBsp::ray_bodies:
// two rows a capsule, the radius in the first's w), kRayBodies at most, the boxes nearest `eye`
// (engine metres; null: the first ones); how many.
int ray_bodies(std::span<const CasterBox> boxes, const double eye[3], float (*rows)[4]);

// The same tree on the CPU (render::TracePack's nodes and corners back as a bake::Bvh), for the
// rays a frame sends from the moving lights (bounce_points).
bake::Bvh world_bvh(const render::TracePack& pack);

struct DynamicLight;

// R_RAYTRACE 3, THE MOVING LIGHTS' BOUNCE (instant radiosity): the brightest moving lights (two at
// most) each send their share of kBouncePoints rays out over the sphere through `world`, and where
// one strikes a wall within the light's reach, that spot becomes a small light of its own: the
// light it took there (the modern look's falloff, bsp.wgsl's modern_dynamic_light, times
// `strength`), given back off the wall by the wall's own colour over the patch of wall the ray
// stands for. `albedo` is each of `world`'s triangles' colour in linear light (its texture's mean,
// the rebake's albedo: a red wall bounces red, dark stone little), in its order; a triangle past
// it gives back 0.35. A fireball's glow so spills round the door it comes through and lights the
// corridor beyond. Written as the world's pass reads them (GpuBsp::bounce: three rows a point: the
// spot a hair off its wall, its share in w; the wall's normal toward the light; the light); how
// many.
int bounce_points(const bake::Bvh& world, std::span<const DynamicLight> lights, double strength,
                  float (*rows)[4], std::span<const std::array<float, 3>> albedo = {});

}  // namespace ge::brush::app
