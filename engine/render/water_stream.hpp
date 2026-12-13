// MOVING WATER DRAWN (docs/water.md § Drawn, M24i): the water that runs, drawn over the opaque
// scene in the "water" pass after the still bodies: a CHANNEL (a river, a stream) as a ribbon
// down its centreline, a FLOW region (water/flow.hpp) as its grid of wet cells, and each
// WATERFALL's sheet as a curtain along its ballistic path. Everything is built on the CPU from
// the one query (`water::sample`) and the flow's own cells and sheets, each frame, so the drawn
// water is where the simulation's is.
//
// - THE SURFACE: the mesh's own slope (a river falling down its bed, a flood's front), and the
//   ripples a current carries: a few short waves read at the point moved back along the current
//   by a phase of a cycle, in two phases half a cycle apart, each weighed by how far it is from
//   its own reset (a FLOW MAP in two phases: the pattern runs downstream at the water's own
//   speed, fastest mid-stream, and never stretches); rougher where the water runs faster.
// - FOAM: where the water runs fast and shallow, where the flow is supercritical (a Froude number
//   over one: white water), and round where a sheet lands; drawn as lace (a pattern carried by
//   the same flow map, cut to the share), never a white sheet.
// - THE CURTAIN: a ribbon along each sheet's path from the lip to where it lands, as wide as the
//   lip, aerated white with streaks running down it at the sheet's speed.
// - THE MIST AND THE SPRAY: births for the particle pool (render/particles.hpp) where each sheet
//   lands (`waterfall_spray`) and where a splash goes through the surface (`splash_spray`), drawn
//   off a `core::Rng` the caller keeps, so the picture is the same on every machine.
// - THE LIGHT is the still water's (render/wgsl/water_light.wgsl): the mirror, the water seen
//   into with the body's optics, the glitter, and the foam over it.
//
// ge:summary Moving water drawn: river ribbons, flow grids, waterfall curtains, flow maps, foam
// ge:keywords render water river stream channel flow flow-map two-phase ripples foam lace
// ge:keywords waterfall curtain sheet mist spray white-water froude build_water_streams
// ge:keywords prepare_water_streams waterfall_spray splash_spray entry_spray jet_spray crown
// ge:keywords landing-rings fine-drops streak
// ge:skill render water
// ge:test tests/render_water_stream_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "core/prng.hpp"
#include "render/particles.hpp"
#include "render/water.hpp"
#include "water/entry.hpp"
#include "water/float.hpp"
#include "water/world.hpp"

namespace ge::render {

inline constexpr int kStreamBodies = 64;  // bodies whose optics a frame's streams read

// One vertex of moving water, as water_stream.wgsl reads it.
struct StreamVertex {
  float p[3];   // world m
  float foam;   // the surface's foam share, 0..1; a curtain's distance across it, m
  float v[2];   // the surface's current, m/s; a curtain's speed down it and 0
  float along;  // a curtain's distance down its path from the lip, m; the surface's depth, m
  float tag;    // the body's index times 2, plus 1 on a curtain
};
static_assert(sizeof(StreamVertex) == 32, "match water_stream.wgsl's vertex");

struct StreamMesh {
  std::vector<StreamVertex> vertices;
  std::vector<uint32_t> indices;
};

// The ribbons, the grids and the curtains of every channel and flow body in `world` at `t`
// (bodies past kStreamBodies are left out). A channel's ribbon has a row every `step` m.
void build_water_streams(const water::World& world, double t, StreamMesh& out, double step = 1.0);

// The particle births of the sheets landing over `dt` s: a fine mist and heavier spray, their
// number by the discharge.
void waterfall_spray(const water::Flow& flow, double dt, core::Rng& rng,
                     std::vector<Particle>& out);
// How a splash's drops look: their number's share, size (m), opacity, whiteness and the colour it
// reflects, the share drawn as a soft round drop (Particle::glow) and the streak of motion drawn
// (s). The defaults are bright white flecks.
struct SprayLook {
  double share = 1;
  double size = 0.06;
  double opacity = 0.8;
  double albedo = 0.95;
  float tint[3] = {1.0f, 1.0f, 1.0f};
  double glow = 0;
  double streak = 0.04;
};
// A splash's spray: drops thrown up and out by its speed and size, as `look` draws them.
void splash_spray(const water::Splash& splash, core::Rng& rng, std::vector<Particle>& out,
                  const SprayLook& look = {});
// THE SPRAY OF A BODY THROUGH THE SURFACE (water/entry.hpp, docs/water.md § Wakes). A real
// splash throws water as a thin crown sheet off the crater's rim that tears into drops of a few
// millimetres, then the jet's column up the middle; the drops fall back within a second and
// dimple the water where they land, round a patch of white churn (water.wgsl). So the spray is
// many FINE drops (kSprayDropM across at most: a millimetre drop drawn a pixel wide and fainter,
// particles.wgsl), each streaked by its motion and gone as it comes back down; never puffs that
// hang in the air. Going in: the crown off the rim, steep and the fastest highest, taller and
// flung on ahead when the body came in moving across, and a faint mist; coming out, the curtain
// falling off it. With `landed`, every few drops' ring where it comes down (at most
// kSprayRingsMost, each a small sharp-edged ring of kSprayRingM set off at its landing), for the
// caller to add to the water's wakes.
inline constexpr double kSprayDropM = 0.02;    // the largest drop drawn, m
inline constexpr double kSprayStreak = 0.03;   // s of a drop's motion drawn as its streak
inline constexpr size_t kSprayRingsMost = 24;  // landing rings off one splash
inline constexpr double kSprayRingM = 0.03;    // a landing drop's ring's source, m
inline constexpr double kSprayRingM3 = 4e-5;   // its volume for a kSprayDropM drop, m^3
inline constexpr double kSprayRingLife = 2.5;  // s
void entry_spray(const water::Entry& entry, core::Rng& rng, std::vector<Particle>& out,
                 std::vector<water::Ring>* landed = nullptr);
// The jet the closing crater throws up its middle, `entry.jet_at` s after it went in.
void jet_spray(const water::Entry& entry, core::Rng& rng, std::vector<Particle>& out,
               std::vector<water::Ring>* landed = nullptr);

// This frame's moving water uploaded (`mesh` from `build_water_streams` over `world`), drawn by
// encode_water's "water" pass after the still bodies.
void prepare_water_streams(gpu::Device& device, Water& water, const StreamMesh& mesh,
                           const water::World& world);

}  // namespace ge::render
