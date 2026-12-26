// THE MIDDLE OF A THIN FLOOR (`thinfloor`): the way's nodes stand on a grid, wherever it falls on a
// floor, and on a rim or a beam over lava or slime that is as often its lip as its middle: a key
// held a moment too long there is over the side. A person walks the middle.
//
// ge:summary The pilot's aim on a floor beside lava or slime moved off its lip, to its middle
// ge:keywords pilot rim beam ledge lip middle centre thin-floor thinfloor lava slime mid_floor
// ge:skill shooterbots bots
// ge:test tests/shooterbots_brink_test.cpp
#pragma once

#include <functional>

#include "bot/brain/pilot.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots::pilot_parts {

struct Want;  // pilot_step_parts.hpp

// `aim`, walked at from `from`, moved across the way: with the pit on both sides within reach, to
// the middle between them; with it on one, off that lip by a player's width. As it is where no pit
// is near, or the floor beside it is wide.
Vec3f mid_floor(const Pilot& p, const MoveWorld& world, Vec3f from, Vec3f aim);

// A POCKET he has fallen into a little deeper than a stair's step, the way just over its rim (its
// two nodes over his feet by more than the move climbs and less than a jump rises) and no nearer
// to it for a moment, `t` the route's clock: `w` jumps at it, true (cool1's pool rim, 20 units
// deep: he and a helper walked at its side for minutes). With one end out of a jump's reach, the
// other.
bool hop_out(Pilot& p, const PilotSense& s, float t, Want& w);
// Such a jump at the other end flown: `w` toward it until he is over it or down again, true.
bool hop_on(Pilot& p, const PilotSense& s, Want& w);

// A NARROW LANDING (a rail, a beam) flown onto: where he comes down on it, the node `b` moved back
// along his flight so that he has the most of its floor to slide on. As it is where the floor goes
// on past it. The node stands where the grid falls: 15 units from the far side of ware1's rail over
// the train tracks, and he slid off it.
Vec3f mid_landing(const PilotSense& s, Vec3f b);
// Whether what falls from `at` comes down in a killing trigger's box or beside one.
bool over_kill(const NavGraph& g, const MoveWorld& world, Vec3f at);
// The fastest he may leave the ground at from where he is to come down on such a landing at `to`,
// the air's keys braking him, units/s; no bound (1e9) where the floor goes on past it.
float narrow_pace(const MoveSettings& move, const PilotSense& s, Vec3f to);
// The same for his link's jump onto a moving platform's top, which the world's hulls do not hold
// (hangar2's loader over the pool: run onto at 300 units/s, he slid off its far side).
float platform_pace(const Pilot& p, const PilotSense& s);
// Whether his link jumps onto a platform's top too small to stop on at a run's speed: flown with
// the keys that bring the landing onto it.
bool small_platform(const Pilot& p);

// A PLAYER WITH NO ROOM ROUND HIM (`body_on_way`, `no_room`) is waited for `kBodyWait` seconds and
// then walked at for `kBodyPush`: two who each wait for the other stand in a doorway for good, and
// a helper steps back only from one who comes at him (`party_give_way`). True while he walks at
// him.
bool walks_at_body(Pilot& p, bool no_room);
// THE PACE BESIDE A PIT: the share of the run walked at on link `l`, `l2` the next: `lip_walk`
// along a lip, `fall_walk` where a fall of `kDeepFall` or more is a step to his side or just ahead
// of his run and the way itself does not go down there; else 1.
// Onto a deep drop's lip (`l` or `l2` a drop of `kDropFar` or more) the pace his fall takes to the
// landing: a run over it flies past a narrow ledge below. Slower than either near a place he has
// fallen from before.
float eased_pace(const Pilot& p, const PilotSense& s, const NavLink& l, const NavLink* l2);
// Keeps where he stood before a fall his way did not ask for, once he is down: a person who has
// fallen off a ledge once goes slowly there the next time (city1's last ledge, fallen off at the
// same turn a dozen times in five minutes).
void note_fall(Pilot& p, const PilotSense& s, const NavLink& l, const NavLink* l2);

// WAITING AT A LIP (`lip_walk`): no key asked for and a deep fall beside him or on the way he still
// slides: `w` stops him, then steps him back until the floor is under his middle; true when it
// does. e3m4's ledge over its well ends 14 units short of the node on it: he came to it at a walk,
// waited for the train there, slid off and swam round again, minutes a map.
bool wait_off_lip(const Pilot& p, const PilotSense& s, Want& w);

// The target an eased walk holds: its link's end `b`, and `c`, the next one's, once he is at `b` or
// abreast of it. Held to the last, the node behind him turned him round at every corner, and the
// swing took him over the lip (city1's climb).
Vec3f corner_target(const PilotSense& s, Vec3f b, Vec3f c);

// FALLING ONTO A LEDGE (`fall_walk`): off the ground over a deep drop of the way (this link, or one
// of the next two when he left the lip before its node), the keys that take his fall to the
// landing, his place when he is down at its height reckoned from his speed; true when it steers.
// The way goes on from that drop (`p.k`). City1's balcony, 32 beside the lip and 160 under it: his
// strafe toward the lip's node, already behind him, took him past the balcony into the lava.
bool fall_onto(Pilot& p, const PilotSense& s, Want& w);
// Off the ground and out of the water without falling, the way on (`to`) above: he hangs on a
// ladder his route starts past, and only the jump key takes him up it (fact1's, a helper pinned
// under its top to the end of the map).
bool hangs_on_ladder(const PilotSense& s, Vec3f to);

// THE LEDGE KEPT (`ledgestop`): on foot at `at` with a way that keeps its height, how far under him
// a floor is a fall off that way, units; 0 where no way is walked, or a jump is on its run.
float kept_ledge(const Pilot& p, Vec3f at);
// (`edgeseen`) The height of an origin at `at` under which a flight `reach` long has left his way:
// a ledge's drop under the lowest node that far on; `kNoPit` when the way does not only walk there
// (its own drop, jump or ride goes off the edge).
float way_floor(const Pilot& p, Vec3f at, float reach);

// STANDING ON A LID (a trap door shut over a trench, his feet on it and the node nearest him on the
// trench's floor under it): the nearest node at his own height that he can walk straight to, `from`
// itself when he stands on no lid or none is there. `clear`: whether his box goes from one place to
// another. Planned from the node under the lid he had no way anywhere (e2m7's zombie trench: he
// stood on its doors for minutes, boxed in).
using ClearWay = std::function<bool(Vec3f, Vec3f)>;
// `door`: he is known to stand on a shut one, whatever `clear` says of the way down through it.
int32_t off_lid(const NavGraph& g, int32_t from, Vec3f at, const ClearWay& clear,
                bool door = false);

// ON A LEDGE BETWEEN TWO FLOORS (a rail's foot, a sill, a slab of a stair sunk under him), the node
// nearest him the one on the floor over a step up: the nearest floor below he drops to straight
// off it, or the pilot walks at the wall under the one above (bunk1's shaft, half a minute and more
// each time he missed its lift). -1: no such ledge, or no such floor. `over`: the way out looked
// at this far above him, units. `rise`: a floor up to this far over him is one too, stepped up onto
// (e1m4's pit under its train, floored to the nav by the train's top: his way out is the rim, 16
// over him).
int32_t off_ledge(const NavGraph& g, int32_t from, Vec3f at, const ClearWay& clear, float over = 0,
                  float rise = 0);

// A node standing in lava or slime itself.
bool nav_harm_at(const NavGraph& g, int32_t node);

// SLIME AT THE ANKLES ON A PROVED WALK: whether the walk link `l` from `S` to `B` crosses slime no
// deeper than his feet (a lift's dry plate in a pool of it), the guard at the lip standing aside
// from `kWadeNear` units before it. Never lava.
inline constexpr float kWadeNear = 56;
bool wades_over(const Pilot& p, const PilotSense& s, const NavLink& l, Vec3f S, Vec3f B);

// Such a link's way with him in the air on it, or on the ground near its lip `S`.
bool drop_by_harm(const Pilot& p, const PilotSense& s, const NavLink& l, Vec3f S, Vec3f B);

// THE DROP OVER LAVA: on a link `l` down from `S` to `B` with lava or slime under its way, whether
// a run off the lip from where he stands lands at `B` past it, by the move itself, his view on it;
// true in the air on the way down. The brink guard stands aside for it: it let go of the forward
// key at e3m2's pit, a lava moat under its lip, and he stood there for six minutes.
bool drop_clears_harm(const Pilot& p, const PilotSense& s, const NavLink& l, Vec3f S, Vec3f B);

// ON A FLOOR THAT SLIDES AWAY (`Pilot::floor_goes`): `target` moved the way it goes, so he goes
// along with it to the wall it slides into, its last part to leave him. Held to the middle of the
// way he had it pulled from under him one side first (e4m3's, two thirds across).
Vec3f slid_with(const Pilot& p, Vec3f at, Vec3f target);
// Where the step into a hop `dir` over a pit starts: at its foot `S`, or as far behind it as the
// lip is too near for the step and the hand on the jump key, where the floor goes on (ware1's hop
// down to its rail, begun 12 units from the lip: off it before the key was down).
Vec3f step_from(const MoveWorld& world, Vec3f S, Vec3f dir);

}  // namespace ge::shooterbots::pilot_parts
