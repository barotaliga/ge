// RINGS ROUND A WADER: a body that stands in a liquid with its head out of it marks the surface,
// for a game whose liquids are drawn flat (a surface that is simulated takes water/wake.hpp's
// rings instead, which are waves).
//
// - WHO WADES (`Wader`): the liquid's surface lies between its soles and its head. The game's own
//   liquids answer (`WadeWater`).
// - A RING THAT STAYS WITH IT (`WadeLaw::with`): one flat square round the body, its picture
//   swelling and brightening on the clock. Every such ring keeps the same time.
// - RINGS LEFT BEHIND (`WadeLaw::left`): one on stepping in, one for every so far waded and now and
//   then while it stands; each stays where it was made, grows, thins out (straight in time, then
//   squared) and is gone. They live in a fixed pool, the oldest given up first, so a crowd in a
//   ford costs no more than the pool.
// A game takes either or both; a law with neither draws nothing.
//
// What comes out (`wade_quads`) are squares lying level on the liquid, for the game to blend over
// it: white at `light` by `cover` times the picture's. `ring_mask` is a picture for the ones left.
//
// ge:summary Rings round a wader on a flat liquid: one that stays with it, and rings left behind
// ge:keywords detail wade wader wading ripple ripples ring rings water liquid surface feet swell
// ge:keywords step_wading wade_quads ring_mask WadeWater
// ge:skill detail water
// ge:test tests/detail_wading_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "detail/vec.hpp"

namespace ge::detail {

struct Wader {
  uint64_t key = 0;  // this body, the same every frame
  Vec3 soles{0, 0, 0}, head{0, 0, 0};
};

// The game's liquids: the height of the surface met going down from `head` to `soles`; false when
// there is none between them (dry, or the head is under).
struct WadeWater {
  const void* ctx = nullptr;
  bool (*surface)(const void* ctx, const Vec3& head, const Vec3& soles, double* y) = nullptr;
};

// mean + swing x sin(clock / period + ahead), the clock in turns.
struct Swell {
  double mean = 1, swing = 0, period_s = 1, ahead = 0;
};
double swell_at(const Swell& s, double now_s);

struct WadeLaw {
  struct With {
    double half_m = 0;   // half the square's side; 0: no ring stays with a body
    Swell size, light;   // the picture's size in the square, and its brightness
    double cover = 1;    // of the picture's own
    uint32_t most = 16;  // the most of them a frame, first come
  } with;
  struct Left {
    double life_s = 2.2;                  // 0: none is left behind
    double every_m = 0.5, every_s = 1.4;  // one each so far waded, and each so long in one place
    double from_m = 0.2, to_m = 1.1;      // half its side when made and when gone
    double light = 1, cover = 0.5;
  } left;
};

struct WadeRings {
  struct Left {
    Vec3 at{0, 0, 0};
    double born = 0;
    uint32_t serial = 0;  // 0: a free slot
  };
  struct Known {
    uint64_t key = 0;
    Vec3 at{0, 0, 0};    // on the surface
    Vec3 last{0, 0, 0};  // where it left its last ring
    double last_s = 0;
    uint64_t frame = 0;
  };
  std::vector<Left> pool;
  std::vector<Known> known;  // who wades now, in the order they stepped in
  uint32_t serial = 0;
  uint64_t frame = 0;
  double now_s = 0;
};
// `most` rings left at once. Also forgets everyone (a new level).
void reset_wading(WadeRings& rings, uint32_t most = 128);
// Who wades at `now_s`, and the rings they leave. A clock gone back starts anew.
void step_wading(WadeRings& rings, const WadeLaw& law, const WadeWater& water,
                 std::span<const Wader> bodies, double now_s);

struct WadeQuad {
  Vec3 at{0, 0, 0};  // its middle, on the surface
  double half_m = 0;
  double picture = 1;  // the picture's size in the square (what passes the edge is not drawn)
  double light = 1, cover = 1;
  uint32_t variant = 0;  // a ring's own number, for its mask
  bool stays = false;    // the one that stays with a body
};
// The squares to draw as of the last step, put after what `out` holds.
void wade_quads(const WadeRings& rings, const WadeLaw& law, std::vector<WadeQuad>& out);

// How much of a left ring's picture covers (u, v), 0..1: a thin crest and a fainter one inside it,
// broken unevenly round; nothing at the square's edge.
double ring_mask(uint32_t variant, double u, double v);

}  // namespace ge::detail
