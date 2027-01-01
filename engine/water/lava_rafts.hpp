// THE LAVA'S RAFTS (docs/liquids.md § The living crust): what floats on a lake of melt and how it
// moves. The melt turns over slowly in cells: it wells up along rifts, spreads, and goes down where
// two spreading sheets meet. Its skin cools into RAFTS, solid plates carried on it, and every raft
// is a body of its own: it is born small in open melt, grows until it meets its neighbours, is
// shouldered and turned by them, ages from red-hot skin to black rock, and in the end tips, takes
// melt over one edge and goes under. Between them gas comes up: BUBBLES that swell under the skin
// and burst, throwing DROPS that fall back and leave hot splats.
//
// ONE TILE FOR EVERY POOL. The rafts live on a square tile of kRaftTile metres whose edges join
// (a raft leaving on the right comes in on the left), and a renderer lays that tile over every
// body of lava, as far as it reaches. So the cost is one tile's whatever the map holds, nothing
// depends on where the eye is, and no edge is ever seen. A body moves the tile by its own offset.
//
// THE MOTION is a viscous one: no raft has a momentum worth keeping, so each takes the melt's
// velocity under it within a third of a second, plus what its neighbours push it by.
//
// WHAT ENTERS (`touch_lava`): a leg wading shoves the rafts aside and drags them along, a plunge
// throws them out from its point and breaks the ones it hits into pieces.
//
// For the renderer a step also leaves STAMPS (`LavaStamp`): where the melt was laid bare, heated or
// struck since the last one, written into its heat map. For the lamps, `lava_level` says how
// brightly the lake glows round a point now against its mean over time (open melt and bursts), so
// the light on the walls moves with the surface.
//
// Deterministic: the same spec, seed, steps and touches give the same rafts to the bit.
//
// ge:summary Lava's crust as moving rafts on a turning melt: birth, contact, sinking, bubbles
// ge:keywords lava crust raft plate rift upwelling convection founder sink bubble burst spatter
// ge:keywords viscous-flow torus tile lava_rafts step_lava touch_lava lava_level lava_stamp pulse
// ge:skill water
// ge:test tests/water_lava_rafts_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "core/prng.hpp"

namespace ge::water {

inline constexpr double kRaftTile = 51.2;      // m: the tile's side
inline constexpr int kRaftsMost = 2048;        // the rafts a tile holds at most
inline constexpr double kRaftStep = 1.0 / 30;  // s: one step
inline constexpr int kMeltSide = 64;           // the melt's velocity grid's points a side
inline constexpr int kGlowSide = 16;           // the glow level's cells a side
inline constexpr int kLavaDropsMost = 1024;    // the drops in the air at most
inline constexpr int kLavaBubblesMost = 96;    // the bubbles swelling at most
inline constexpr double kLavaGravity = 9.81;   // m/s^2: what brings a drop down

struct RaftSpec {
  double plate = 1.6;   // m: a grown raft's width, about
  double cover = 0.62;  // the share of the tile the rafts cover
  double speed = 0.2;   // m/s: the melt's (its root mean square)
  double life = 50;     // s: how long a raft floats, about
  double temper = 1;    // how much gas comes up: 0 none, 1 a lively lake
  uint32_t seed = 1;
};

struct Raft {
  double x = 0, z = 0;    // m: on the tile, 0..kRaftTile
  double vx = 0, vz = 0;  // m/s
  double angle = 0;       // rad: how far it has turned
  double spin = 0;        // rad/s
  double r = 0;           // m: its radius now
  double grown = 0;       // m: the radius it grows to with room
  double age = 0;         // s
  double sink = 0;        // 0 afloat; 0..1 going under
  double sink_dir = 0;    // rad: the edge that goes first (in the raft's own frame)
  double squeeze = 0;     // how hard its neighbours press it (smoothed)
  double heat = 0;        // 0..1: heated through by a hit, cooling
  uint32_t id = 0;        // its own for life: its shape and its marks
};

struct LavaBubble {
  double x = 0, z = 0;
  double born = 0;   // s: the lake's clock
  double swell = 1;  // s: how long it swells before it bursts
  double size = 0;   // m: its radius as it bursts
  uint32_t seed = 0;
};

// A drop thrown at `t0` from (x, 0, z): p = p0 + v t - g t^2 / 2, down again at `down`.
struct LavaDrop {
  double x = 0, z = 0;
  double vx = 0, vy = 0, vz = 0;
  double t0 = 0, down = 0;  // s: the lake's clock
  double size = 0;          // m: its radius
  double splat = 0;         // m: the radius of what it leaves where it lands; 0: nothing seen
  uint32_t seed = 0;
};

struct LavaStamp {
  double x = 0, z = 0, radius = 0;  // m
  double heat = 0;                  // 0..1: the melt under it made at least this hot
  double push = 0;                  // m/s: the surface struck down (< 0) or thrown up
};

// Something the lake did that an ear hears (water/lava_sound.hpp).
struct LavaEvent {
  enum class Kind : uint8_t { burst, crack, plunge };
  Kind kind = Kind::burst;
  double x = 0, z = 0;  // m: on the tile
  double size = 0;      // m: a bubble's radius, a broken raft's, a body's
  uint32_t seed = 0;
};
inline constexpr int64_t kLavaEventsKept = 32;

struct LavaLake {
  RaftSpec spec;
  core::Rng rng{1};
  double t = 0;  // s: its clock
  int64_t steps = 0;
  uint32_t next_id = 1;
  double births = 0, bubbles_due = 0, blasts_due = 0;
  double covered = 0;  // the share the rafts cover now
  std::vector<Raft> rafts;
  std::vector<LavaBubble> bubbles;
  std::vector<LavaDrop> drops;
  std::vector<LavaStamp> stamps;  // since they were last taken (the renderer clears them)
  // The newest events, number `n` (from 0) at n % kLavaEventsKept, and how many there have been.
  std::array<LavaEvent, static_cast<size_t>(kLavaEventsKept)> events{};
  int64_t happened = 0;
  // The melt on the grid's points: x and z velocity (m/s), its divergence (1/s: > 0 welling up).
  std::array<std::array<float, 3>, static_cast<size_t>(kMeltSide) * kMeltSide> melt{};
  double swell_rms = 1;  // 1/s: the divergence's root mean square
  // The glow over its mean, a cell of kRaftTile / kGlowSide.
  std::array<double, static_cast<size_t>(kGlowSide) * kGlowSide> glow{};
  // The rafts by cell (after every step): cell c holds order[start[c]] .. order[start[c + 1]].
  int cells = 1;
  std::vector<int> start, order;
  bool touched = false;  // a touch has moved or broken rafts since they were last sorted
};

// A lake in its stride: rafts of every age laid out and settled.
LavaLake make_lava(const RaftSpec& spec);
// One step of kRaftStep seconds.
void step_lava(LavaLake& lake);

// The melt's velocity (m/s) and divergence (1/s) at a point of the tile.
std::array<double, 3> melt_at(const LavaLake& lake, double x, double z);
// `a - b` the short way round the tile.
double tile_gap(double a, double b);
double tile_wrap(double a);

// Something in the lava at (x, z), `radius` m wide, moving at (vx, vz): the rafts within it are
// shoved aside and dragged. `strength` 0..1 how deep it is in; `hit` a blow (a plunge, a blast):
// the rafts thrown out from the point and the ones it lands on broken.
struct LavaTouch {
  double x = 0, z = 0;
  double vx = 0, vz = 0;
  double radius = 0.3;
  double strength = 1;
  bool hit = false;
};
void touch_lava(LavaLake& lake, const LavaTouch& touch);

// How brightly the lake glows within `radius` m of (x, z) now, against its mean over time (1):
// 0.5 crusted over, 2 open or bursting. Changes over tenths of a second, never at once.
double lava_level(const LavaLake& lake, double x, double z, double radius);

}  // namespace ge::water
