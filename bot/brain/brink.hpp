// THE BRINK: a person on foot near a pit of lava or slime sees the lip and keeps off it. Whatever
// pressed the keys (the route's walk round a corner, a lane beside it, a chase with the view on
// an enemy, a side step), the keys that would carry him over the lip are let go of, and a run
// heading into it is braked. A rocket out of the pit, or a jump the nav proved over it, is not
// this guard's: the caller runs it only while the feet are free (walking, strafing, hopping or
// standing), on the ground and in the air alike: a run down a stair is airborne from step to step,
// and a wish against the run brakes in the air at the full acceleration (the air's cap is on the
// speed gained along the wish, not on the speed lost).
//
// The check (`brink_guard`): only near a floor node in lava or slime (`nav_harm_near`), the
// player's box is swept a step each way round (eight ways) and along its own run a quarter second
// ahead, and the floor looked for under where it stops: lava or slime there is a way into the
// pit. The wish (the forward and side keys under the view) loses its share along each such way;
// a run into one is answered with the back of the wish along it, and the jump is let go of (a
// hop off a lip is a fall).
//
// ge:summary The brink: the keys that would carry a player on foot into lava or slime let go of
// ge:keywords brink lava-lip lava slime harm pit edge fall-in brink_guard over_harm keep-out
// ge:keywords fall_into_harm stair-fall air-brake
// ge:skill shooterbots bots
// ge:test tests/shooterbots_brink_test.cpp
#pragma once

#include <span>
#include <vector>

#include "shooter/pmove.hpp"
#include "shooter/server.hpp"
#include "shooterbots/nav.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

// Whether the player's box swept from `from` toward `to` (stopped by a wall) stands over lava or
// slime: the floor under where it stops, looked for down to 1024 units, is in either, or (with
// `g`) in one of its `hurt_boxes` (a pit a killing trigger fills, `nav_hurt_at`).
bool over_harm(const Server& sv, Vec3f from, Vec3f to, int me, const NavGraph* g = nullptr);

// Whether the player's box at `origin` moving `velocity`, flown on under gravity (walls stop it, a
// stair's step is climbed, a floor lands it), comes with its feet into lava or slime within
// `ground` units run on the floor (any flight between not counted; at least `kLandRun` after a
// landing) or a second.
// `g`: its `hurt_boxes` too, as `over_harm`.
bool fall_into_harm(const Server& sv, Vec3f origin, Vec3f velocity, float ground, int me,
                    const NavGraph* g = nullptr);

// What the guard found and did on one command.
struct BrinkGuard {
  bool ran = false;       // near a harm node: the guard looked
  int ways = 0;           // the ways round (of eight) into the pit
  bool run_in = false;    // the run itself heads into it within a quarter second
  bool fall_in = false;   // the run's flight (a step's fall, a hop) lands it in (`fall`)
  bool crossing = false;  // over a crack on his way's own line, at a run: no brake
  bool changed = false;   // the keys were changed
};

// What a hand on a keyboard needs of the guard (units, seconds; 0: not looked at).
struct BrinkHand {
  float late_s = 0;    // its keys land this late: the stop is asked for that much before the lip
  float thin_run = 0;  // the pace on a thin floor, the pit on most sides of him
  float drop = 0;    // a floor further under him than this is a pit too, for the hand's stop alone
  bool hop = false;  // a jump whose arc comes down in the harm, or off his ledge, is let go of
  // The platform his way goes onto next (its entity, -1: none): one that only passes by is no floor
  // to be carried out onto, gone again before he is over it.
  int32_t board = -1;
  // The spot his way goes to next, no further than a step: stepped to with care though the pit is
  // on past it (mine4's walkway over the lava turns 8 units before its end). Null: none.
  const Vec3f* step_to = nullptr;
  // The spots his way leads over, in order (two or three, null past the last): a crack between two
  // of them, narrow only on the line the way was proven along, is crossed on that line at a run.
  const Vec3f* way[3] = {};
};

// Whether a jump pressed now, at the run `velocity` or as `cmd`'s keys carry him from the spot,
// comes down in the harm `g` knows.
bool hop_into_harm(const Server& sv, const NavGraph& g, int me, Vec3f origin, Vec3f velocity,
                   const MoveCmd& cmd);

// Keeps player `me` (at `origin`, moving `velocity`, its feet free) out of the harm `g` knows
// (`NavGraph::harm`): `cmd`'s forward and side keys (under its view's yaw) lose their share along
// every way into a pit, a run into one is braked, and the jump is let go of. With `fall` the run
// is flown (`fall_into_harm`), from as far out as the flight could carry it. `hand` (on the
// ground): what the keyboard hand on it needs. Its `drop` works with no harm near: a ledge.
BrinkGuard brink_guard(const Server& sv, const NavGraph& g, int me, Vec3f origin, Vec3f velocity,
                       MoveCmd& cmd, bool fall = false, std::span<const NavMover> movers = {},
                       BrinkHand hand = {});

// ROUND THE LIP: the dry floor from where he stands (`from`) to `to`, a floor of his way no
// further than a few steps, felt out in inches: the spots to walk over in order, `to` last, kept
// off the pit where there is room; empty when no such floor leads there. city1's floor falls open
// over its lava and leaves a ledge along the wall, round the corner of the lip: the guard, which
// lets go of every key toward the pit, held him at that corner for minutes.
std::vector<Vec3f> way_round_lip(const Server& sv, const NavGraph& g, int me, Vec3f from, Vec3f to);

// STOOD ON A RAMP OVER LAVA: with no key held a player creeps down a steep floor a few units a
// second, and stood long enough he is in what lies at its foot (e3m3's stair, a third of the runs
// that came to it). Standing on one steeper than a half's slope with harm near, he walks up it
// until his floor is level. Whether `cmd` was given the keys: only where it holds none.
bool ramp_held(const Server& sv, const NavGraph& g, int me, Vec3f origin, MoveCmd& cmd);

}  // namespace ge::shooterbots
