// THE LIVING LIGHT ON THE GPU: a world's light field (relight/field.hpp) uploaded once, the lamps'
// levels set each frame, and three things worked out live from it:
//
// - THE GUESTS: lamps that move or last a moment (a rocket, a blast, a muzzle's flash). A compute
//   pass gives each tile near one its view of it, by rays through the world's tree
//   (render/trace.hpp), so a rocket's light has the same shadow edges a still lamp's has.
// - THE BOUNCE: what the guests and the still lamps' changes send round the room, over the field's
//   links, a round a frame. It runs only while something changed.
// - THE FIGURES' SHADES: a figure and a lamp near it make a pair, and each pair a tile of one depth
//   atlas: the figure alone, seen from that lamp, filling the tile. A shadow is as sharp as the
//   pair is near, it takes away its own lamp's light and nothing else, and it falls on the figure
//   itself too.
//
// A frame: set_relight_lamps, prepare_relight (the guests, the figures), encode_relight before the
// world's pass, the pairs drawn into the atlas by whoever owns the figures (`RelightPair::view`),
// then the world's draws with `group` bound at 3 and wgsl/relight.wgsl's `relight_surface`.
//
// ge:summary Living light on the GPU: the field uploaded, guests traced by tile, bounce, figure
// ge:summary shades
// ge:keywords relight living-light create_relight prepare_relight encode_relight guest-lamp bounce
// ge:keywords figure-shadow shade-atlas relight-pair moving-light rocket-light flicker
// ge:skill render
// ge:test tests/render_relight_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "relight/body.hpp"
#include "relight/field.hpp"
#include "render/frame.hpp"
#include "render/trace.hpp"

namespace ge::render {

inline constexpr uint32_t kRelightGroup = 3;  // the bind group wgsl/relight.wgsl reads
inline constexpr uint32_t kRelightGuests =
    15;  // moving lamps a frame (a fourth bit's worth, less none)
inline constexpr uint32_t kRelightPairs = 64;        // figure-and-lamp pairs a frame
inline constexpr uint32_t kRelightBodies = 64;       // figures lit a frame
inline constexpr uint32_t kRelightShadeSide = 2048;  // the shade atlas, texels a side
inline constexpr uint32_t kRelightShadeTile = 256;   // a pair's tile

struct RelightSettings {
  uint32_t max_guest_tiles = 16384;  // tiles the guests may light a frame; the farthest go without
  double faint = 0.01;               // irradiance under which a guest leaves a tile alone
  bool bounce = true;                // the live bounce
  uint32_t pairs_a_figure = 3;       // the lamps that shade a figure most
  float bright = 1;  // the field's light times this is shown, over the frame's white
  float dark = 0;    // light worth nothing is shown up to 1 + this stronger, light near white not
};

// A figure: the round about it that casts, m, and the light on it (relight/body.hpp; none: it casts
// from every lamp near it, and is lit by nothing here). Its place among the figures handed over is
// its number in the shader (`relight_body`), up to kRelightBodies.
struct RelightFigure {
  float centre[3] = {0, 0, 0};
  float radius = 0;
  const relight::BodyLight* light = nullptr;
};

// A pair to be drawn: figure `figure` (as prepare_relight was given them) from its lamp, into the
// square of the atlas at x, y. `view` takes a world point to the tile's clip space, column-major;
// draw depth alone, Less, over a clear of 1.
struct RelightPair {
  uint32_t figure = 0;
  uint32_t x = 0, y = 0, side = 0;
  float eye[3];  // the lamp
  float view[16];
};

struct RelightStats {
  uint32_t guests = 0, jobs = 0, pairs = 0;
  bool bounce = false;
};

struct Relight {
  RelightSettings settings;
  wgpu::BindGroupLayout layout;  // group 3 of a world's pipeline
  wgpu::BindGroup group;
  // The atlas the pairs are drawn into.
  wgpu::Texture shade_atlas;
  wgpu::TextureView shade_view;
  std::vector<RelightPair> pairs;  // this frame's
  RelightStats stats;

  // Its own.
  wgpu::Buffer info, book, lamps, live, jobs, grounds, sheets, means, changes, links, sent;
  wgpu::Texture pages, rest, lean, guest_pages;
  wgpu::BindGroupLayout guests_layout, bounce_layout;
  wgpu::BindGroup guests_group, bounce_group;
  uint32_t p_guests = 0, p_send = 0, p_gather = 0;
  struct Round {
    float c[3], r, n[3], d;  // a tile's round and its plane
  };
  std::vector<Round> rounds;
  std::vector<bake::Light> still;  // the field's lamps as they were built
  std::vector<float> level;        // as last set
  std::vector<uint32_t> staged_jobs, staged_unseen;
  std::vector<uint8_t> staged_info, staged_lamps;
  uint32_t tiles = 0, nodes = 0;
  uint32_t stamp = 0;
  int bounce_left = 0;  // frames the bounce still runs after the last change
  bool changed = false;
};

// The pipelines (added to `pipelines`), the layouts and the shade atlas, all that no world changes.
// `trace` is the layout of a TraceScene's group (render/trace.hpp), read by the guests' pass.
void create_relight(gpu::Device& device, gpu::PipelineSet& pipelines, Relight& relight,
                    const wgpu::BindGroupLayout& trace, const RelightSettings& settings = {});
// A world's field and its lamps uploaded, in place of the last world's.
void set_relight_field(gpu::Device& device, Relight& relight, const relight::Field& field,
                       std::span<const bake::Light> lamps);

// What a world's vertex carries of its triangle's sheet: the place on the lattice comes from `u`
// and `v` (world point . u, . v), the sheet's box as `box`.
struct RelightSheet {
  float u[3], v[3];  // per cell
  int32_t box[4];    // wgsl/relight.wgsl's RelightPlace::box; the last -1: takes no light
};
RelightSheet relight_sheet(const relight::Field& field, uint32_t triangle);

// Each still lamp's level (1: as built) for this frame; fewer than there are leave the others at 1.
void set_relight_levels(Relight& relight, std::span<const float> levels);
// The frame's guests and figures; writes the frame's buffers. Guests past kRelightGuests are
// dropped, the last first, so hand the strongest over first. `seen`, the frame's own block: a wall
// it doesn't show asks the guests with a fifth of the rays, enough for the light it throws on; a
// caller that draws more views than one (a mirror, a split screen) leaves it out.
// Before the first world's field it prepares nothing and leaves no pairs.
void prepare_relight(gpu::Device& device, Relight& relight, std::span<const bake::Light> guests,
                     std::span<const RelightFigure> figures, const FrameUniforms* seen = nullptr);
// The passes `relight.guests` and `relight.bounce` (each only when it has work).
void encode_relight(const Relight& relight, const gpu::PipelineSet& pipelines,
                    const TraceScene& trace, FrameRecorder& rec, wgpu::CommandEncoder& encoder);
// The pass the pairs are drawn in, its depth cleared: set each pair's viewport and draw its figure.
wgpu::RenderPassEncoder open_relight_shades(const Relight& relight, FrameRecorder& rec,
                                            wgpu::CommandEncoder& encoder);

}  // namespace ge::render
