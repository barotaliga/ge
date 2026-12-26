// LASERS (`beams_note`, `beam_links`, `beams_hold`): a beam a map's laser holds across a way
// (jail1's alarm lights eight of them, a thousand health a touch) is seen by whoever looks at it.
//
// - WHAT HE KNOWS OF: every beam in sight, kept as it was seen until its place is in plain view and
//   dark, or `kBeamKept_s` after he last saw it (whatever lit it may have been turned off: he goes
//   and looks). One that only stings (`NavGraph::mild_beams`) is no reason to turn round.
// - HIS WAYS: the links that lead through one are shut while it stands (way_through's plan), so
// what
//   lies behind it waits until something has put it out.
// - HIS FEET: whatever moves them (a fight's steps, a run it lights before), the keys that would
//   take him into one are let go and the run is braked. One he stands in already does not hold him.
//   A walk is looked down as well as along: one that runs under the rim of a trench waits for him
//   where he comes down. A jump is flown over it.
// - ONE AT HIS ANKLES (jail1's hall of them, a hand over its floor) is leapt over at a run: its
// links
//   stay open, and the jump goes as soon as its flight, worked out ahead, clears every beam he
//   knows of; too close to it at a stand, he goes back a few steps for the run.
// - ONE THAT SWINGS is timed (beam_swing.hpp).
//
// ge:summary Lasers across a way: the beams he has seen, the links they shut, the feet kept
// ge:summary off them
// ge:keywords laser beam target_laser beams_note beam_links beams_hold trip-beam alarm mild_beams
// ge:skill shooterbots bots
// ge:test tests/bot_beams_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "bot/brain/beam_swing.hpp"
#include "bot/brain/bot_view.hpp"
#include "shooter/usercmd.hpp"
#include "shooterbots/nav.hpp"

namespace ge::shooterbots {

constexpr double kBeamKept_s = 30;  // one not seen for this long may be off by now, s
constexpr float kMildBeam = 5;      // a laser that takes no more a tenth of a second only stings

struct SeenBeam {
  int ent = -1;
  ge::shooter::Vec3f from, to;
  double at = 0;  // last seen, s
  bool mild = false;
  bool swings = false;  // its end moves: timed, not stopped before (beam_swing.hpp)
};

// A place to hop over a beam from, from a stand: walked to, his view brought round, and hopped.
struct BeamStand {
  enum class Leg : uint8_t { none, walk, turn };
  Leg leg = Leg::none;
  ge::shooter::Vec3f spot, on;               // where, and the way he hops
  float yaw = 0;                             // the view on its way round, degrees
  double until = -1e9, looked_until = -1e9;  // given up then; and none looked for before
};

struct SeenBeams {
  std::vector<SeenBeam> beams;
  std::vector<SwingBeam> swings;                 // those of them whose end moves
  std::optional<ge::shooter::Vec3f> bound;       // where his way ends (his pilot's goal)
  double waits_since = -1e9, waited_at = -1e9;   // waiting for one that swings: since, and last
  int32_t changes = 0;                           // counted up whenever one that harms came or went
  double back_until = -1e9, leaps_until = -1e9;  // going back for a run at one; in the air over it
  double run_until = -1e9;                       // and then running at it, straight across it
  double leapt_at = -1e9;                        // the leap's key was pressed, still on the floor
  double paces_until = -1e9;                     // walking up to one, for a hop at that pace
  double braked_at = -1e9;                       // his keys held against his run, last
  ge::shooter::Vec3f leans;                      // the key held in the air, a unit vector or part
  ge::shooter::Vec3f back, leap;                 // the way back and the leap's keys
  BeamStand stand;
};

// Whether the line `from`..`to` runs through the box `lo`..`hi`.
bool line_meets_box(ge::shooter::Vec3f from, ge::shooter::Vec3f to, ge::shooter::Vec3f lo,
                    ge::shooter::Vec3f hi);
// Whether a player going straight from `a` to `b` (origins) touches a beam that harms.
bool beam_across(std::span<const SeenBeam> beams, ge::shooter::Vec3f a, ge::shooter::Vec3f b);
// What player `me` sees of the map's beams now, into `seen`; `mild`: where those that only sting
// start.
void beams_note(SeenBeams& seen, const BotView& s, int me, double t,
                std::span<const ge::shooter::Vec3f> mild);
// The links of `g` that lead through a beam that harms, too high to be leapt, in rising order.
std::vector<int32_t> beam_links(const NavGraph& g, std::span<const SeenBeam> beams);
// The keys that would take player `me` into a beam let go, his run braked, or the leap over it
// taken at server time `t`; `walks`: he goes down with the floor (no jump, nor the run at one).
// Whether it had the keys.
bool beams_hold(SeenBeams& seen, const BotView& s, int me, bool walks, double t,
                ge::shooter::MoveCmd& cmd);
// The last word on a command that whatever else has his hands made of `his` (the step onto a key,
// round a body, off a wall he is stuck on): `his` again where `cmd` walks him into a beam, or turns
// him in the air over one. Whether it was.
bool beams_keep(const SeenBeams& seen, const BotView& s, int me, double t,
                const ge::shooter::MoveCmd& his, ge::shooter::MoveCmd& cmd);

}  // namespace ge::shooterbots
