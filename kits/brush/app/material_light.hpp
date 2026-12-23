// THE LIGHTS THAT MOVE ON A 46 MAP'S CLASSIC PICTURE (quality 0): a rocket's glow, a shot's
// flash, a power-up's shine. The classic renderer lays each one over the surfaces it reaches as
// one more draw after their material's stages: a round blob of light looked down on from above,
// whatever way the surface faces.
//
// - **The blob** (`light_picture`): 16 x 16, white falling off with the square of the distance
//   from its middle, dark at its rim. A light's draw multiplies it by the light's colour and
//   adds the product of that and the frame to the frame (`additive`: adds it as it is), where
//   the surface's own depth stands. A light that `darkens` leaves of the frame what one less the
//   blob comes to: a pool of shadow on the level's surfaces, which no entity's own light feels.
// - **Where it falls** (material_scene.hpp's `fill_light_pass`, material.wgsl): across, a vertex's
// x and y from the
//   light over its radius; its strength by the vertex's height from the light: whole within
//   half the radius, falling to nothing at the radius, nothing past it. A wall lit from beside
//   it so shows the blob stretched down it. It is laid there `MovingLight::times` over: a storm's
//   light can bleach a wall and leave the body in it as it was.
// - **Which surfaces** (`walk_world_lights`): the lights go down the map's tree, each kept on
//   the side of a node's plane its radius reaches, front side first. A surface is claimed by
//   the first leaf of the view that marks it: it takes that leaf's lights, less those farther
//   from a flat face's plane than their radius or clear of a curved patch's box (a mesh keeps
//   all), and is `lit` when any is left, else `plain`. A surface of a later leaf nearer the
//   light is not asked again, so a light can miss a large face it stands beside.
// - **What a surface holds stays** (`LightMemory`): a claim by a leaf with no light changes
//   nothing, so the surface still holds what an earlier frame or view gave it. A run's `lit`
//   surfaces drawn together take every light any of them holds, and so do its `plain` ones:
//   a light held from before shows wherever its blob still reaches. Nothing wrong is drawn by
//   it (a blob lies only within its light's box); it is why a light that has stood a while
//   reaches surfaces a fresh one would miss.
// - **A brush model** (`mark_model_lights`): the lights whose radius reaches its box are held
//   by every surface of it; then each surface in the view is asked about the frame's FIRST
//   light alone, by that light's place in the map against the surface in the model's own
//   space: a door shows one light, the first, and only when some light is near it.
// - **Which materials** (`takes_moving_lights`): those that sort no later than opaque; one drawn
//   stage by stage is left out when its script says so (`surfaceparm nodlight`) or it is a sky,
//   one drawn by a single lit stage or by its lightmap and one picture is not asked.
//
// ge:summary The classic picture's moving lights on a 46 map: which surfaces each reaches, by
// ge:summary the tree and what is held from before; the blob picture; which materials take them
// ge:keywords material moving-light dynamic-light dlight rocket-glow muzzle-flash light-blob
// ge:keywords walk_world_lights mark_model_lights takes_moving_lights light_picture light-memory
// ge:keywords darkens light_blend shadow-pool light-strength times lightning
// ge:keywords quality-0 classic-picture q3 brush-model first-leaf
// ge:skill brush render
// ge:test tests/brush_material_light_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "brush/app/material_portal.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/material.hpp"

namespace ge::brush::app {

// One light a game lights for a frame.
struct MovingLight {
  float origin[3] = {};
  float radius = 0;  // map units; none at 0 or under
  float colour[3] = {1, 1, 1};
  bool additive = false;  // added to the frame as it is, not multiplied into what is there
  bool darkens = false;   // takes light away: what is there times one less the blob; no entity's
  // How many times over it is laid on the map's surfaces, one draw each; an entity's own light
  // counts it once whatever it is. One light of the frame's either way.
  uint8_t times = 1;
};
// How a light's draw is laid on the frame.
struct LightBlend {
  Factor src = Factor::dst_colour, dst = Factor::one;
};
LightBlend light_blend(const MovingLight& light);
// A frame takes the first this many.
inline constexpr size_t kMostMovingLights = 32;

// The blob every light is drawn through: one level, its edges clamped.
ScenePicture light_picture();

// Whether `m`'s surfaces take the lights' draws at all.
bool takes_moving_lights(const Material& m);

// What the walk needs of one of the map's surfaces, by the map's number for it: how its
// material culls, its box in its model's space, and for a flat face its plane (a unit normal
// and a point's dot with it on the plane).
struct LightSurface {
  Cull cull = Cull::front;
  SurfaceKind kind = SurfaceKind::mesh;
  float plane[4] = {};
  float lo[3] = {}, hi[3] = {};
};
// Every surface of `scene` (built from `map`); a surface the scene left out keeps the default.
std::vector<LightSurface> light_surfaces(const Map& map, const MaterialScene& scene);

// How a surface stood in a view's walk: not reached; reached but turned away or off the
// picture (it is not drawn, and holds what it held); in the view with no light given; in the
// view with lights given.
enum class LightTurn : uint8_t { unseen, culled, plain, lit };

// The lights each surface holds, a bit a light of the frame that gave them, kept from frame to
// frame and from view to view.
struct LightMemory {
  std::vector<uint32_t> held;  // by the map's surface number
  void forget() { held.clear(); }
};

// One view of a frame, for the walk.
struct LightView {
  const Map* map = nullptr;
  uint32_t leaf = 0;               // where the view sees the map from
  std::span<const uint8_t> areas;  // as `potentially_visible` takes them
  bool whole = false;              // every leaf is in the view
  float eye[3] = {};
  // The picture's four edges through the eye: a point is inside edge e when its dot with
  // edges[e], less edges[e][3], is over 0.
  float edges[4][4] = {};
};
// The edges of a picture seen from `eye` (its fields of view in degrees).
void view_edges(const SceneEye& eye, float fov_x, float fov_y, float out[4][4]);

// The world's surfaces of one view: `turns` (resized to the map's surfaces, every one first
// `unseen`) and what each holds, as the header tells. `lights`: at most kMostMovingLights.
void walk_world_lights(const LightView& view, std::span<const LightSurface> surfaces,
                       std::span<const MovingLight> lights, LightMemory* memory,
                       std::vector<LightTurn>* turns);

// Brush model `model` standing at `place` in the same view: its surfaces' turns and what they
// hold. A model wholly off the picture is left as it was.
void mark_model_lights(const LightView& view, uint32_t model, const ScenePlace& place,
                       std::span<const LightSurface> surfaces, std::span<const MovingLight> lights,
                       LightMemory* memory, std::vector<LightTurn>* turns);

// A point of the map as a model standing at `place` sees it.
void into_place(const ScenePlace& place, const float at[3], float out[3]);

}  // namespace ge::brush::app
