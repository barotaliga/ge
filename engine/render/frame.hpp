// THE FRAME'S SHARED HALF: what every pass of a frame reads and the order they run in.
//
// - `FrameUniforms`: the per-frame block (camera, sun, size, time, frustum), the C++ twin of
//   `struct Frame` in render/wgsl/frame_types.wgsl. Change both together; `static_assert`s
//   below hold the size.
// - THE NAMED TARGETS of a frame (`FrameTargets`): `hdr` (linear light, RGBA16F), `depth`
//   (reversed-z Depth32Float) and `motion` (RGBA16F: rg the screen motion since the last frame
//   in uv, b the reactive mask), at the render size. The output (`final`) is the caller's: an
//   offscreen target or the surface's texture.
// - THE TEMPORAL HALF: `FrameHistory` carries the last frame's unjittered camera, so the block
//   holds this frame's sub-pixel jitter and the previous camera every motion vector is measured
//   against (render/taa.hpp).
// - THE PASS TABLE: a game lists its passes in order as `PassRow`s, each naming the targets it
//   reads and writes. `check_pass_table` says what is wrong with an order (a read before any
//   write) with no GPU, so a test holds the game's table. Dawn places the barriers; the table is
//   the frame's graph, written where an agent can read it (docs/rendering.md § The frame).
// - `FrameStats`: what a frame cost, per pass: GPU ms (timestamp queries; NaN without the
//   tier or on the first frame), CPU ms encoding it (from its open to the next pass's), draws
//   and dispatches; and the CPU ms of the frame's prepare, before the first pass. The lab sheets
//   and the dev UI read it.
// - Bind group layouts by a short list of slot kinds (`make_layout`): binding i is the i-th
//   slot.
//
// ge:summary The frame's shared half: uniforms, named targets, the pass table and its stats
// ge:keywords render frame uniforms frame-uniforms targets hdr depth reverse-z pass-table
// ge:keywords pass-row named-targets check_pass_table frame-stats gpu-ms draws dispatches
// ge:keywords cpu-ms prepare-ms render_part over-pass joined-passes
// ge:keywords bind-group-layout make_layout slot fill_uniforms create_targets
// ge:skill render gpu
// ge:test tests/render_frame_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/timer.hpp"
#include "render/view.hpp"

namespace ge::render {

// render/wgsl/frame_types.wgsl's `struct Frame`, field for field.
struct FrameUniforms {
  float view_proj[16];       // camera-relative world -> clip, jittered
  float inv_view_proj[16];   // clip -> camera-relative world, jittered
  float prev_view_proj[16];  // the last frame's camera-relative world -> clip, unjittered
  float eye[4];              // world xyz (m); w: the eye's altitude over the sea, km
  float sun[4];              // unit direction toward the key light; w: its illuminance, pre-exposed
  float size[4];             // render width, height, 1/width, 1/height
  float time[4];             // seconds, frame number, the lamps' adapted luminance, the scene's
                             // own light the eye adapts to (FrameView::adapt_cd, pre-exposed; 0:
                             // the sky's alone)
  float world[4];       // y = 0's altitude over the sea (km), the pre-exposure, the moon's direct
                        // light while the sun keys, 1 when the haze is the moon's
  float planes[6][4];   // the frustum (view.hpp's five), the sixth all zero
  float eye_delta[4];   // this eye minus the last frame's, m; w: 1 in a pane's mirror (glass.hpp)
  float jitter[4];      // the sub-pixel offset: render pixels (x right, y down), then uv
  float weather[4];     // the sun's pass, the deck's cover, the fog's extinction (1/m), the hidden
  float deck[4];        // the deck's tint times its light, its grey overhead over the horizon's
  float moon[4];        // unit direction toward the moon; w: its illuminance, pre-exposed
  float moon_light[4];  // lit surface's, earthlit part's luminance; angular radius; 1 if the key
  float night_sun[4];   // unit direction toward the real sun; w: its illuminance, pre-exposed
  float night[4];       // the dark sky's zenith luminance, its light, the sidereal angle, latitude
  float cloud_info[4];  // the cloud's layers drawn, the share of the march's steps, 0, the land's
                        // ridges (rad)
  // Five a layer (render/clouds.hpp's `cloud_rows`): base, top (world m), the noise's cut, one
  // over the cell (1/m); the wind's heading (cos, sin), the drift and the age in the noise's
  // tile (0..1); one over the stretch, the dome, the density (1/m), the shadow's optical depth;
  // the form: the anvil, the detail's bite, its comb, the patches; the light round the disc: the
  // particles' radius (um), their spread, the halo, how far it is lit through its top alone.
  float clouds[kCloudLayers * kCloudRows][4];
  float moon_pole[4];    // the moon's north pole (world); w: the umbra's angular radius
  float moon_prime[4];   // toward its 0 N 0 E; w: the penumbra's angular radius
  float moon_east[4];    // toward its 0 N 90 E; w: the disc's brightest light under the shadow
  float moon_shadow[4];  // toward the Earth's shadow's axis; w: the albedo map's scale
  float mist[4];         // the reach's mist: where it begins and where it closes, m (0: none);
                         // the rain's drops of 2 mm and more landing a m^2 a second,
                         // and their mean size, mm (render/view.hpp's Weather::rain)
  float wet[4];          // the wet ground: the film's share, the puddles' share; the snow's cover;
                         // a lightning flash (render/view.hpp's Weather)
  // The sky's style (render/sky_style.hpp's `style_rows`): the air's scales, the sun's disc, the
  // second sun, the planet, the nebula, the glow from below, the ring's tilt, the stars by day and
  // no horizon.
  float style[kSkyStyleRows][4];
  // Other worlds' moons (render/moons.hpp's kMoonRows a moon; a drawn radius of 0: none).
  float moons[kMaxMoons * kMoonRows][4];
  // The fog in areas (render/fog.hpp's `fog_uniforms`): the froxel volume's range (m; 0: none
  // in reach, nothing reads it), its slices and one over all the texture's; the living fog's slices
  // squared over its range (1/m; render/living_fog.hpp; 0: none). fill_uniforms writes zero.
  float fog[4];
  // The sea of fog in the valleys (render/valley_fog.hpp's `valley_rows`): 0 its top over the eye
  // (m), its extinction (1/m; 0 none), its edge (m), its wave (m); 1 one over the noise's tile
  // (1/m), the noise's offset at the eye (the tile's share, x and z), its albedo.
  float valley[2][4];
  // THE LIGHTNING (render/view.hpp's `flash_rows`): the lamps lit; two rows a lamp: where (world
  // m) and its reach (m); its light (candela over the sun's lux, pre-exposed, times 4 pi) and the
  // optical depth out of its cloud.
  float flash_info[4];
  float flashes[2 * kFlashLamps][4];
  // THE FLAT FOG (render/view.hpp's `FlatFog`): 0 its colour (linear), its density (1/m; 0
  // none); 1 its share over the sky, its alpha, its bias.
  float flat_fog[2][4];
};
static_assert(sizeof(FrameUniforms) == 64 * 3 + 16 * 5 + 16 * 6 + 16 * 9 +
                                           16 * kCloudRows * kCloudLayers + 16 * 6 +
                                           16 * kSkyStyleRows + 16 * kMaxMoons * kMoonRows + 16 +
                                           32 + 16 + 16 * 2 * kFlashLamps + 32,
              "match frame_types.wgsl");

// The last frame's unjittered camera. Invalid on the first frame and after a cut, when the
// "previous" camera is this one (no motion).
struct FrameHistory {
  bool valid = false;
  Mat4 view_proj{};
  double eye[3] = {0, 0, 0};
};

// The block for `view` at width x height. With `history`, the previous camera comes from it and
// it is advanced to this frame's; `jitter_px` shifts the projection by a sub-pixel offset (render
// pixels, x right, y down) the motion vectors and the TAA undo.
void fill_uniforms(FrameUniforms& u, const FrameView& view, uint32_t width, uint32_t height,
                   FrameHistory* history = nullptr, const double* jitter_px = nullptr);

inline constexpr wgpu::TextureFormat kHdrFormat = wgpu::TextureFormat::RGBA16Float;
inline constexpr wgpu::TextureFormat kDepthFormat = wgpu::TextureFormat::Depth32Float;
inline constexpr wgpu::TextureFormat kMotionFormat = wgpu::TextureFormat::RGBA16Float;
// The wire probes' target (render/terrain.hpp, render/instances.hpp): display colours, read back
// as they are.
inline constexpr wgpu::TextureFormat kWireFormat = wgpu::TextureFormat::RGBA8Unorm;

struct FrameTargets {
  uint32_t width = 0, height = 0;
  wgpu::Texture hdr, depth, motion;
  wgpu::TextureView hdr_view, depth_view, motion_view;
  // Whether anything reads the motion target this frame (TAA, an upscaler, a pass that
  // reprojects). The game says so; when nothing does, every pass that draws into it clears it and
  // discards it (motion_ops), so a tile GPU never loads it from memory or stores it back.
  bool motion_read = true;
};
// The motion target's load and store in a pass that draws into it: as the pass set them while
// `t.motion_read`, else cleared and discarded (its values never leave the tile).
void motion_ops(wgpu::RenderPassColorAttachment& motion, const FrameTargets& t);
FrameTargets create_targets(gpu::Device& device, std::string_view label, uint32_t width,
                            uint32_t height);

// ── The pass table ──

// A row: the pass's name (also its timestamp's and stats' name) and the targets it reads and
// writes, each list space-separated ("terrain.tiles sky.aerial").
struct PassRow {
  std::string_view name;
  std::string_view reads;
  std::string_view writes;
};

// Empty when the order holds: every target a pass reads is written by an earlier pass or is
// in `inputs` (space-separated, made at load: a height texture). Otherwise one
// agent-actionable line per fault.
std::string check_pass_table(std::span<const PassRow> rows, std::string_view inputs);

inline constexpr int kMaxPasses = 48;

struct PassStat {
  std::string_view name;
  // The last measured frame's pass of this name (FrameStats::timed); NaN when it had none.
  double gpu_ms = 0;
  double gpu_start_ms = 0;  // when it began on the GPU, after the frame's first pass; NaN as gpu_ms
  double cpu_ms = 0;        // encoding it: from its open to the next pass's (or the frame's end)
  uint32_t draws = 0;
  uint32_t dispatches = 0;
};

// A pass of the frame whose GPU times were read last, under the name it had in THAT frame.
struct TimedPass {
  char name[40] = {};  // cut to fit; its own copy, as the frame that named it is gone
  double gpu_ms = 0;   // as PassStat's
  double gpu_start_ms = 0;
  bool worked = false;  // it drew or dispatched
};

struct FrameStats {
  std::array<PassStat, kMaxPasses> passes{};
  int count = 0;
  // THE FRAME THE GPU'S TIMES ARE OF, a frame or more before this one: its own passes, as passes
  // come and go. Its number counts begin_frame's calls from 1; 0 while nothing was read. A frame
  // can be read once, twice or not at all: whoever sums over frames looks at the number.
  std::array<TimedPass, kMaxPasses> timed{};
  int timed_count = 0;
  uint64_t timed_frame = 0;
  double cpu_ms = 0;          // every prepare and encode of the frame, wall clock
  double prepare_ms = 0;      // from begin_frame to the first pass's open: the frame's decisions
  uint64_t gpu_begin_ns = 0;  // the GPU's clock as the first pass began (gpu/clock.hpp); 0 unread
  uint32_t draws() const;
  uint32_t dispatches() const;
  // The measured frame's time on the GPU: from its first pass's start to the end of the last pass
  // that drew or dispatched; NaN when nothing was timed. Never the sum of the passes' times: on a
  // tiled GPU one pass's vertex work runs under the last one's fragments, so the sum counts the
  // overlap twice. An empty pass is left out, as its timestamps may not be written. With no
  // `timed` frame it reads `passes` (stats made by hand).
  double gpu_span_ms() const;
};

// The GPU's times for `s`'s pass `i`, from the measured frame's pass of the same name (its second
// of a name from that frame's second): NaN where that frame had none.
void take_gpu_times(FrameStats& s, int i);

// THE RECORDER a frame's passes are opened through: each pass gets its timestamp pair (when
// the tier is on) and its row in the stats, in the order the pass table runs them.
struct FrameRecorder {
  gpu::PassTimer timer;
  FrameStats stats;
  bool timed = false;
  uint64_t frame = 0;     // begin_frame's calls
  int64_t mark_ns = 0;    // when the last pass opened (begin_frame's time before the first)
  int64_t submit_ns = 0;  // the steady clock at after_submit: the frame's work handed to the GPU
  // The steady clock at end_frame: the commands recorded, before the finish and the submit. A
  // GPU may start the frame inside the submit's call, so its lane starts no earlier than this.
  int64_t encoded_ns = 0;

  // Room for `passes` passes a frame.
  void init(gpu::Device& device, std::string_view label, int passes);
  // Start a frame's stats (the GPU times are the last readings that came back).
  void begin_frame(gpu::Device& device);
  wgpu::ComputePassEncoder compute(wgpu::CommandEncoder& encoder, std::string_view name);
  // Part `part` of `parts` compute passes timed and counted as ONE pass: the first opens the
  // stat and its start time, the last its end. For a chain whose every step reads what the step
  // before wrote, where a pass boundary is the barrier every backend keeps. For a dozen parts at
  // the most: Metal lost the device over a frame with fifty. A long chain shares one `compute`
  // pass, its dispatches ordered by what each reads and writes.
  wgpu::ComputePassEncoder compute_part(wgpu::CommandEncoder& encoder, std::string_view name,
                                        int part, int parts);
  wgpu::RenderPassEncoder render(wgpu::CommandEncoder& encoder, wgpu::RenderPassDescriptor desc,
                                 std::string_view name);
  // A pass with nothing to draw this frame: its row kept in the stats and the timings by an empty
  // compute pass. A render pass opened for no draws still has a tile GPU load the frame's targets
  // from memory and store them back.
  void idle(wgpu::CommandEncoder& encoder, std::string_view name) { compute(encoder, name).End(); }
  // Part `part` of `parts` render passes timed and counted as ONE pass, as compute_part: for a
  // run of passes into many targets (a light's six cube faces, every stale shadow map).
  wgpu::RenderPassEncoder render_part(wgpu::CommandEncoder& encoder,
                                      wgpu::RenderPassDescriptor desc, std::string_view name,
                                      int part, int parts);
  // The pass opened last: count its draws and dispatches here.
  PassStat& current() { return stats.passes[static_cast<size_t>(stats.count - 1)]; }
  // After the last pass, in the same encoder; then after the submit.
  void end_frame(wgpu::CommandEncoder& encoder);
  void after_submit(gpu::Device& device);
  // Labs and tests: wait for this frame's GPU times.
  void wait(gpu::Device& device);

  // The passes of the frame whose stamps are on their way back, until its times join them.
  std::array<TimedPass, kMaxPasses> sent{};
  int sent_count = 0;
  uint64_t sent_frame = 0;
  uint64_t reads = 0;  // the timer's readings taken so far
};

// A render pass over the frame's targets: the picture and the motion target loaded and stored
// (motion_ops), the depth loaded and stored, or read only when `depth_writes` is false (a pass that
// samples the depth as a texture: the particles). Draws of several kinds that share these targets
// go into ONE such pass (draw_morph, draw_sprites, draw_particles), so a tile GPU loads and stores
// the frame once for all of them instead of once each; the pass is timed under `name`.
// One that must be ended for a copy of the picture goes on as part `part` of `parts` (render_part).
wgpu::RenderPassEncoder open_over_pass(FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                                       const FrameTargets& t, std::string_view name,
                                       bool depth_writes = true, int part = 0, int parts = 1);

// ONE PASS FOR EVERYTHING SEE-THROUGH: an over pass (above, the depth read only) that opens at the
// first draw that needs it, so a frame with nothing to draw opens none, and that every kind after
// it shares. A pass costs its loads, its stores and the driver's work whatever it draws. Hand it to
// draw_beams, draw_particles, draw_explosions, draw_flames and draw_bolts in the order their
// encode_ twins would run, then `end`; the picture is theirs. What runs between them outside it
// (a compute pass, a copy of the picture) must come before the first or after `end`:
//   encode_explosion_march(...);
//   OverPass over{rec, encoder, targets, "over"};
//   draw_particles(..., over, frame);
//   draw_explosions(..., over, frame);
//   over.end();
struct OverPass {
  FrameRecorder& rec;
  wgpu::CommandEncoder& encoder;
  const FrameTargets& targets;
  std::string_view name;
  wgpu::RenderPassEncoder pass{};  // null until the first draw

  wgpu::RenderPassEncoder& open();
  // Ends the pass if anything opened it; with nothing drawn the name still has its (empty) row.
  void end();
};

// ── Bind group layouts ──

enum class Slot : uint8_t {
  uniform,        // a uniform buffer
  storage_read,   // a read-only storage buffer
  storage_shade,  // a read-only storage buffer the vertex stage does not see (fragment, compute)
  storage_verts,  // a read-only storage buffer the fragment stage does not see
  storage,        // a read-write storage buffer
  sampler,        // a filtering sampler
  texture,        // a filterable float 2D texture
  texture_raw,    // an unfilterable float 2D texture (textureLoad only: R32F, RG32F)
  texture_3d,     // a filterable float 3D texture
  store_2d,       // a write-only RGBA16F 2D storage texture
  store_3d,       // a write-only RGBA16F 3D storage texture
  store_layers,   // a write-only RGBA16F 2D-array storage texture
  store_3d_8,     // a write-only RGBA8 3D storage texture
  depth,          // a depth texture (textureLoad only)
  store_r32,      // a write-only R32F 2D storage texture
  depth_array,    // a depth 2D-array texture (comparison sampling)
  compare,        // a comparison sampler
  texture_array,  // a filterable float 2D-array texture
  cube,           // a filterable float cube texture
  sampler_point,  // a sampler that never filters (textureGather off a depth or a raw texture)
  cube_array,     // a filterable float cube-array texture
  store_rgba8,    // a write-only RGBA8Unorm 2D storage texture
  texture_uint,   // a whole-number 2D texture (textureLoad only: a stencil)
};

// `only` (a bit a binding) keeps just those bindings, each at its own number: a pass that reads
// a few of a shared group's bindings gets a layout (and a group, `make_group`'s) of those alone.
wgpu::BindGroupLayout make_layout(gpu::Device& device, std::string_view label,
                                  std::initializer_list<Slot> slots, wgpu::ShaderStage visibility,
                                  uint32_t only = ~0u);
wgpu::PipelineLayout make_pipeline_layout(gpu::Device& device, std::string_view label,
                                          std::initializer_list<wgpu::BindGroupLayout> groups);

// WHAT A PASS READS OF GROUP 0, a bit a binding of frame.wgsl's (`frame_layout`'s `reads`). A
// layout holds every binding it lists against the stage's limits whether the shader reads it or
// not, and a browser allows 16 sampled textures a stage by default: a pass whose own group is
// big takes group 0 with only what its shaders read (Tint's `--dump-inspector-bindings` lists it).
constexpr uint32_t frame_bits(std::initializer_list<uint32_t> bindings) {
  uint32_t m = 0;
  for (const uint32_t b : bindings) m |= 1u << b;
  return m;
}
inline constexpr uint32_t kFrameAll = ((1u << 17) - 1) & ~frame_bits({3});  // most passes; no 3
// The frame block and the sky's light: a screen pass that reads no texture of the world's.
inline constexpr uint32_t kFrameBlock = frame_bits({0, 6});
// A lit surface: the block, the sun through the air, the sky's two views, the clouds, the fog.
inline constexpr uint32_t kFrameSurface = frame_bits({0, 1, 2, 4, 6, 7, 8, 9, 11});
// Water: a surface's, and the aerial volume, the local lights, the lamps' atlas, the shafts.
inline constexpr uint32_t kFrameWater = kFrameSurface | frame_bits({5, 10, 13, 14, 16});
// The ground (render/terrain.hpp's draw, its prepass and probes, and a material over it): a
// water's, and the ambient occlusion and the last frame's mirror.
inline constexpr uint32_t kFrameGround = kFrameWater | frame_bits({12, 15});
// A level's walls in the living light (render/relight.hpp), whose own group and maps are many: the
// sun through the air, the clouds, the fog and the last frame's mirror, and the lights' buffers.
inline constexpr uint32_t kFrameWalls = frame_bits({0, 1, 2, 6, 8, 9, 10, 11, 14, 15});
// The fog's light (render/fog.hpp's inject, render/living_fog.hpp's, compute passes): the block,
// the sun through the air, the sky's two views and its light, the clouds, the local lights and the
// lamps' atlas.
inline constexpr uint32_t kFrameFog = frame_bits({0, 1, 2, 4, 6, 7, 8, 9, 10, 13, 14});

// Group 0 made over one set of inputs: `all` for most passes, and the same inputs as a pass that
// reads a few of them binds them (`kFrameBlock`, `kFrameSurface`, `kFrameWater`, `kFrameGround`,
// `kFrameWalls`, `kFrameFog`). Passes that take a plain group take `all`.
struct FrameGroup {
  wgpu::BindGroup all, block, surface, water, ground, walls, fog;
  operator const wgpu::BindGroup&() const { return all; }  // NOLINT(google-explicit-constructor)
  explicit operator bool() const { return bool(all); }
};

// One entry of a bind group: a buffer, a texture view or a sampler, at binding = its position.
struct Bind {
  wgpu::Buffer buffer = nullptr;
  wgpu::TextureView view = nullptr;
  wgpu::Sampler sampler = nullptr;
  Bind(wgpu::Buffer b) : buffer(std::move(b)) {}     // NOLINT(google-explicit-constructor)
  Bind(wgpu::TextureView v) : view(std::move(v)) {}  // NOLINT(google-explicit-constructor)
  Bind(wgpu::Sampler s) : sampler(std::move(s)) {}   // NOLINT(google-explicit-constructor)
};
wgpu::BindGroup make_group(gpu::Device& device, std::string_view label,
                           const wgpu::BindGroupLayout& layout, std::initializer_list<Bind> binds,
                           uint32_t only = ~0u);

// A texture, labelled; `depth` > 1 makes it 3D, `mips` > 1 gives it a mip chain.
wgpu::Texture make_texture(gpu::Device& device, std::string_view label, uint32_t width,
                           uint32_t height, uint32_t depth, wgpu::TextureFormat format,
                           wgpu::TextureUsage usage, uint32_t mips = 1);

// Labs and tests (blocks): channel 0 of one mip of a texture, row-major, as floats. `format` is
// the texture's: R32Float, Depth32Float (the depth aspect), R16Float or RGBA16Float (whose
// `channel` 1, 2 or 3 it reads instead when asked).
std::vector<float> read_red(gpu::Device& device, const wgpu::Texture& texture, uint32_t mip,
                            uint32_t width, uint32_t height, wgpu::TextureFormat format,
                            uint32_t channel = 0);
// Labs and tests (blocks): how far from the eye, m, each pixel of `targets`' depth lies, seen by
// `view`'s camera (depth_distance), row-major from the top; infinity where nothing was drawn.
std::vector<float> read_distance(gpu::Device& device, const FrameTargets& targets,
                                 const FrameView& view);
float half_to_float(uint16_t h);
// The nearest half (rounding to even; overflow to infinity), for uploads of RGBA16F data.
uint16_t float_to_half(float f);

// A buffer of `size` bytes with `usage` (CopyDst added), labelled.
wgpu::Buffer make_buffer(gpu::Device& device, std::string_view label, uint64_t size,
                         wgpu::BufferUsage usage);

}  // namespace ge::render
