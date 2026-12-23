// A STRAND: what a moving thing leaves behind it in the air, as one unbroken thread of gas. A
// rocket's smoke, a grenade's, the glow a plasma ball draws after it, the line a nail boils out of
// the air, the bubbles of anything under water: all are the same thing, a line of NODES laid down
// where the thing was and when, and a LOOK saying what the gas there does as it ages.
//
// Nothing is a puff. Between two nodes lies a length of gas whose thickness across is a bell and
// whose ends meet the next length's exactly, so a trail has no beads however few nodes it has, how
// near it is or how it bends (render/strands.wgsl). A node is written once; its drift, its spread,
// its breaking up and its going are the shader's, off its age.
//
// `strand_place` and `strand_width` are those two motions on the CPU, for tests and for a game that
// wants to know where its smoke is.
//
// ge:summary Trails as one thread of gas: the looks (rocket, grenade, plasma, nail...) and the node
// ge:keywords render strand trail rocket-trail smoke-trail grenade plasma blaster nail rail vapour
// ge:keywords contrail wisp barrel-smoke bubbles strand_looks strand_look strand-node
// ge:keywords fuse fizz burning-fuse pipe-bomb
// ge:skill render
// ge:test tests/render_strand_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace ge::render {

struct StrandLook {
  std::string_view id;
  float spacing_m = 0.35f;  // between nodes: a bend shorter than this is cut
  float life_s = 1.2f;
  float width_m = 0.05f;   // the bell's width (its standard deviation) as it is laid
  float spread_m = 0.16f;  // what it gains by a second, growing as a root of the age
  float thick = 2.0f;      // optical depth through the middle as it is laid: it thins as it widens
  float keep = 0.25f;      // the share of its life before it starts to go
  float rise_mps = 0.35f;  // what hot gas comes to
  float wander_m = 0.12f;  // how far eddies carry it in a second
  float kick_mps = 0;      // thrown back along the way it was laid (an exhaust)
  float broken = 0.9f;     // 0 a smooth jet, 1 torn into billows
  float albedo[3] = {0.7f, 0.68f, 0.65f};
  float glow[3] = {0, 0, 0};  // what shines in it
  float glow_keys = 0;        // times a lit white face; 0 none
  float glow_s = 0.1f;        // fading by a factor e in this
  float glow_m = 0.04f;       // the glow's own width
  bool burns = false;         // the glow cools through orange and red; else it keeps its hue
  float coil_m = 0;           // a bright line wound round the thread, out to this; 0 none
  float coil_turn_m = 0.4f;   // a turn of it, along the thread
  uint32_t bubbles = 2;       // left a node under water, one ball each
  uint32_t fizz = 0;  // sparks spat from the thing itself as long as it is laid, never under
                      // water; at most kStrandFizz, in the glow's own colour
  float rest_s = 0;   // > 0: a thing lying still leaves a node this often, and smokes on
  // SMOKE THAT SEEPS from a thing that may stand still (a hot barrel): a node every `every_s`
  // wherever it is, so what has left it climbs, curls and spreads instead of being drawn out as one
  // line. It leaves at the thing's own pace, and past about `stir_mps` it is stirred into nothing.
  float every_s = 0;   // 0: a node every `spacing_m`
  float stir_mps = 0;  // 0: as thick however fast it was laid
};
inline constexpr uint32_t kStrandFizz = 14;

// Every look: rocket, grenade, plasma, bolt, nail, pellet, rail, ember, wisp, venom, void, fire,
// fuse.
std::span<const StrandLook> strand_looks();
const StrandLook* strand_look(std::string_view id);  // null when there is none

// A node as the GPU holds it (render/strands.wgsl's Node).
struct GpuStrandNode {
  float at[3], born;  // born on the ring's own clock
  float light[3];     // on a white face there, times pi
  uint32_t kind;      // the look's index; kStrandWet
  float drift[3];     // m/s, as it was laid: thrown back by an exhaust, or a seeping thing's own
  float along;        // m from the strand's start
  uint32_t prev;      // the node before's serial number, kStrandNone at the start
  uint32_t serial;    // its own, so a node written over is known for what it is
  uint32_t seed;
  uint32_t tint;  // 0xRRGGBB in place of the look's glow; 0 the look's own
};
static_assert(sizeof(GpuStrandNode) == 64);
inline constexpr uint32_t kStrandNone = 0xffffffffu;
inline constexpr uint32_t kStrandWet = 256u;

// The bell's width at `age` s, m.
float strand_width(const StrandLook& look, float age);
// The share of its smoke left in the gas of a node laid at `drift`, 0..1 (StrandLook::stir_mps).
float strand_stirred(const StrandLook& look, const float drift[3]);
// Where the gas of a node is at `age` s, with no blast near it.
void strand_place(const StrandLook& look, const GpuStrandNode& n, float age, float out[3]);

}  // namespace ge::render
