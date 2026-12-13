// THE BLOOD OF A BODY BURST APART (r_blood_gibs, the modern look's r_blood): every classic game's
// body that bursts into pieces throws its blood with them, and where that blood lands is worked out
// here once, the same for every game, from the burst alone; the game paints what it says (its
// marks, its specks) on the frames it says.
//
// - **How much** (`gib_litres`): a body holds about five litres and a burst one spills about half
//   of it at once: 2.5 litres at `amount` 1, growing as its square, so 2 throws 10 (more than any
//   body holds: the player asked for it).
// - **The blobs** (`gib_drops`): the blood leaves as kGibBlobs blobs a litre-amount, their volumes
//   drawn from a log-normal (median kBlobMedianMl, half of them within a factor of three of it),
//   then scaled so they add up to the litres. A share (kGushShare) GUSHES: slow blobs that leave
//   the body's middle at 0.5 to 2 m/s, mostly down, keeping a quarter of the burst's way, and pool
//   where the body burst; the rest are FLUNG out over
//   the whole sphere at 3 to 11 m/s, the smaller the faster (a blast tears small drops off
//   fastest), a third more up than down, each riding the burst's own `carry` (the pieces' mean
//   way: a rocket's push, a fall). A blob flies as a speck does, under gravity with a light drag
//   toward the still air (kBlobDrag), its path solved exactly over kStepS steps and each step's
//   line traced through the world; the first face it meets is where it LANDS, with the speed it
//   lands at. One that meets nothing in kFlyS is lost (a pit, the sky).
// - **Its stain** (`gib_splat`): a drop of diameter d striking at speed u spreads to a stain of
//   diameter d * 0.5 * Re^(1/4) (Re the drop's Reynolds number off the speed into the face, with
//   blood's density and thickness), clamped to kSplatMinM..kSplatMaxM; struck at an angle a off
//   the face it is that wide and width / sin(a) long, stretched along the way it slid on the face
//   (sin a held to kSlantMin and up). A stain on a floor (facing up past kFloorUp) of a blob of
//   kPoolMl or more pools: its volume spread kPoolFilmM thick. On a wall big stains RUN down it.
//   On a ceiling (facing down past kFloorUp) the blood hangs and DRIPS: one drop each kDripMl it
//   holds, at most kMostDrips, the first after 0.3 to 0.9 s, each later one longer after the last.
// - **The specks** (`gib_spray`): each blob drawn as a few specks thrown its way that live exactly
//   until it lands, with a fine mist at the burst and a spatter of small drops onto the floor under
//   it. The same burst and seed give the same blobs and specks.
//
// ge:summary The blood a body bursting apart throws: blobs, their flight, stains, pools, drips
// ge:keywords blood gibs r_blood_gibs gib-blood burst body-burst blood-volume litres splatter
// ge:keywords ballistic blood-spatter impact-angle stain-shape reynolds spread pool ceiling-drip
// ge:keywords wall-run gush gib_drops gib_splat gib_spray gib_litres gib_stick sticky-gib slide
// ge:skill render shooter detail
// ge:test tests/shooters_edge_gib_blood_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/app/gib_stick.hpp"

namespace shooters_edge::effects {

inline constexpr double kGibBlobs = 40;       // blobs a litre-amount (amount 1: 40)
inline constexpr double kBlobMedianMl = 6;    // a blob's volume, median, ml
inline constexpr double kGushShare = 0.45;    // the share of the blood that gushes and pools
inline constexpr double kBlobDrag = 0.35;     // 1/s, a blob's pull toward the still air
inline constexpr double kStepS = 1.0 / 30;    // the flight's traced steps
inline constexpr double kFlyS = 2.5;          // a blob that lands nowhere in this is lost
inline constexpr double kSplatMinM = 0.03;    // a stain's least width, m
inline constexpr double kSplatMaxM = 0.55;    // and most
inline constexpr double kSlantMin = 0.25;     // sin of the flattest landing a stain stretches to
inline constexpr double kFloorUp = 0.7;       // a face turned up (down) past this: floor (ceiling)
inline constexpr double kPoolMl = 4;          // a blob this big landing on a floor pools
inline constexpr double kPoolFilmM = 0.0015;  // a pool's depth, m
inline constexpr double kDripMl = 1.5;        // the blood a ceiling's drop carries, ml
inline constexpr int kMostDrips = 6;          // the drops one stain on a ceiling lets fall
inline constexpr double kGibGravity = 9.81;   // m/s^2, down -y

// The litres a burst throws at `amount` (r_blood_gibs, 0..2).
double gib_litres(double amount);

// A body burst apart: where its middle was (world m, y up), the way its pieces went on the whole
// (m/s), how much blood (r_blood_gibs) and the world's light there (1 as painted; < 0 not known).
struct GibBurst {
  double at[3] = {0, 0, 0};
  double carry[3] = {0, 0, 0};
  double amount = 1;
  double floor_y = -1e9;  // the floor under the burst (world y), for the spatter's specks
  float light[3] = {-1, -1, -1};
};

// The world a blob flies through: the first face the line from `a` to `b` meets, its share of the
// way there `frac` (0..1), its point and its normal (unit, facing the line's start); false: clear.
struct GibStrike {
  double frac = 1;
  double at[3] = {0, 0, 0};
  double normal[3] = {0, 1, 0};
};
struct GibWorld {
  void* ctx = nullptr;
  bool (*trace)(void* ctx, const double a[3], const double b[3], GibStrike* out) = nullptr;
};

enum class GibFace : uint8_t { floor, wall, ceiling };

// One blob: how it left and where it landed.
struct GibDrop {
  double from[3] = {0, 0, 0};
  double v[3] = {0, 0, 0};  // m/s as it left
  double volume_ml = 0;
  double diameter_m = 0;
  bool lands = false;
  double land_s = 0;  // s after the burst
  double at[3] = {0, 0, 0}, normal[3] = {0, 1, 0};
  double land_v[3] = {0, 0, 0};  // m/s as it landed
  GibFace face = GibFace::floor;
};

// The blobs of `b`, flown through `world` (null trace: nothing in their way).
void gib_drops(const GibBurst& b, uint32_t seed, const GibWorld& world, std::vector<GibDrop>& out);

// Where the blob is `s` s after it left (the flight's own law: gravity and drag, solved exactly).
void gib_drop_at(const GibDrop& d, double s, double out[3]);

// The stain a landed blob leaves.
struct GibSplat {
  double width_m = 0, length_m = 0;  // across, and along `along` (length >= width)
  double along[3] = {0, 0, 0};       // laid on the face, unit; zero: round
  bool pools = false;                // a floor's pool: `pool_m` across
  double pool_m = 0;
  bool runs = false;  // a wall's stain big enough to run down it
  int drips = 0;      // a ceiling's drops to let fall
};
GibSplat gib_splat(const GibDrop& d);

// When a ceiling stain's drop `k` (0..drips-1) falls, s after the blob landed, by `seed`.
double gib_drip_s(int k, uint32_t seed);

// The specks of the burst: each blob's few riding it until it lands, the mist and the spatter.
void gib_spray(const GibBurst& b, const std::vector<GibDrop>& drops, uint32_t seed,
               Particles* births);

}  // namespace shooters_edge::effects
