// A SHOT SEEN COMING IS STEPPED OUT OF (`shotdodge`): a rocket, a grenade, a monster's bolt in his
// view whose course passes near where he will be is watched for a moment, a person's reaction, and
// then the keys take him off its line until it has gone by: onward, as near the way he was going as
// gets him clear in time, else square off it on the side he is on already, the other when a wall or
// a drop stands there. Before it he walked through every shot that was not part of his fight's own
// weaving (e1m7: Chthon's fire took 40 to 65 a ball).
//
// What he knows of a shot is what a client sees: its model, and its places one after another, off
// which its course is worked out. One behind his back or behind a wall is not known.
//
// The keys are left alone in the air, in water, on a ride and on a proven jump.
//
// ge:summary Sidestepping a shot in flight he can see: rockets, grenades, monsters' bolts
// ge:keywords shot-dodge shotdodge sidestep incoming rocket grenade lavaball bolt projectile avoid
// ge:skill shooterbots bots
// ge:test tests/shooterbots_shot_dodge_test.cpp
#pragma once

#include "bot/brain/bot_view.hpp"
#include "bot/brain/fighter.hpp"
#include "shooter/usercmd.hpp"

namespace ge::shooterbots {

// Where a shot at `at` with course `v` passes a player at `self` running at `run`, on the plan:
// in `in_s` seconds (negative: gone by), his place then less the shot's (`off`).
struct ShotPass {
  double in_s = -1;
  ge::shooter::Vec3f off;
};
ShotPass shot_pass(ge::shooter::Vec3f at, ge::shooter::Vec3f v, ge::shooter::Vec3f self,
                   ge::shooter::Vec3f run);

// The shots in view taken in, and the step off the soonest one's line on `cmd` (its axes alone).
// True when the keys are taken.
bool shot_dodge(Fighter& f, const BotView& s, int me, double t, ge::shooter::MoveCmd& cmd);

// Whether `at` lies within `within` of the line a shot flies from `eye` through `target` and on.
bool near_shot(ge::shooter::Vec3f eye, ge::shooter::Vec3f target, ge::shooter::Vec3f at,
               float within);

// Whether his shot at `target` would set off something he is stepping out of the blast of (a
// barrel beside the monster): he holds it until he is out, as long as there is a way out.
bool burst_on_line(const Fighter& f, const BotView& s, int me, double t, ge::shooter::Vec3f eye,
                   ge::shooter::Vec3f target);

// The keys on `cmd` off what bursts when it is shot (barrels) and has him in its blast, toward the
// place near by that lies the least deep in all their blasts. False with none better than here.
bool step_off_bursts(const Fighter& f, const BotView& s, int me, ge::shooter::MoveCmd& cmd);

// Whether a shot from `eye` at `target` meets what bursts on its way, `near` when one of those has
// him in its blast (power1's wall behind five barrels, shot at from among them: dead at full
// health). From out of their blast it is shot at gladly.
bool burst_before(const Fighter& f, const BotView& s, int me, ge::shooter::Vec3f eye,
                  ge::shooter::Vec3f target, bool& near);

}  // namespace ge::shooterbots
