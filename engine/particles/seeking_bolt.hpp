// LIGHTNING THAT FINDS ITS MARK (`ge::particles`, docs/rendering.md § Seeking bolts): a shock
// weapon, a charged creature or a broken machine throws a few bolts at once, and each looks for
// something to strike, holds on to it, and looks again. This is the look of it: which place each
// bolt ends at. Whom it harms is the game's own rule.
//
// - THE MARKS (`seek_bolts`): a bolt ends on somebody, on a face of the world, or in open air. A
//   free one sends lines out until something answers, by the source's kind (`BoltProbe`): a cone
//   round a gun's aim, the ground about a creature, the surroundings of a machine's spot, where the
//   air will do. It keeps a face for a while, creeping along it if asked, and gives it up when that
//   is out of reach, off the aim or cut off. Foes take bolts from the world every `look_every_s`:
//   those close, ahead and in clear view share them out by distance, no foe with two.
// - THE LINE it takes there: `draw_bolt` (particles/bolt_line.hpp), off `bolt_dice`.
//
// Lengths are in the caller's own unit (the defaults are metres), up is +y, seconds and radians.
// Presentation only: a `Seeker` is one source's memory from frame to frame, its randomness its own
// seeded stream, so the same frames give the same bolts. It never allocates.
//
// ge:summary Seeking lightning: each bolt finds a foe, a wall or the ground, holds on, lets go
// ge:keywords particles lightning tesla shock-weapon seeking-bolt chain-lightning arc fork
// ge:keywords seek_bolts bolt_dice seeker probe creep mark weapon-effect
// ge:skill render
// ge:test tests/particles_seeking_bolt_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>

#include "core/prng.hpp"
#include "particles/seek_law.hpp"

namespace ge::particles {

struct SeekHit {
  double fraction = 1;  // of the way done; 1: nothing met
  double normal[3] = {0, 1, 0};
  bool open = false;  // what it met is no surface to strike (a sky)
};
// The world's answer along a line, bodies left out.
using SeekTrace = std::function<SeekHit(const double from[3], const double to[3])>;

struct SeekFoe {
  uint32_t id = 0;
  double at[3]{};
};

// A source this frame. The foes are the ones it may strike: alive and of another side.
struct SeekSource {
  double from[3]{};           // where the bolts leave
  double bearer[3]{};         // where it looks from (a body's place)
  double aim[3] = {0, 0, 1};  // unit; or, for `BoltProbe::around`, toward the spot
  double spot[3]{};           // the spot, for `around`
  std::span<const SeekFoe> foes;
};

enum class MarkKind : uint8_t { none, foe, wall, air };
struct BoltMark {
  MarkKind kind = MarkKind::none;
  uint32_t foe = 0;              // the foe's id
  double at[3]{};                // where the bolt ends this frame
  double normal[3] = {0, 1, 0};  // a wall's
  double found_s = 0, until_s = 0;
  double creep[3]{};    // what its end has still to slide at `found_s`
  double settled[3]{};  // and where that takes it
  uint32_t serial = 0;  // counts the marks this bolt has found
  bool fresh = false;   // found this frame (a glow on the wall, a snap)
};

struct Seeker {
  std::array<BoltMark, kMaxBolts> marks{};
  core::Rng rng{1};
  uint32_t seed = 1;
  double looked_s = -1e30;
};
Seeker make_seeker(uint32_t seed);

// This frame's marks at `now_s`: the first `law.bolts` of `seeker.marks`.
void seek_bolts(const SeekLaw& law, const SeekSource& source, const SeekTrace& trace, double now_s,
                Seeker& seeker);

// The dice of bolt `row` on its mark: its bends are the same until it finds another. `strand`
// parts several lines of one bolt.
uint32_t bolt_dice(const Seeker& seeker, int row, int strand = 0);

}  // namespace ge::particles
