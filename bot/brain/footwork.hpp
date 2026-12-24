// A FIGHTER'S FOOTWORK past its route: what its feet do that the pilot's way does not say.
// - THE DODGE: in a fight with the one it aims at in sight, the side key across the line to him
//   (the view is on him, so the side is across), from shooterbots/dodge.hpp at the fighter's own
//   `dodge` trait; not on a jump the route proved, a lift, a door, in water, on a button's errand
//   or as a co-op companion (who keeps its place by the leader).
// - THE PRESS (`press`, unjudged): the forward key drawn with the dodge's side for a stretch, on
//   at him or back off (with a loaded launcher less on, more back), else the route's own; never on
//   at him nearer than kPressNear, never onto a step not clear (dodge_clear turned forward). With
//   it the footwork runs whenever the bot aims (any mode but a retreat's forward, the aim held on
//   where he was too). People close in on an enemy faced (se-people `fight.dry.along` +68 units/s,
//   the bots' +7); `team.press.*` says how often it runs and what held it off, the trace's `press`
//   column each command's note.
// - THE LANDING: just climbed out of the water (shooterbots/swim.hpp's exit), straight onto the
// exit
//   node before the route from the nearest node takes over: that node may stand in the water,
//   and the route from it led a bot straight back in.
// - THE KEYS' CHANGE (`fighter_keys`): a person turning the side key round lets the old key go and
//   presses the other a few commands later, so most changes pass through a command with no side
//   key; only some are clean (people's demos: a median of 19 %, nine in ten under 48 %; a server's
//   movement-assistance check calls 75 % a keyboard's snap-tap). The clean share by the `moves`
//   trait, the gap 1 to 3 commands; never on a proven jump's run-up, jump or flight (its keys are
//   the proof's).
//
// ge:summary A fighter's footwork past its route: the dodge, the landing, the side key's change
// ge:keywords footwork dodge side-step landing swim-exit fighter_dodge fighter_landing
// ge:keywords rise_to flooded-pit float-out risen-water
// ge:keywords fighter_keys key-change socd snap-tap perfect-strafe strafe-change press closing-in
// ge:skill shooterbots bots
// ge:test tests/shooters_edge_footwork_test.cpp
#pragma once

#include "ai/why.hpp"
#include "bot/brain/fighter.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

// The dodge on `cmd` for player `me` at server time `t` (the side key replaced while it steps).
void fighter_dodge(Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
                   ge::ai::Why* why, sh::MoveCmd& cmd);

// Whether the box at `origin` going `look` units along `heading` (degrees) meets a ledge: no
// floor within 40 units under it where it stops (a wall first: the floor at the wall). `rise`:
// swept that much higher and the floor looked for that much further down, for a run up a ramp
// (swept level, the ramp's own face stops the box and no ledge past it is seen). `run`: his speed;
// a lip lower than a step on the way is flown off, with no foot down to brake with till he lands,
// so the ledge past where he comes down counts too (mine4's bank beside the train's shaft).
bool ledge_ahead(const ge::shooter::Server& sv, ge::shooter::Vec3f origin, float heading,
                 float look, int me, float rise, float run);

// Whether a ledge lies within 64 units of him on any of four sides: he stands on a walkway.
bool ledge_beside(const ge::shooter::Server& sv, ge::shooter::Vec3f origin, int me);

// The keys that take player `me` at `at`, viewing along `yaw`, away from what is before him:
// straight back (the side key left as it is), else back and across, else across, the side `side`
// (-1 left, +1 right) first; false and nothing changed with a wall, a drop or a liquid on every
// way.
bool back_off_keys(const ge::shooter::Server& sv, ge::shooter::Vec3f at, float yaw, int side,
                   int me, ge::shooter::MoveCmd& cmd);

// The landing on `cmd`: true while it holds (out of the water, `f.landing` set and not yet
// reached or timed out), the axes set straight at the exit node; reaching it ends the landing.
bool fighter_landing(Fighter& f, const ge::shooterbots::BotView& s, int me, double t,
                     sh::MoveCmd& cmd);

// Swimming in a pit no link climbs out of, with the water risen (base3's shaft, flooded by the
// button at its foot): the node nearest `at` it has not reached that the water floats it to, up the
// open water to the node's height and across to it; -1 none.
int32_t rise_to(const Fighter& f, const ge::shooterbots::BotView& s, int me, sh::Vec3f at);

// The side key's change on the finished `cmd`: a turn of the side key round held off 1 to 3
// commands (no side key) unless this one is clean; nothing on a proven jump.
void fighter_keys(Fighter& f, sh::MoveCmd& cmd);

}  // namespace ge::shooterbots
