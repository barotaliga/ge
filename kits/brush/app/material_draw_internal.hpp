// A 46 map drawn by its materials, the parts its files share (material_draw.hpp): the depth
// format and biases, the frame block, a stage's draw parts and the state helpers. Not part of the
// public API.
//
// ge:summary A 46 map drawn by its materials: the helpers material_draw*.cpp share
// ge:keywords material draw material-draw depth-bias frame-block stage-part
// ge:skill brush render
// ge:test tests/brush_material_scene_test.cpp
#pragma once

#include "brush/app/material_draw.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>

#include "brush/app/lattice_noise.hpp"
#include "brush/app/material.wgsl.hpp"
#include "render/frame.hpp"

namespace ge::brush::app {
namespace r = ge::render;

namespace detail::material_draw {
constexpr wgpu::TextureFormat kDepth = wgpu::TextureFormat::Depth24Plus;
// Over another frame (its depth 1 at the near plane): how much nearer a stage is drawn, and a
// decal, in the smallest steps the depth tells apart at the surface; and the share of a pixel's
// own slope added to a stage's, for a surface seen edge on, whose depth runs far across a pixel.
constexpr int32_t kOverBias = 96, kOverDecalBias = 512;
constexpr float kOverSlope = 1.0f / 64.0f;

struct GpuFrame {
  float clip[16];  // column by column
  float eye[4];
  float keep[4];  // drawn where a point's dot with it, less its fourth, is not negative
  float over[4];  // material.wgsl's Frame::over
  // material.wgsl's Frame::flat_fog (its colour at the white, its density a map unit) and
  // Frame::flat_more (its share over the sky, its alpha, its bias): none at a density of 0.
  float flat_fog[4];
  float flat_more[4];
  // material.wgsl's Frame::area (the fog in areas: its range in metres, 0 none; its slices;
  // metres a map unit; its share of the volume's depth), Frame::screen (1 over the frame's width
  // and height) and Frame::living (`material_living_fog`).
  float area[4];
  float screen[4];
  float living[4];
  // material.wgsl's Frame::distance (distance_fog.hpp): the air's fog, then the sky's own. Each its
  // colour and density, then its form (FogForm's number), its start, 1 over its length and the
  // measure (FogMeasure's number).
  float distance[2][2][4];
};

// How a draw's colour gives way to the flat fog of the frame it is played over, by its blend
// (material_scene.hpp's `StageFog::flat`): 0 not at all, 1 laid over (toward the fog's colour),
// 2 laid over premultiplied (toward the fog's colour times its alpha), 3 added or lifting what is
// there (toward nothing), 4 multiplying what is there (toward 1).
// In the classic picture `flat` says which distance fog the draw's colour turns toward instead:
// kAirFog, kSkyFog, or 0 none.
inline constexpr uint32_t kAirFog = 5, kSkyFog = 6;
uint32_t flat_fade(const MaterialDraw::State& state);
// The frame's two bind groups, made again when what they read is new (the morph store sent).
void make_frame_groups(gpu::Device& device, MaterialDraw& d);
// The frame's records, vertices and indices made with room for `views` views, each the most one
// stages; the groups that read them are the caller's to make again.
void make_view_room(gpu::Device& device, MaterialDraw& d, uint32_t views);

// One draw of a stage: its pipeline's state and what its colour is to the frame.
struct StagePart {
  MaterialDraw::State state;
  uint32_t over = 0;
};
// The eye's axes from its angles.
struct Axes {
  float forward[3], left[3], up[3];
};
// The far box's state: over whatever is there, no depth written.
constexpr MaterialDraw::State kSkyBoxState{
    uint8_t(Factor::unset), uint8_t(Factor::unset), false, uint8_t(1), uint8_t(Cull::none), false};
// A portal's surface over another frame: what it shows in place of what is there, its depth
// taken.
constexpr MaterialDraw::State kWindowState{uint8_t(Factor::one), uint8_t(Factor::zero), true,
                                           uint8_t(1),           uint8_t(Cull::none),   false};
// Grid points a box face has each way, and the most vertices and indices one sky run stages: six
// box faces and five cloud faces.
constexpr uint32_t kFacePoints = 9;
constexpr uint32_t kSkyRunVertices = 11 * kFacePoints * kFacePoints;
constexpr uint32_t kSkyRunIndices = 11 * 8 * 8 * 6;
// And a sky's sun, one a view.
constexpr uint32_t kSunVertices = 4, kSunIndices = 6;

MaterialDraw::State fog_state(const Material& m, bool over);
MaterialDraw::State light_state(const Material& m, const MovingLight& light);
MaterialDraw::State flipped(MaterialDraw::State state);
// Both sides of a state's blend that keeps the lesser of the colour and what is there.
constexpr uint8_t kLesser = 255;
// The most draws a stage comes to: two for its blend, one to hold what it added to white.
constexpr int kStageParts = 3;
// What a stage's pipeline is made of beside its state: the shader, the groups it binds (null: the
// frame's and the pictures' alone) and what its label starts with (empty: the draw's own).
struct StageShader {
  wgpu::ShaderModule module;
  wgpu::PipelineLayout layout;
  std::string_view label;
};
uint32_t add_pipeline(gpu::Device& device, gpu::PipelineSet& pipelines, const MaterialDraw& draw,
                      const StageShader& shader, const MaterialDraw::State& state);
int stage_parts(bool over, const Material& m, const Stage& stage, StagePart out[kStageParts],
                bool mesh = false);
Axes axes_of(float pitch, float yaw, float roll);
std::pair<uint32_t, uint32_t> stage_sky_face(MaterialDraw& d, int face, const SkyFace& part,
                                             const float eye[3], float box_units, bool clouds,
                                             float cloud_height);
// A sky's sun at `away` map units from `eye`, its stages after the sky's: none when its material
// names none. `fog`: the distance fog the clouds stand in (kSkyFog, or 0), which its stages take
// where its material lets them; over another frame its flat fog, the same way.
struct SunPlace {
  const float* eye;
  float away, seconds;
  uint32_t fog;
};
void stage_sun(MaterialDraw& d, const SceneMaterial& sky, const SunPlace& at);
// A draw of a sky's stage, no depth written: at the far plane rounding leaves some of what it would
// write a hair nearer, and that hides pieces of the sun drawn after it.
MaterialDraw::State sky_state(MaterialDraw::State state);
// A draw of a sun's stage as the sky's are: behind everything, no depth written, from either side.
MaterialDraw::State sun_state(MaterialDraw::State state);
uint32_t shown(const MaterialScene& scene, const SceneRun& run, const Layer& layer,
               const std::vector<uint32_t>& frames, float seconds);
const MaterialSwap* swap_of(const MaterialView& view, const MaterialScene& scene, uint32_t row);
size_t records_of(const SceneMaterial& m, bool over);
// The records one view may stage: the most its runs, its meshes, its swaps and its moving lights
// come to.
size_t records_of_view(const MaterialScene& scene, const MeshRoom& meshes, bool over);
// The records a frame's buffer holds: `each` for every one of its `views`, and never over the
// `most_bytes` a device binds at once (a buffer past it is refused, and the picture stands still).
uint64_t records_held(uint64_t each, uint32_t views, uint64_t most_bytes);

}  // namespace detail::material_draw

}  // namespace ge::brush::app
