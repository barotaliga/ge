// THE MAP DRAWN UNDER THE LIVING LIGHT (Options::living, r_living): the solid faces of the modern
// look lit by the map's light field (bsp/living.hpp, engine/render/relight.hpp) in place of its
// lightmaps, its rebake, the lamps' cubes and the figures' own pass, none of which runs.
//
// A load: the set `kLooksLiving` among the looks asked for, then `set_bsp_living` when the map's
// field is worked out. Until then the map is drawn by its lightmaps (`living_now` false), so a map
// may open before its field is ready.
//
// A frame: `prepare_bsp_living` before prepare_bsp (the lamps' levels, the brush models that move,
// the frame's guests and figures), `encode_bsp_living` before encode_bsp, the figures' shades after
// it (render/morph_living.hpp), then encode_bsp, which draws the solid faces by it.
//
// THE FACES carry their sheet in a second vertex buffer (`places`): where they lie on their sheet's
// lattice and the sheet's box. A brush model that moves is no part of the field: it is lit as a
// figure is, by the light at its middle, and carries its model's number instead. The figures are
// numbered first, as the caller gave them; the brush models near the eye take the rest.
//
// ge:summary The brush world under the living light: its pipelines, faces' sheets, frame, movers
// ge:keywords bsp brush relight living-light r_living set_bsp_living prepare_bsp_living
// ge:keywords encode_bsp_living face-sheet mover-body world-draw
// ge:skill bsp render
// ge:test tests/bsp_living_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "bsp/app/bsp_draw.hpp"
#include "bsp/living.hpp"
#include "render/relight.hpp"
#include "render/sky_lamp.hpp"

namespace ge::bsp::app {

struct BspShare;  // bsp_views.hpp

// The light the room gives a brush model's sides, kept until it has moved.
struct MoverRoom {
  bool made = false;
  double at[3] = {0, 0, 0};  // where its middle stood when `sides` was worked out
  float sides[6][3] = {};    // +x -x +y -y +z -z, as relight::BodyLight::cube
  relight::BodySeen lamps[6][relight::kBodyLamps];  // the map's lamps each side sees
};

struct BspLiving {
  render::Relight relight;
  std::shared_ptr<const LivingLight> light;  // null until the map's field is worked out
  bool made = false;                         // the pipelines (add_living_look)
  wgpu::Buffer places;                       // a face's vertices' RelightPlace, 24 bytes each
  // The curved faces' triangles (46) and those of flat faces whose corners are not on one plane, a
  // sheet each: their places and their own vertices.
  wgpu::Buffer curves, curve_corners;
  uint32_t curve_vertices = 0;
  std::vector<uint8_t> loose;  // by surface: whether it is among them
  // Group 2 with only what the living entries read, each at its own number.
  wgpu::BindGroupLayout layout;
  uint32_t reads = 0;
  wgpu::BindGroup group;
  // The solid faces that stay, [1] with no fog; and the brush models' and the painted ones, drawn
  // after them from indices of their own.
  uint32_t p_solid[2] = {gpu::PipelineSet::kNone, gpu::PipelineSet::kNone};
  uint32_t p_other[2] = {gpu::PipelineSet::kNone, gpu::PipelineSet::kNone};
  wgpu::Buffer others;
  uint32_t other_indices = 0;
  // The sky as the map's lamp, this frame (none: the field was built without one).
  render::SkyLamp sky_lamp;
  std::optional<bake::SkyDome> sky;
  double sky_s = -1;                         // the clock when it was last read
  float rooms_sky = -1;                      // its light when `rooms` were last begun afresh
  std::vector<float> levels;                 // the lamps', this frame
  std::vector<int32_t> fires;                // the scene's light each lamp burns in (lamp_fires)
  std::vector<std::array<float, 3>> stand;   // from each lamp to the middle of its gas (fire_stand)
  std::vector<std::array<float, 3>> sway;    // and to where its flame stands, this frame
  std::vector<float> glows;                  // and the glowing pieces' (level_lava_glows); empty: 1
  std::vector<int32_t> glow_bodies;          // the liquid slot each piece is of (-1: none)
  std::vector<relight::BodyLight> movers;    // the seated brush models' lights of the moment
  std::vector<uint32_t> seated;              // and the model each is of
  std::vector<MoverRoom> rooms;              // each brush model's, by its number
  double eye[3] = {0, 0, 0};                 // this frame's
  std::vector<std::array<double, 6>> boxes;  // each brush model's middle and half size, at rest
  std::vector<uint8_t> door;                 // and whether it stops light as its box would
  std::vector<render::RelightDoor> doors;    // the boxes of those, this frame, `leaves` first
  // The map's doors, and the box each was last seen to fill (shut, until one is seen): a door the
  // game leaves out of a frame, for it is far or behind a wall, still stands in its doorway.
  std::vector<uint32_t> leaves;
  std::vector<std::optional<render::RelightDoor>> leaf_at;  // none: turned out of its doorway
  std::vector<render::RelightFigure> figures;  // this frame's: the brush models, then the rest
  double last_s = -1;                          // the last frame's clock
  float share = 1;  // how far a carried light moves toward what was worked out, this frame
};

// The set `kLooksLiving` made (add_world_looks calls it).
void add_living_look(gpu::Device& device, gpu::PipelineSet& pipelines, BspDraw& draw);
// The map's light, worked out from the scene `draw` was made from.
void set_bsp_living(gpu::Device& device, BspDraw& draw, std::shared_ptr<const LivingLight> light);
// Whether a frame with these options is lit by it: asked for, the modern look with no rays traced,
// the pipelines made and the map's field ready.
bool living_now(const BspDraw& draw, const Options& options);
// `options` without the old light's passes, which a frame lit by it has no use for. The ambient
// occlusion's share goes to the figures' shade on the ground (`ground_shade`): the light knows the
// map's corners, but not the bounced light a figure's feet keep off the floor.
void living_options(Options& options);

// The frame's lamps' levels and its brush models' light, before prepare_bsp (it sends the movers).
void stage_bsp_living(BspDraw& draw, const render::FrameView& view, const Options& options);
// The frame's: `guests` the lamps that move, the strongest first, `figures` those lit and casting:
// figure i's number is the count of `BspLiving::figures` as staged and i more. `seen`: the frame's
// block when it draws one view, for the walls out of it are asked less (render/relight.hpp).
void prepare_bsp_living(gpu::Device& device, BspDraw& draw, std::span<const bake::Light> guests,
                        std::span<const render::RelightFigure> figures,
                        const render::FrameUniforms* seen = nullptr);
void encode_bsp_living(const BspDraw& draw, const gpu::PipelineSet& pipelines,
                       render::FrameRecorder& rec, wgpu::CommandEncoder& encoder);
// The solid faces in encode_bsp's pass, over the depth drawn before them; leaves the groups its
// own (`frame`: the view's, of which these faces read `walls`, few enough for a browser). `share`:
// those of one view alone (bsp_views.hpp), in place of `culled`. `still`: without the moment's
// lights, for a mirror of the level alone (Options::mirror_level).
void draw_living_faces(const BspDraw& draw, const gpu::PipelineSet& pipelines,
                       wgpu::RenderPassEncoder& pass, const render::FrameGroup& frame, bool culled,
                       const BspShare* share = nullptr, bool still = false);

}  // namespace ge::bsp::app
