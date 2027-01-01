// LAVA DRAWN (docs/liquids.md § The living crust): the lake of rafts (water/lava_rafts.hpp) every
// body of lava in the frame shares, on the GPU, and its surface, bubbles and drops drawn.
//
// ONE LAKE A CRUST. Bodies whose looks ask for the same plates and cover share a lake, laid over
// each by an offset of its own (`lava_offset`: by its level, so two bodies side by side at one
// level join without a seam, and carried by its flow). A map with one kind of lava has one lake,
// however many pools and however large, and its cost is that lake's.
//
// A FRAME (`prepare_lava`, then `encode_lava_maps` before the scene is drawn over): the rafts are
// stepped to the frame's time at 30 a second and their rows uploaded; on a frame with a step two
// maps are worked out over the tile: which rafts lie nearest each point (kLavaMapSide a side) and
// what the melt remembers, its heat and its height (kLavaHeatSide). Between steps the shader draws
// every raft on along its velocity, so it moves every frame. A jump in time (a map's first frame, a
// long gap) starts the clock anew and works the heat map in over a few coarse steps.
//
// THE SURFACE (lava.wgsl) asks the maps and two repeating textures of fine relief
// (lava_skin.wgsl, made once), so a pixel works out no noise. `draw_lava` draws it per body, then
// `draw_lava_blobs` the bubbles and drops over it, both in the liquid pass.
//
// Used through render/liquid.hpp, whose bodies of kind lava it draws.
//
// ge:summary Lava's rafts on the GPU: the shared lake stepped, its maps, the surface and the drops
// ge:keywords lava render crust rafts heat-map raft-map skin-texture bubbles drops shared-lake
// ge:keywords lava_offset prepare_lava encode_lava_maps draw_lava lava_glow_level lava-pulse
// ge:skill render water
// ge:test tests/render_lava_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "water/lava_rafts.hpp"

namespace ge::render {

inline constexpr uint32_t kLavaMapSide = 256;     // the raft map's texels a side
inline constexpr uint32_t kLavaHeatSide = 512;    // the heat map's
inline constexpr uint32_t kLavaSkinSide = 512;    // a skin texture's
inline constexpr double kLavaSkinTile = 2.4;      // m: a skin texture's width on the ground
inline constexpr int kLavaStampsMost = 64;        // the stamps a step takes
inline constexpr uint32_t kLavaBlobsMost = 1536;  // the bubbles and drops drawn a frame
inline constexpr uint32_t kLavaGrid = 48;         // a pool's quads a side (lava.wgsl's kGrid)
inline constexpr uint32_t kLavaBlobVertices = 8 * 14 * 6;  // a blob's (lava.wgsl's rings and sides)
inline constexpr double kLavaBlobReach = 60;               // m: how far from the eye they are drawn
inline constexpr double kLavaBehind = 0.4;  // s: a gap longer than this starts the clock anew

// The bubbles and drops of the frame, as the shader reads them (lava.wgsl's `Blob`).
struct LavaGpuBlob {
  float at[4];    // x, y, z (m), its radius (m)
  float go[4];    // a drop's velocity (m/s); 0 a bubble, 1 a drop
  float more[4];  // how far through its life (0..1), its mark (0..1), its age (s), 0
};

struct LavaGpuLake {
  float now[4];   // the lake's clock (s), the frame past its last step (s), rafts, blobs
  float step[4];  // one step (s), stamps, a raft's life (s), a plate's width (m)
};

// A body of lava drawn this frame: its box and level, its offset onto the tile, and where in its
// box the surface lies open (`open` returns false over a bank between its pools).
struct LavaPool {
  int lake = 0;
  std::array<double, 4> box{};  // x0, z0, x1, z1
  double level = 0;
  std::array<double, 2> offset{};  // tile = world + offset
  const uint32_t* cover =
      nullptr;  // a cell a bit, x fastest (LiquidGpuBody::cover); null: all open
  int cover_x = 0, cover_z = 0;
  // How high the room over the melt is, kAirTopStep m a unit (render/lava_air.hpp's tops), x
  // fastest over the box; null: nothing stands over it.
  const uint8_t* tops = nullptr;
  int tops_x = 0, tops_z = 0;
  uint32_t first = 0, blobs = 0;  // out: its rows of the blob buffer
};

struct Lava {
  wgpu::BindGroupLayout map_layout, skin_layout, draw_layout;
  uint32_t p_map = 0, p_heat = 0, p_crust = 0, p_melt = 0, p_half = 0, p_draw = 0, p_blob = 0,
           p_under = 0;
  wgpu::Sampler skin_sampler;
  wgpu::Buffer indices;                      // the kLavaGrid grid's
  wgpu::Texture crust, melt;                 // the skins, with mips
  std::vector<wgpu::BindGroup> skin_groups;  // crust and melt by turns, a pair a mip
  // What the GPU has been handed so far, moved on by `encode_lava_maps` alone, so a frame prepared
  // and never encoded leaves the maps' state true.
  mutable bool skins_made = false;
  struct Lake {
    water::LavaLake lake;
    double epoch = 0;                     // s: the frame's clock less the lake's
    bool started = false;                 // the clock is set
    double drawn_at = -1;                 // s: the frame's clock when its maps were last kept
    double ahead = 0;                     // s: this frame's: how far it is past the last step
    bool wanted = false;                  // this frame's: a pool of it is on the screen
    mutable int steps = 0;                // the steps the heat map has not been given yet
    mutable bool cold = true;             // the heat map is to be worked in
    mutable int heat = 0;                 // which of the two heat maps is the newest
    std::vector<water::LavaTouch> wades;  // what stands in it this frame (tile metres)
    std::vector<water::LavaTouch> hits;   // what struck it since the last step
    wgpu::Buffer now, first, rest, warm;  // LavaGpuLake: the draw's, the three kinds of step's
    wgpu::Buffer rafts, cells, stamps, blobs;
    wgpu::Texture motion, map, heats[2];
    wgpu::BindGroup map_group;
    wgpu::BindGroup step_groups[3][2];  // first, rest, warm; reading heat 0 or 1
    wgpu::BindGroup draw_groups[2];
  };
  std::vector<Lake> lakes;
};

// The indices of a grid of `side` x `side` quads, its (side + 1)^2 corners by rows.
wgpu::Buffer make_grid_indices(gpu::Device& device, const char* label, uint32_t side);

// The pipelines into the manifest; `body` the liquids' own layout (render/liquid.hpp's group 1).
void create_lava(gpu::Device& device, gpu::PipelineSet& pipelines, Lava& lava,
                 const wgpu::BindGroupLayout& frame, const wgpu::BindGroupLayout& body);
// The lake of rafts `plate` m wide, covering `cover` of it and floating `life` s: the one there is,
// or a new one.
int lava_lake(gpu::Device& device, Lava& lava, double plate, double cover, double life);
// Where a body at `level`, flowing at (`flow_x`, `flow_z`) m/s, lies on its lake's tile at `t`.
std::array<double, 2> lava_offset(double level, double flow_x, double flow_z, double t);

// The room over the melt at (x, z), m; 1e9 with nothing over it.
double lava_room(const LavaPool& pool, double x, double z);
// Whether a drop released at (x, z) is still in the air `s` seconds on: it is gone for good from
// the moment it first meets a floor laid over the melt, whatever the frames it is drawn in.
bool lava_drop_flies(const LavaPool& pool, const water::LavaDrop& drop, double x, double z,
                     double s);

// Steps the lakes to `view`'s time and uploads the frame's rows; `pools` the ones on the screen.
void prepare_lava(gpu::Device& device, Lava& lava, const FrameView& view,
                  std::span<LavaPool> pools);
// "lava.maps": the raft and heat maps of the lakes stepped this frame (the skins on the first),
// then what `after` (render/lava_air.hpp's maps of them) adds to the same pass.
void encode_lava_maps(const Lava& lava, const gpu::PipelineSet& pipelines, FrameRecorder& rec,
                      wgpu::CommandEncoder& encoder,
                      const std::function<void(wgpu::ComputePassEncoder&)>& after = {});
// Group 2 of the surface's and the blobs' draws for `lake`.
const wgpu::BindGroup& lava_group(const Lava& lava, int lake);

}  // namespace ge::render
