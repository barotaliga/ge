// THE ACID (docs/liquids.md § The acid): a slime (render/liquid.hpp's LiquidKind::slime) as a
// thick liquid that moves by itself and eats what goes into it. A game changes nothing to have it:
// it is what a slime body of `Liquids` is drawn with, driven by the waders and plunges the game
// already hands `wade_liquids` and `plunge_liquid`, and by any contact it notes itself
// (`Liquids::contacts`, water/contacts.hpp), which can say what the thing is made of.
//
// - THE FIELD (slime_field.wgsl): kSlimeSide x kSlimeSide cells of kSlimeCell m round the eye, a
//   level of slime each for the kSlimeFields nearest on the screen (one off it stands still): how
//   high the surface stands, how it flows, and what it carries: the reaction, the froth, the
//   marbling, what it dissolved. It steps at a fixed kSlimeTick whatever the frame rate, so it
//   moves the same everywhere and a run repeats; a clock that jumps lays it anew and runs it up
//   kSlimeWarm steps, so a single picture looks as a running one does.
// - A CONTACT pushes the surface, drags it along and boils it: `slime_push` turns one into the
//   step's numbers. The first touch bites hardest (water/contacts.hpp's `bite_after`).
// - THE DOMES: fat bubbles of gas rise at vents fixed in the pool, swell, thin and burst, kicking
//   the field where they do. They are kept on the CPU (`SlimeDome`), so a burst can be heard and
//   thrown as drops: `Slime::bursts` holds this frame's.
//
// ge:summary The acid: slime as a flowing, reacting field round the eye, its domes and its passes
// ge:keywords render slime acid field simulation reaction froth stain dome bubble burst vents
// ge:keywords contacts slime_push step_slime create_slime prepare_slime encode_slime fixed-tick
// ge:skill render water
// ge:test tests/render_slime_field_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "core/prng.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/frame.hpp"
#include "render/particles.hpp"
#include "water/contacts.hpp"

namespace ge::render {

struct Liquids;
struct SlimeLook;

inline constexpr uint32_t kSlimeSide = 384;         // the field's cells a side
inline constexpr double kSlimeCell = 0.05;          // m: a cell (19.2 m across)
inline constexpr int kSlimeFields = 3;              // levels with a field of their own
inline constexpr double kSlimeTick = 1.0 / 60;      // s: a step
inline constexpr double kSlimeWideTick = 1.0 / 30;  // s: one far off, or a late frame's
inline constexpr double kSlimeFar = 8;              // m: from here a step is a wide one
inline constexpr double kSlimeWarmTick = 1.0 / 24;  // s: a warm-up's step
inline constexpr int kSlimeSteps = 3;               // steps a frame, at most (behind that it slows)
inline constexpr int kSlimeWarm = 24;               // steps a field laid anew is run up
inline constexpr int kSlimeContacts = 24;           // contacts a step takes (the strongest)
inline constexpr int kSlimeDomes = 16;              // domes a field holds

// wgsl/slime_types.wgsl's `SlimeStep` and `SlimeView`.
struct SlimeStepGpu {
  float window[4], was[4], flow[4], fade[4], info[4];
  float at[kSlimeContacts][4], move[kSlimeContacts][4], give[kSlimeContacts][4];
};
struct SlimeViewGpu {
  float window[4], info[4];
  float dome[kSlimeDomes][4], skin[kSlimeDomes][4];
};

// One contact as a step takes it (SlimeStepGpu's rows `at`, `move` and `give`).
struct SlimePush {
  float at[4] = {}, move[4] = {}, give[4] = {};
  double weight = 0;  // how much it does: the weakest are left out of a full step
};
// `c` acting on the acid: a thing that has an id drags and boils it while it is in; its first frame
// and an event hit the surface once as well (`first` gets that; its weight 0: it did not).
// `acid`: the look's (SlimeLook::acid).
SlimePush slime_push(const water::Contact& c, double acid, SlimePush& first);

// A bubble of gas at the surface.
struct SlimeDome {
  double x = 0, z = 0;  // m
  double radius = 0;    // m: full grown
  double born = 0;      // s, the field's clock
  double grow = 2;      // s: how long it swells before it bursts
  double hash = 0;
  bool burst = false;
};
struct SlimeBurst {
  double x = 0, y = 0, z = 0, radius = 0;  // m
};

struct SlimeField {
  int body = -1;          // the body it is laid for (-1: free); every body at its level reads it
  double level = 0;       // m
  bool drawn = false;     // this frame's: some body at its level is on the screen, or round the eye
  double far = 0;         // m: from the eye to the nearest of them
  double away = 0;        // s: since it was drawn; it stands still meanwhile
  int corner[2] = {};     // the window's corner, in cells
  int was[2] = {};        // before this frame's steps
  double clock = -1e300;  // s: the frame's clock it stands at
  double ran = 0;         // s: its own, which only runs on
  double owed = 0;        // s of the frame's clock not stepped yet
  int steps = 0;          // this frame's
  bool fresh = false;     // laid anew this frame
  uint32_t flip = 0;      // which of each pair holds the newest
  uint32_t first = 0;     // `flip` before this frame's steps
  double boil = 0;        // no reaction anywhere in it is above this: what the air over it asks
  core::Rng rng{1};
  double next_dome = 0;  // s, its own clock
  double ahead[2] = {};  // m: the place ahead of the eye its domes rise round
  std::vector<SlimeDome> domes;
  std::vector<SlimePush> waiting;  // hits a frame with no step left for the next
  std::array<wgpu::Texture, 2> flow, stuff;
  std::vector<wgpu::Buffer> uniforms;                  // a step each
  std::vector<std::array<wgpu::BindGroup, 2>> groups;  // a step's, by `flip`
  wgpu::Buffer view;
  std::array<wgpu::BindGroup, 2> read;
};

struct Slime {
  wgpu::BindGroupLayout step_layout, read_layout;
  wgpu::Sampler wrap;
  uint32_t p_step = 0, p_draw = 0, p_air = 0, p_under = 0;
  std::array<SlimeField, kSlimeFields> fields;
  std::vector<SlimeBurst> bursts;  // this frame's
  std::vector<SlimePush> once;     // the domes' kicks of the step being built
  double taken = -1e300;           // the contacts' frame last taken
  std::vector<int> field_of;       // each body's field (-1: a lava's, or too far down the list)
};

// The pipelines into the manifest (create_liquid calls it).
void create_slime(gpu::Device& device, gpu::PipelineSet& pipelines, Liquids& liquids,
                  const wgpu::BindGroupLayout& frame);
// This frame's fields placed round the eye and stepped up to `view.time_s` with the contacts noted
// at it (prepare_liquid calls it, once each body knows whether it is `seen` and before their
// uniforms are written). A level nothing on the screen shows takes no step: it stands still, and
// what a body did there has faded by the time it is seen again.
void prepare_slime(gpu::Device& device, Liquids& liquids, const FrameView& view);
// "liquid.field": the steps.
void encode_slime_field(const Liquids& liquids, const gpu::PipelineSet& pipelines,
                        FrameRecorder& rec, wgpu::CommandEncoder& encoder);
// THE DROPS the acid throws this frame, `dt` s long: a crown of them off each dome that burst, and
// spits off what it is eating, the fiercer the more. They fall back onto the level and lie there
// fading. `seed`: a frame's own, so a run repeats. Call it after prepare_liquid.
void slime_spatter(const Liquids& liquids, double dt, uint32_t seed, std::vector<Particle>& out);
// One drop of slime thrown from (x, y, z) at (vx, vy, vz) m/s, `size` m across.
Particle slime_drop(double x, double y, double z, double vx, double vy, double vz, double size,
                    double life_s);
// The field's group for body `index`'s draws (bind group 2 of the slime's pipelines).
const wgpu::BindGroup& slime_read(const Liquids& liquids, int index);

}  // namespace ge::render
