// THE PILOT'S STEP IN PARTS (pilot.hpp): what pilot.cpp's `pilot_step` shares with the files it
// is split over: the wish a command is built from (`Want`), the small reads of a link and a node
// every part makes, and the parts themselves, each defined in its own file: the route followed
// (pilot_route.cpp), the strafe's and the hop's stretch and the circle jump (pilot_hop.cpp), the
// run-up and the jump (pilot_jump.cpp), and the plan made, restarted and advanced
// (pilot_plan.cpp). The pilot's own parts (`pilot_parts`): only those and pilot.cpp include this.
//
// ge:summary The pilot's step in parts: the wish, a link's and a node's reads, the parts' calls
// ge:keywords pilot pilot-parts want facing off_segment through level on_height leaps flies lip
// ge:keywords over_floor pool_floor hops_gaps reached passed pursue approach_jump circling replan
// ge:skill shooterbots bots
// ge:test tests/shooterbots_pilot_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "ai/why.hpp"
#include "bot/brain/look_ahead.hpp"
#include "bot/brain/pilot.hpp"
#include "bot/brain/pilot_movers.hpp"
#include "bot/brain/pilot_parts.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "shooter/vec.hpp"
#include "shooter/world.hpp"
#include "shooterbots/nav.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots::pilot_parts {

inline constexpr float kHopGravity = 800;  // a hop's landing reckoned under this, units/s/s
inline constexpr float kDegToRad = static_cast<float>(core::kPi / 180);
inline constexpr float kSlow = 50;        // under this a velocity's way is not read, units/s
inline constexpr float kLipSpeed = 200;   // `lipjump`: a hop at this speed or more jumps at a lip
inline constexpr float kUpdraft = 400;    // rising faster than this on a walk or a jump: an updraft
inline constexpr float kUpdraftHeld = 6;  // and held within this of the link's start across, units
inline constexpr float kPlatformBrake = 120;  // faster than this on a moving platform: keys let go
// A ladder is left for its top node once the feet are within this of the top node's height, units.
inline constexpr float kLadderOver = 8;
inline constexpr float kLadderFootNear = 20;  // down one: standing within this of its foot node
constexpr float kLadderAgain = 64;       // this far back from the best height: a climb begun anew
inline constexpr float kAtFloor = 2;     // an elevator this near a floor's stop stands at it, units
inline constexpr float kSwimPitch = 70;  // a swimmer's view pitched at most this far, degrees
inline constexpr float kBrake = 0.25f;   // the least share of maxspeed walked into the goal

// How much of a run toward `want` the view at `now` already faces: all of it within 60 degrees
// (a hand does not ease off for the lag of its own view round a corner), none past 120, between
// by the cosine (late hands sweep wide circles round a point they run at while turning round).
inline float facing(float want, float now) {
  const double c = core::libm::cos(static_cast<double>(want - now) * (core::kPi / 180));
  return c >= 0.5 ? 1.0f : c > -0.5 ? static_cast<float>(c + 0.5) : 0.0f;
}

// Across from `p` to the segment a..b, and how far along it (0..1) the nearest point lies.
inline float off_segment(Vec3f p, Vec3f a, Vec3f b, float* along = nullptr) {
  const float ex = b.x - a.x, ey = b.y - a.y;
  const float ee = ex * ex + ey * ey;
  float f = ee > 0 ? ((p.x - a.x) * ex + (p.y - a.y) * ey) / ee : 0;
  if (f < 0) f = 0;
  if (f > 1) f = 1;
  if (along) *along = f;
  return across(p, {a.x + ex * f, a.y + ey * f, 0});
}

// A link the pursuit runs on through: a walk with no mover.
// A walk passed through on the run (a teleporter's is not: it is stood in until it sends).
inline bool through(const NavLink& l) {
  return l.kind == NavKind::walk && l.mover < 0 && !l.teleport;
}

// Two nodes within a step of one height (a stair is a level walk; a drop is not); with `slopes`
// within the run between them too (a stair of 20 a tread between nodes 32 apart).
inline bool level(const NavGraph& g, int32_t a, int32_t b, bool slopes) {
  const float dz = node(g, a).origin.z - node(g, b).origin.z;
  const float rise =
      slopes ? std::max(kStepHeight, across(node(g, a).origin, node(g, b).origin)) : kStepHeight;
  return dz <= rise && dz >= -rise;
}

// The player stands at the height of the segment a..b where it lies `f` along it (a stair's step
// or a ramp's slope between two nodes is no more than a step off the line between them), `up` more
// over it on a slab that lies on that floor.
inline bool on_height(const PilotSense& s, Vec3f a, Vec3f b, float f, float up = 0) {
  const float dz = s.origin.z - (a.z + (b.z - a.z) * f);
  return dz <= kStandUp + 2 + up && dz >= -kStepHeight - 2;
}

struct Want {
  float yaw = 0, forward = 0, side = 0;  // degrees; shares of maxspeed
  float pitch = 0;                       // the view's pitch, down positive (not on the hands)
  bool jump = false, attack = false;
  bool duck = false;  // held down (a crawlway's scripted way)
};

// Up on a lift that rose with him while his route walks on along the floor under it: the link of
// the route (its index) whose end he steps down to straight off the lift's open side, the links
// under the lift left out; `p.k` when there is none. (e4m8's stair: every drop onto its third lift
// sent it up again, and he circled on it over nodes 128 under him for nine minutes.)
size_t off_raised_lift(const Pilot& p, const PilotSense& s);

// (pilot_ride.cpp) Going up on a lift he did not ask for, his way on under him (mine4: a fall down
// its shaft started it, he walked on along the floor's route up there and off into the lava): he
// stands still till it stops. A high one's only: off a stair of low lifts (e4m8's, 128 units
// each) the step down is his way on, and standing still lost it. A campaign's.
bool lifted_off_his_way(const Pilot& p, const PilotSense& s, float dt);
// (pilot_ride.cpp) Carried on `l`'s mover toward its top node `B`: the keys that keep him on it,
// into `w`; what for (null: he stands still).
const char* ride_along(const Pilot& p, const PilotSense& s, const NavLink& l, Vec3f B, Want& w);

// A leap off the ground at its start: a jump, or a rocket jump played the same way.
inline bool leaps(NavKind k) { return k == NavKind::jump || k == NavKind::rocket; }
// A flight off the ground on the link: a leap, or a grenade jump (its start played apart).
inline bool flies(NavKind k) { return leaps(k) || k == NavKind::grenade; }

// A swimmer over a pool's floor (PilotSettings::floor_swim): in the water at most `floor_swim_up`
// over the floor's height `z` (and no more than a step under it).
inline bool over_floor(const Pilot& p, const PilotSense& s, float z) {
  const float dz = s.origin.z - z;
  return p.set.floor_swim && s.waterlevel >= 2 && !s.onground && dz <= p.set.floor_swim_up &&
         dz >= -kStepHeight - 2;
}

// A pool's floor node, as `floor_swim` swims over it: wet, not a cell's centre, and not on a mover
// (a plat in the water is boarded standing on it).
inline bool pool_floor(const NavNode& n) { return n.wet && !n.swim && n.mover < 0 && n.ride < 0; }

// A lip over lava or slime to this pilot: a `brink` link, or with `sidebrink` one whose side step
// falls in (`NavLink::brink_side`).
inline bool lip(const Pilot& p, const NavLink& l) {
  return l.brink || (p.set.brink_side && l.brink_side);
}

// `dropstep`: a drop deeper than a jump rises (units) is the route's own way down: stepped off,
// never jumped across, and its far end not followed until the player is down it.
constexpr float kDeepDrop = 64;
inline bool deep_drop(const NavGraph& g, int32_t a, int32_t b) {
  const NavLink* l = link_of(g, a, b);
  return l != nullptr && l->kind == NavKind::drop &&
         node(g, a).origin.z - node(g, b).origin.z > kDeepDrop;
}

// Whether a hop runs on into a gap trick: a hopper at its speed, or one building it (`gapbuild`;
// the takeoff's look, `gap_takeoff`, still gives the gap up when no jump from the lip lands).
inline bool hops_gaps(const Pilot& p) { return p.set.jumper.gaps || p.set.jumper.gap_build_s >= 0; }

// Whether a walk into a jump's start over the mover `ent` (-1: none) is run as one with the jump:
// a door that stands open, sunk under his feet or over his head (pilot_movers.cpp).
bool runs_past(const Pilot& p, const PilotSense& s, int32_t ent);

// THE ROUTE FOLLOWED (pilot_route.cpp).
// Where a push or a teleporter is walked into from its node `from`: that node, or the middle of a
// draught too narrow for a node to stand in (`NavGraph::drafts`): hangar2's rises 24 wide through a
// hole 40 wide, and at the hole's edge it only pressed him to the ceiling beside it.
Vec3f draft_middle(const NavGraph& g, Vec3f from);
// Where the drop from node `a` to node `b` is let go from when it goes through a hole too narrow
// for a node (`NavGraph::slits`), while he, at `at`, is still over it; else node `b`.
Vec3f slit_middle(const NavGraph& g, int32_t a, int32_t b, Vec3f at);
bool reached(const Pilot& p, const PilotSense& s, int32_t n);
bool passed(const Pilot& p, const PilotSense& s, size_t k);
bool nearer_on(const Pilot& p, const PilotSense& s);
Vec3f lane_target(Pilot& p, float dt, float t, Vec3f target);
Vec3f pursue(const Pilot& p, Vec3f at, float look);
Vec3f via_aim(const Pilot& p, const PilotSense& s, Vec3f at, float look, Vec3f aim);
void via_check(Pilot& p, const PilotSense& s, float speed);
Vec3f aim_clear(const Pilot& p, const MoveWorld& world, Vec3f o, Vec3f at, Vec3f aim, Vec3f target);
bool onto_line(const Pilot& p, Vec3f o, Vec3f at, Vec3f target);
WalkWay foresee(const Pilot& p, const PilotSense& s, Vec3f aim, Vec3f near, Want& w, ai::Why* why,
                bool& fall);

// THE STRAFE'S AND THE HOP'S STRETCH, THE HEADROOM AND THE CIRCLE JUMP (pilot_hop.cpp).
int32_t strafe_stretch(const Pilot& p, Vec3f at);
int32_t hop_stretch(const Pilot& p, Vec3f at);
// Why `hop_stretch` found none from `at` (for a trace): the rule that ended the stretch first.
const char* hop_stretch_why(const Pilot& p, Vec3f at);
// What the hop's stretch ends at (the link after `strafe_end_node`): "goal" (the route's end),
// "climb", "leap" (a jump next), "mover", "teleport", "lip", "side" (a brink's side), "link".
const char* hop_stretch_end(const Pilot& p);
// (`airend`) Whether a stretch's end is flown by the hop to the landing when met in the air: a
// climb, the goal or a plain link (a leap's, a mover's, a teleport's, a lip's or a side's
// approach is the walk's to make).
bool hop_end_flown(const Pilot& p);
// The node the hop follows and aims to: the stretch's end, or with its end met in the air
// (`hop_out`) two nodes past it, so the flight's aim runs on round the turn there.
int32_t hop_end_node(const Pilot& p);
// A TURN WITHIN THE FLIGHT: the route's place one jump ahead lies `kTurnMost` or more off the way
// he goes at `speed`, heading `vh` (a turn, or the way behind him after a new plan). Jumped at, he
// flies past it and circles back; people run round it and hop on from there. Never into a gap
// trick.
bool turn_in_flight(const Pilot& p, const PilotSense& s, float speed, float vh);
float hop_follow(Pilot& p, Vec3f at, int32_t end);
Vec3f hop_aim(const Pilot& p, Vec3f at, float look, int32_t end);
bool jump_blocked(const Pilot& p, const MoveWorld& world, Vec3f o, float speed, float horizon);
bool land_walled(const MoveWorld& world, Vec3f o, Vec3f v, float dt, float horizon);
bool circling(Pilot& p, const PilotSense& s, float vh, float speed, float err, float dt, int msec,
              Want& w);

// (`hopland`) The strafe side and the view's lead of a hop in flight, the side swapped with the
// jump at the landing (`vh` the velocity's way, `err` the aim off it, degrees).
void hop_land_side(Pilot& p, const PilotSense& s, float err, float vh, float speed, float dt);

// THE RUN-UP AND THE JUMP (pilot_jump.cpp).
void missed_jump(Pilot& p, NavExtraLink j);
// Its way over lava or slime, however far under.
bool over_harm(const NavGraph& g, const MoveWorld* world, Vec3f S, Vec3f T);
// A floor that does no harm all the way from `a` to `b`, a step up or down at most: a bridge over
// slime is one (lab's, 180 over the pool: what lies far under it does not count).
bool one_floor(const NavGraph& g, const MoveWorld& world, Vec3f a, Vec3f b);
float flip_lead_s(const Pilot& p);
// About to land at `B` from a jump, well off the way to the next jump's far side `next`: true with
// the braking keys pressed early enough to bite at the touchdown (a person lands on a narrow ledge
// already stopping; the flight's side key still down there carried him off e4m2's).
bool lands_to_turn(const Pilot& p, const PilotSense& s, Vec3f B, Vec3f next, int msec, Want& w);
// In a jump's air beside its line `A` to `B`, with a wall ahead that the line passes (a pillar's
// corner): true with `aim` a point of the line a little ahead, to steer back onto first.
bool round_the_wall(const PilotSense& s, Vec3f A, Vec3f B, Vec3f& aim);

// (`airhome`) A jump's flight at `s` over a pit brought down on `B`: the keys toward the velocity
// that lands there less the one he has, in `w`. False where it is no such flight (no harm or deep
// fall under it, an air that caps the wish, never down to `B`'s height).
bool fly_home(const MoveSettings& move, Pilot& p, const PilotSense& s, Vec3f B, Want& w);
// A walk's flight (off a ramp, down a step) beside harm, where the air's keys push: the keys, in
// `w`, toward the run at `target` less the velocity he has, so what carries him sideways is braked.
void steer_off_harm(const Pilot& p, const PilotSense& s, Vec3f target, Want& w);
// (`airhome`) The same in Quake's air, whose cap on the wish leaves a flight's speed to be taken
// off but not added to: a jump that would come down past `B`, off the floor it stands on, braked
// with the keys against it until it no longer does (pilot_rim.cpp). The keys already on their way
// down are flown first. False where it lands well, or where they would come too late.
bool fly_back(const MoveSettings& move, const Pilot& p, const PilotSense& s, Vec3f B, int msec,
              Want& w);

// Whether lava, slime or a killing box lies a step to a side of `B`, where a drop comes down: the
// fall onto it is flown home as a jump is (bunk1's gate beam over the lava, 330 under the walk).
bool drops_by_harm(const Pilot& p, const PilotSense& s, Vec3f B);
// Whether one of the monsters he sees stands on `T`, where a jump comes down.
bool landing_taken(const PilotSense& s, Vec3f T);
// A jump over a pit about to be run at or pressed (`now`), held a while: a monster on its landing
// is shot first, and a landing's brake is let finish. `now` false and the reason, else null.
const char* landing_held(Pilot& p, const PilotSense& s, Vec3f T, float dt, bool& now, Want& w);

// The keys that take the speed off a player who is to stand where he is (none once he stands).
void brake_keys(const Pilot& p, const PilotSense& s, Want& w);

// Just landed on a ledge he would slide off (`fly_home`): the brake held until he is slow, whatever
// the way on is by then. Whether it is.
bool land_brake_on(const Pilot& p, const PilotSense& s, Want& w);
float view_when_keys_land(const Pilot& p, float want, int msec);
bool flip_ahead(const Pilot& p, const PilotSense& s, float& back, float& v);
float d_to_flip(const Pilot& p, const PilotSense& s);
bool shot_view_ready(const Pilot& p);
float route_heading(const Pilot& p, Vec3f at, float fallback);
float lip_crossing(const MoveWorld& world, Vec3f o, float vh, float way);
void strafe_across(Pilot& p, float vh, float off, Want& w, float dt);
bool lip_ahead(const MoveWorld& world, Vec3f o, Vec3f v, int msec);
bool deep_drop_here(const Pilot& p, const PilotSense& s);
// How much of a run steps off the link `a` -> `b` here, 0..1: 1 for any but a deep drop with harm
// beside where it lands, which is stepped off at the pace that lands on it, 0 until the run is down
// to it (bunk1's from the high walk onto the bridge hung over the lava: run off, he flew past it).
float drop_pace(const Pilot& p, const PilotSense& s, int32_t a, int32_t b);
// Stepped back to a jump's run-up point `P`, `down` the way of the jump and of the view.
void step_back(const Pilot& p, const PilotSense& s, Vec3f P, float down, int msec, bool careful,
               Want& w);
// The same for such a drop next on the route, from `b` to `c` (-1 none), once he is as near its
// edge as a run needs to die down (fact1's: met at a full run, he flew over the ledge into the
// lava).
float drop_ahead(const Pilot& p, const PilotSense& s, int32_t b, int32_t c);
// The wait for a moving platform the route jumps onto: at the jump's run-up, the view down it, so
// that he goes when it stops (it stands there for a second or two).
void await_platform(const Pilot& p, const PilotSense& s, Vec3f S, Vec3f T, float v, int msec,
                    Want& w);

bool approach_jump(Pilot& p, const PilotSense& s, Vec3f S, Vec3f T, float v, Want& w, Vec3f& target,
                   const char*& because, bool flip = false, int msec = 13, bool plain = false,
                   bool still = false);

// THE PLAN MADE, RESTARTED AND ADVANCED (pilot_plan.cpp).
// Whether the teleporter link from route node `j` has just sent him: by its far end, far from here.
bool sent_there(const Pilot& p, const PilotSense& s, size_t j);
bool landed_out(const Pilot& p, const PilotSense& s);
// `why` counts a copied hop start under way that it ends (PilotStats::recipe_ends).
void restart(Pilot& p, const PilotSense& s, RecipeEnd why = RecipeEnd::other);
void advance(Pilot& p, const PilotSense& s);
bool replan(Pilot& p, const PilotSense& s);

}  // namespace ge::shooterbots::pilot_parts
