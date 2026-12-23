// LIGHTNING THAT FINDS ITS MARK (`ge::particles`, docs/rendering.md § Seeking bolts): a shock
// weapon, a charged creature or a broken machine throws a few bolts at once, and each looks for
// something to strike, holds on to it, and looks again. This is the look of it: which place each
// bolt ends at, and the crooked line it takes there. Whom it harms is the game's own rule.
//
// - THE MARKS (`seek_bolts`): every `look_every_s` the foes the game hands in are weighed: near
//   enough, ahead enough and in plain sight, the nearest first, one bolt each. A bolt with no foe
//   PROBES the world with a line, one of three ways (`BoltProbe`): a cone round the aim (a gun's),
//   the ground about its bearer (a creature's), or round the spot it aims at, ending in the air if
//   nothing is met (a machine's). It stays on what it found for a while, creeping along the face if
//   asked, and lets go when that is past its reach, off its aim or no longer in sight.
// - THE LINE (`draw_bolt`): the way there cut into equal lengths, each bend pushed aside, less so
//   toward the end. The shape is the DICE's alone, so a bolt keeps its bends while it holds one
//   mark, and `writhe` turns them slowly round the line so it lives without jumping. One that
//   struck somebody is whole to its end; one that found only a wall fades toward it and FORKS.
//
// Lengths are in the caller's own unit (the defaults are metres), up is +y, seconds and radians.
// Presentation only: a `Seeker` is one source's memory from frame to frame, its randomness its own
// seeded stream, so the same frames give the same bolts. No allocation once the vectors have grown.
//
// ge:summary Seeking lightning: bolts that find foes or walls and hold on; bends, forks, writhing
// ge:keywords particles lightning tesla shock-weapon seeking-bolt chain-lightning arc fork bend mark
// ge:keywords seek_bolts draw_bolt bolt_dice seeker probe creep writhe set_seek_knob weapon-effect
// ge:skill render
// ge:test tests/particles_seeking_bolt_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

#include "core/prng.hpp"

namespace ge::particles {

enum class BoltProbe : uint8_t { cone, below, around };

struct SeekLaw {
  float bolts = 4;  // at once (at most kMaxBolts)
  // Foes.
  float look_every_s = 0.2f;  // they are looked for this often
  float reach = 12;           // from the source
  float find_cos = 0.8f;      // this far off the aim at most, as the bearer sees it
  float share_foes = 0;       // 1: bolts left over double up on the foes found
  float aim_down = 0.2f;      // a bolt ends this far under a foe's place
  float scatter = 0.15f;      // and within this of it on the level, thrown anew every frame
  float scatter_up = 0.5f;    // and this up or down
  // What it holds when there is no foe.
  BoltProbe probe = BoltProbe::cone;
  float tries = 10;           // probes a bolt may send a frame
  float probe_reach = 12;     // a cone's length; how far about the bearer or the spot
  float spread_up = 0.65f;    // a cone's half angle up and down, rad
  float spread_side = 0.8f;   // and to the sides
  float stay_least_s = 0.5f;  // it holds a wall for a time between these
  float stay_most_s = 1.5f;
  float keep_cos = 0.7f;  // and while it is no further off the aim than this
  float watch = 1;        // 1: it lets go when something comes between, looked at with the foes
  float creep = 0;        // how far its end slides along the face while it stays
};

// The line a bolt takes and how wide it is.
struct BoltLook {
  float lengths = 11;         // the straight way cut into so many (at most kMaxBends)
  float length_least = 0.2f;  // none shorter
  float kick = 0.28f;         // a bend's push aside, a share of a length
  float kick_end = 0.06f;     // the same over the last `calm` of the way
  float kick_most = 0.4f;
  float calm = 0.3f;
  float writhe = 1.5f;        // the bends turn about the line at up to this, rad/s; 0: they stand
  float forks = 2;            // a fading bolt's at most
  float fork_chance = 0.25f;  // at each bend it may leave from
  float fork_from = 0.4f;     // from this share of the way
  float fork_to = 0.85f;      // to this
  float fork_aside = 0.35f;   // how far off the bolt's own end it heads, a share of what is left
  float width = 0.3f;         // full width where it is whole
  float width_faded = 0.5f;   // times this where its strength is gone
  float width_far = 0;        // wider with the eye's distance: half at none, whole at this; 0: not
  float width_least = 0;      // never narrower
};

inline constexpr int kMaxBolts = 16;
inline constexpr int kMaxBends = 32;

// Knobs by name, for a data file, a console or a lab.
struct SeekKnob {
  std::string_view name;
  float SeekLaw::*law = nullptr;
  float BoltLook::*look = nullptr;
  float lo = 0, hi = 0;
};
std::span<const SeekKnob> seek_knobs();
bool set_seek_knob(SeekLaw& law, BoltLook& look, std::string_view name, float value);

struct SeekHit {
  double fraction = 1;  // of the way done; 1: nothing met
  double normal[3] = {0, 1, 0};
  bool open = false;  // what it met is no surface to strike (a sky)
};
// The world's answer along a line, bodies left out.
using SeekTrace = std::function<SeekHit(const double from[3], const double to[3])>;

struct SeekFoe {
  uint32_t id = 0;
  double at[3] = {0, 0, 0};
};

// A source this frame. The foes are the ones it may strike: alive and of another side.
struct SeekSource {
  double from[3] = {0, 0, 0};    // where the bolts leave
  double bearer[3] = {0, 0, 0};  // where it looks from (a body's place)
  double aim[3] = {0, 0, 1};     // unit; or, for `BoltProbe::around`, toward the spot
  double spot[3] = {0, 0, 0};    // the spot, for `around`
  std::span<const SeekFoe> foes;
};

enum class MarkKind : uint8_t { none, foe, wall, air };
struct BoltMark {
  MarkKind kind = MarkKind::none;
  uint32_t foe = 0;              // the foe's id
  double at[3] = {0, 0, 0};      // where the bolt ends this frame
  double normal[3] = {0, 1, 0};  // a wall's
  double found_s = 0, until_s = 0;
  double creep[3] = {0, 0, 0};    // what its end has still to slide at `found_s`
  double settled[3] = {0, 0, 0};  // and where that takes it
  uint32_t serial = 0;            // counts the marks this bolt has found
  bool fresh = false;             // found this frame (a glow on the wall, a snap)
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

// A point of a bolt's line.
struct BoltPoint {
  double at[3];
  float strength;  // 1 whole, 0 gone
  float width;
  float along;  // the way to it, in widths: a picture laid by it keeps its proportions
};
struct BoltStrand {
  uint32_t first, count;  // in `points`
  bool fork;
};
struct BoltDrawn {
  std::vector<BoltPoint> points;
  std::vector<BoltStrand> strands;
};

// The dice of bolt `row` on its mark: its bends are the same until it finds another. `strand`
// parts several lines of one bolt.
uint32_t bolt_dice(const Seeker& seeker, int row, int strand = 0);

// One line from `from` to `to` and its forks, added to `out`. `struck`: it holds somebody, so it is
// whole and has no forks. `age_s` is what it writhes by (since its mark was found); `eye` is asked
// only when the look widens with distance.
void draw_bolt(const BoltLook& look, const double from[3], const double to[3], bool struck,
               uint32_t dice, double age_s, const double eye[3], BoltDrawn& out);

}  // namespace ge::particles
