// THE SOFT SHADE UNDER WHAT MOVES: a dim blot on the ground under a body, fainter the higher the
// body is over it, so a figure stands on its floor and a jump is seen to leave it, on any level and
// with no light to cast a shadow.
//
// - WHAT CASTS ONE (`ShadeBody`): a body hands in its parts (`ShadePart`: a foot, a trunk, or one
//   for the whole of it), each of a KIND the law describes (`ShadeKind`): how large, how dark at
//   most, at which height it begins to pale and over how much more it is gone, and between which
//   distances from the eye it comes and goes. Near the eye a figure has its feet and its trunk; far
//   off one blot does (`kFootShade`, `kTrunkShade`, `kFarShade` of `figure_shades`), and between
//   they cross over, so there is no moment when the one becomes the other.
// - WHAT IT FALLS ON (`ShadeWorld`): the level's answer to "what ground is under this point" and
//   "lay this blot". `receivers_world` gives both for a level's triangles (receivers.hpp); a game
//   whose maps have a cutter of their own hands that in.
// - LAID ON UNEVEN GROUND by `receivers_world`: straight down, onto every face that looks up under
//   the blot and is not wholly under others, each corner of it as dark as the part's height over
//   THAT corner makes it. So on stairs a foot darkens its own step and hardly the next, the blot
//   runs over the nose with no gap, and nothing climbs a wall.
// - THE BUDGET (`ShadeLaw::most_verts`): the bodies nearest the eye are laid first; what no longer
//   fits is left out whole and counted.
//
// The picture is dimmed: what is there times (1 - `shade_mask` x the corner's `dark`), drawn over
// the ground and under what glows, writing no depth. Nothing allocates once a set has grown to its
// level's need. Off unless a game calls it.
//
// ge:summary Soft shades under moving bodies: by height and distance, laid over steps, a budget
// ge:keywords detail shade shadow blob blob-shadow contact-shadow feet foot trunk ground stairs
// ge:keywords height distance crossfade budget lay_shades shade_strength figure_shades shade_mask
// ge:keywords receivers_world ShadeWorld
// ge:skill detail
// ge:test tests/detail_shades_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "detail/receivers.hpp"

namespace ge::detail {

// Where between two distances something comes, and between which two it goes again, m.
struct ShadeSpan {
  double come = 0, whole = 0;  // nothing nearer than `come`, all from `whole`
  double wane = 1e9, gone = 1e9;
};

struct ShadeKind {
  double half_m = 0.45;       // half its side
  double most = 0.5;          // how dark at most, 0..1
  double pale_from_m = 0.15;  // the height over the ground where a full dark begins to pale
  double pale_over_m = 2.4;   // and over how much more it is gone
  ShadeSpan seen;             // from the eye
  bool foot = false;          // the mask: longer than wide, or round
};
// How dark a part of kind `k` makes the ground `height_m` under it, `away_m` from the eye. The full
// dark is worked out first and then held to `most`: a low cap keeps a shade even for a while
// before it pales.
double shade_strength(const ShadeKind& k, double height_m, double away_m);

struct ShadeLaw {
  std::vector<ShadeKind> kinds;  // a part's `kind` is its place here
  double reach_m = 2.5;          // how far under a part (or a body) ground is looked for
  double lift_m = 0.001;         // laid this far off the ground
  uint32_t most_verts = 6000;    // a frame's
};
enum FigureShade : uint8_t { kFootShade, kTrunkShade, kFarShade };
// The law of a person's figure `tall_m` high, its kinds by FigureShade: a foot's part is put at the
// ankle, the trunk's and the far one at the waist.
ShadeLaw figure_shades(double tall_m = 1.8);

struct ShadePart {
  Vec3 at{0, 0, 0};     // world, m
  double turn_rad = 0;  // its way ahead seen from above: 0 along +z, clockwise
  uint8_t kind = 0;
  double times = 1;  // a game's own share (a part half in a mist, a wider body's paler)
  double scale = 1;  // times the kind's size
};

struct ShadeBody {
  Vec3 at{0, 0, 0};  // what the eye's distance is measured to
  std::span<const ShadePart> parts;
  // True: one ground is looked for, under `at`, and holds for every part. False: each part finds
  // its own, so a foot on the next step up shades that step.
  bool one_ground = false;
};

// A part's blot over the ground found under it.
struct ShadeSpot {
  Vec3 ground{0, 0, 0};  // under the part, at the ground's height, lifted
  Vec3 normal{0, 1, 0};  // the ground's
  Vec3 from{0, 0, 0};    // the part
  double half_m = 0;
  double turn_rad = 0;
  double strength = 0;  // on the ground found
  double times = 1;     // of it, all but the height's part (the distance and the game's own)
  const ShadeKind* kind = nullptr;
  uint32_t body = 0, part = 0;  // as handed in
};

struct ShadeVertex {
  Vec3 pos{0, 0, 0};
  double u = 0, v = 0;  // across the mask, 0..1: v toward the part's back
  double dark = 0;      // 0..1
};

struct ShadeWorld {
  void* ctx = nullptr;
  // The ground at most `reach_m` straight under `from`: its point and normal; false when none.
  bool (*ground)(void* ctx, const Vec3& from, double reach_m, Vec3* at, Vec3* normal) = nullptr;
  // `spot` laid: its triangles, three vertices each, put after what `out` holds.
  void (*lay)(void* ctx, const ShadeLaw& law, const ShadeSpot& spot,
              std::vector<ShadeVertex>& out) = nullptr;
};

// A level's triangles as a ShadeWorld; the struct must outlive the world made of it.
struct ShadeReceivers {
  const Receivers* receivers = nullptr;
  ReceiverScratch scratch, scratch_up;
  std::vector<Vec3> loop, next;
};
ShadeWorld receivers_world(ShadeReceivers& r);

struct Shades {
  struct Laid {
    uint8_t kind = 0;
    uint32_t body = 0;
    uint32_t start = 0, count = 0;  // in `verts`
  };
  std::vector<ShadeVertex> verts;
  std::vector<Laid> laid;
  uint32_t left_out = 0;                           // blots past the budget
  std::vector<std::pair<double, uint32_t>> order;  // scratch: the bodies by distance
};
// This frame's shades of `bodies` for an eye at `eye`, in place of the last frame's.
void lay_shades(Shades& out, const ShadeLaw& law, const ShadeWorld& world, const Vec3& eye,
                std::span<const ShadeBody> bodies);

// How much of the dark falls at (u, v), 0..1: a soft blot, nothing at the square's edge.
double shade_mask(bool foot, double u, double v);

}  // namespace ge::detail
