// THE VIEW UNDER WATER (docs/water.md § Drawn, M24h): when the eye is under a body's level
// (render/water.hpp's `Water::eye_under`), one full-screen pass ("water.under", after the
// water's own) redraws the picture as seen through the water, from the copies "water.copy"
// made of the opaque frame:
//
// - THE FOG: the scene fades into the water's own veil (water/optics.hpp's `veil`, lit by the
//   day's light dimmed by the eye's depth, exp(-Kd d)) over the path's length, by the body's
//   beam attenuation per band, so red goes first and a murky lake closes in at a few metres.
// - THE BLUR: the bare eye loses most of its focusing power in water, so the scene is blurred
//   by its distance (`blur` px at 1080 rows, half of it at `blur_range` m); a mask sharpens it
//   and magnifies by about a third (`magnify`).
// - THE SURFACE FROM BELOW: drawn by the water's own pass ("water.below", render/water.hpp) off
//   the same waves as from above: Snell's window, the world above bent through it, total
//   internal reflection past it; this pass lays it in where the eye's ray meets it before the
//   scene, fogged over the way there, the veil filling the share of it that mirrors nothing, so
//   the surface is seen from any depth the water lets light through. A look with no window (the
//   classic tint) sees through the surface as through clear air.
// - THE EYE ADAPTS: the picture lifted (at most six times) so the veil's luma reaches `adapt`,
//   as an eye or a camera does in the dark under a brown lake.
// - THE WOBBLE (`warp`, `warp_hz`) and a flat stylised tint (`tint`, `tint_mix`) for a game
//   that wants one.
// - THE WATERLINE: the lens is a plate `waterline` m tall across the screen's height round the
//   eye, so an eye within that of the surface (`Water::eye_near` over it, `eye_under` under it)
//   sees the picture split where the plate crosses the water: each pixel's point on the plate is
//   tested against the surface there (the plane through the surface at the eye, tilted by its
//   slope: `Waterline`, the caller's `water::sample`, or the flat level), lapping a centimetre;
//   under it the view under water from that point's depth, over it the frame as drawn (the
//   surface from above when the eye is over the level), and a dark meniscus a few pixels wide
//   on the line. The pass blends by the share under, so it leaves the dry pixels alone.
// - THE SUSPENDED MATTER (`motes`, `mote_size`): specks fixed in the water, drifting, lit by
//   the veil and fogged by their distance, found per pixel on six shells round the eye
//   (each a hashed grid of cells, one speck at most a cell, faded in and out as the shell moves
//   through it, so none pops); the share is the look's times the water's beam attenuation
//   over 2 per metre, so a brown lake is thick with them and a pool has next to none.
//
// Presets (`underwater_look`): "eyes-open", "mask", "murky", "classic" (a flat tint and a screen
// warp, no blur, a short clear view, no caustics or shafts), "pool". The lens's drops on leaving
// the water are render/wet_lens.hpp's.
// - THE CAUSTICS (`caustics`): the sun's light the real surface focuses on what stands under it
//   (render/wgsl/water_sheet_read.wgsl's `net_under`, the light the sheet threw through its
//   surface: a net of bright lines sharp at every depth, none under a still surface), its sun's
//   share of the light moved about, as far as the day or the room's lamps reach the water.
// - THE LIGHT SHAFTS (`shafts`): the eye's ray marched through the water (sixteen steps out to 24
// m),
//   each step lit by the sun's light that the waves focus there, scattered forward toward the eye
//   (Henyey-Greenstein, g 0.8) and dimmed over the way down and the way back: bright shafts
//   leaning along the sun's refracted way, swaying with the waves, strongest looking toward the
//   light, and none where the day does not reach (a pool under a roof).
// - A POOL UNDER A LIT ROOM (`ambient`; "pool"): the water's light read off the room seen round
//   the eye rather than the day, so the window is not a bright hole in a black sea.
// - ONE WATER OF MANY BODIES (`under_waters`): the fog, the veil and the room's light are those of
//   every body the eye is under, by nearness, so swimming from one into the next changes nothing at
//   a line; the net of light is the nearest open surface's (render/water_views.hpp's `net_body`).
// - THE SURFACE OVER A POINT (`level_over`): of the tops the eye is under, the one whose box holds
//   it, else weighed by the inverse square distance, so a flooded passage's light slides smoothly.
//
// ge:summary The view under water: the water's fog, blur by distance, Snell's window, presets
// ge:keywords render underwater under-water fog veil blur snell window total-internal-reflection
// ge:keywords mask goggles magnify warp tint classic murky create_underwater prepare_underwater
// ge:keywords encode_underwater underwater_look waterline meniscus half-submerged motes tunnel
// ge:keywords suspended-matter specks particles caustics pool water-below underside light-shafts
// ge:keywords under_waters joined-bodies god-rays shafts net_under net_shaft henyey-greenstein level_over flooded-passage
// ge:skill render water
// ge:test tests/render_water_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/water.hpp"

namespace ge::render {

struct UnderwaterLook {
  double fog = 1;         // times the body's beam attenuation
  double blur = 6;        // px at 1080 rows, at range
  double blur_range = 2;  // m at which half the blur is reached
  double magnify = 1;     // a mask's 1.33
  double warp = 0.0015;   // the wobble, of the screen's height
  double warp_hz = 0.25;  // its rate
  double window = 1;      // the surface from below (0: seen through as clear air)
  double adapt = 0.08;    // the veil's luma the eye adapts toward (at most 6x); 0: none
  double tint[3] = {1, 1, 1};
  double tint_mix = 0;        // 0: none .. 1: the picture's luma in the tint alone
  double waterline = 0.12;    // m: the lens plate's height (0: no split, the whole picture flips)
  double motes = 0.2;         // the specks' share of cells at 2/m of attenuation (0: none)
  double mote_size = 0.0025;  // m: a speck's radius
  // A pool under a lit room (a pool indoors, a flooded hall): each 0 is the plain look above, so
  // an open lake under the day keeps it.
  double ambient = 0;  // the share of the water's light read off the scene round it, not the day
  // The surface's focused sunlight on what stands under it, and the shafts it lights in the water,
  // each times what the waves and the day give (0: none).
  double caustics = 1;
  double shafts = 1;
};

// The surface where the eye is, from the caller's `water::sample` at the eye: the waterline
// follows the waves and the rings through it. `body` is the drawn body's index (add_water_body).
struct Waterline {
  int body = -1;
  double surface = 0;     // m
  double dx = 0, dz = 0;  // its slope: d height / dx, dz
};

// A preset by name; false (and `out` untouched) for an unknown one.
bool underwater_look(std::string_view name, UnderwaterLook& out);

inline constexpr int kUnderTops = 4;  // the bodies' tops `level_over` weighs, at most

// The surface over the plan point (`x`, `z`): of `count` tops (boxes x0, z0, x1, z1 and levels),
// the level of the one whose box holds it, else their levels weighed by the inverse square of the
// distance to each box (render/underwater.wgsl's twin); each by its share of `shares`, none: alike.
double level_over(const float tops[][4], const float* levels, int count, double x, double z,
                  const float* shares = nullptr);

// THE WATER ROUND AN EYE UNDER IT. Water of many bodies (a flooded tunnel and the pool it opens
// into, a pool cut in rectangles) is one water to an eye that swims through it, so what it looks
// through is every body's the eye is under, weighed by 1 / (d^2 + 1), d m from the eye to its box
// on the plan: from one body into the next nothing jumps. A body beside the eye counts from nothing
// at its level to whole as deep under it as it is far, so a shaft from a high pool past a low one's
// surface takes the low one in softly.
struct UnderWaters {
  double c[3], kd[3], veil[3];  // the optics
  double depth;                 // m of water the light came down through to the eye
  double room[3];               // the light the rooms throw on the surfaces, by a white face's
  bool lit = false;             // some of them have a room's light
};
UnderWaters under_waters(const Water& water, const double eye[3]);

// What the pass reads, as the shader has it.
struct UnderGpu {
  float info[4];  // the level, the eye's depth, the blur (px at the render's rows), its range
  float c[4], kd[4], veil[4];
  float look[4];     // magnify, warp, warp rate, window
  float tint[4];     // rgb, mix
  float fog[4];      // the fog's scale, the adaptation's target, what
                     // `UnderWaters::depth` is over the depth at the eye (m), 0
  float surface[4];  // the surface at the eye, its slope dx, dz, 1 when the eye is under it
  float motes[4];    // the specks' share, their radius (m), the lens plate's height (m), 0
  float lit[4];      // ambient, the caustics, the shafts, the tops (`level_over`)
  float tops[4][4];  // each top's box: x0, z0, x1, z1 (m)
  float top_level[4], top_share[4];
  float room[4];  // the room's light round the eye (`UnderWaters::room`), 1 where it is known
};

struct Underwater {
  UnderwaterLook look;  // the game's (a mask, the classic tint); the default: eyes open
  wgpu::BindGroupLayout layout;
  uint32_t p_under = 0;
  wgpu::Buffer uniform;
  wgpu::BindGroup group;
  int group_body = -1;  // the body whose uniform and waves `group` binds (-1: made anew)
  const Water* water = nullptr;
  UnderGpu staged{};
  bool active = false;  // this frame's: the eye is under a body
  // THE SHAFTS at a quarter of the pixels ("water.shafts", half the width and half the height of
  // the frame, before "water.under"), read back filtered: the shafts are soft streaks, and marched
  // at every pixel they were most of the pass.
  wgpu::BindGroupLayout shafts_layout;
  uint32_t p_shafts = 0;
  wgpu::Texture shafts;
  wgpu::TextureView shafts_view;
  wgpu::BindGroup shafts_group;
  bool shafts_on = false;  // this frame's: the look has shafts and the sun reaches the water
};

void create_underwater(gpu::Device& device, gpu::PipelineSet& pipelines, Underwater& under,
                       const wgpu::BindGroupLayout& frame);
// Bound to the water's copies and its surface from below, and the shafts' target made at half the
// water's size (again whenever create_water_targets made new ones).
void bind_underwater(gpu::Device& device, Underwater& under, const Water& water);
// After prepare_water: the body the eye is under (or at the waterline of), its optics and the
// look, uploaded. `line`, when given for that body, is the surface at the eye.
void prepare_underwater(gpu::Device& device, Underwater& under, const Water& water,
                        const FrameView& view, uint32_t render_height,
                        const Waterline* line = nullptr);
// "water.shafts", then "water.under": empty rows when the eye is in the air (the shafts' too when
// the look or the sun gives none).
void encode_underwater(const Underwater& under, const gpu::PipelineSet& pipelines,
                       FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                       const FrameTargets& targets, const wgpu::BindGroup& frame);

}  // namespace ge::render
