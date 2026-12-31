// QUAKE III ARENA'S PLAYER MOVE: one command moves one player state through a world, as the
// game's server and its predicting client both run it, so the two agree to the bit. The state is
// the shared record (`Q3PlayerState`, q3_state.hpp); the world is the caller's (`Q3World`: a box
// trace and the contents at a point), so the same move runs over a map's brushes and patches,
// over a server's entities and over a test's boxes.
//
// One command (`q3_move`): a command older than the state's time does nothing; one more than a
// second ahead moves the state's time up to a second behind it. The time between is cut into
// steps of at most 66 ms (or `fixed_msec`), each one move of its own; a jump held through a step
// holds the next steps' up wish at 20.
//
// One step, in order:
//  1. the outputs cleared; a dead player's trace mask loses bodies; a run (a wish over 64) clears
//     the walking button; the talk and firing flags; the respawn hold ends when attack and use are
//     both up; a talking player's other buttons and wishes are dropped.
//  2. the step's milliseconds (1..200) and seconds (× 0.001); the view (`q3_view_angles`): each
//     angle the command's plus the state's delta as a wrapping 16-bit turn, the pitch held within
//     16000 by moving the delta; the view's three axes.
//  3. a spectator ducks and flies, stopped by walls; a noclip player flies through them; the
//     frozen and an intermission do nothing more.
//  4. the water level at three heights (feet, waist, eyes); the box and view height (standing,
//     ducked where the standing box does not fit or the up wish is negative, dead); the ground a
//     quarter unit below: none in free fall, none when thrown off it at more than 10, a slope
//     steeper than 0.7 a ground plane to slide on but nothing to stand on; a landing ends a water
//     jump, plays its landing by how hard it was, and after a fall of over 200 starts a 250 ms
//     landing timer (which nothing in the move waits for: a jump goes at once).
//  5. the dead slow by 20 a step on the ground; the timers drop by the step.
//  6. one of: flight (the power); the grapple's pull, then the air move; a water jump under way;
//     the water move at waist depth or more; the walk; the air move. The walk jumps first (270
//     up, the button let go before the next), takes friction, turns the wish onto the ground
//     plane, caps it ducked and in water, accelerates by 10 (by 1 on a slick surface or while
//     knocked back) and slides with steps of up to 18; the air move accelerates by 1 against the
//     wish's own direction only, which is what lets a turning jump gain speed.
//  7. the gesture; the ground and water again; the weapon (holdable use, the switch down and up,
//     the fire with its ammo and reload time, a third faster with haste); the torso and the legs'
//     animations with the bob cycle and its footsteps; the water's four events.
//  8. the velocity rounded to whole units a second, halves to even.
//
// Precision: every operation is a 32-bit float one in the order written (q3_move.cpp says where a
// double enters: the square roots, sines and cosines, each rounded to float).
// Pure and allocation-free. Held to recordings of the game's own compiled move, bit for bit, by
// tests/classic_q3_move_test.cpp (tests/golden/classic_q3_move.txt).
//
// ge:summary Quake III Arena's player move: one command over a world callback, bit for bit
// ge:keywords q3 q3-move player-move strafe-jump air-accelerate friction step-slide clip-velocity
// ge:keywords overclip ground-trace water-level water-jump duck crash-land jump-held fixed-step
// ge:keywords weapon-time holdable footsteps bob-cycle view-angles delta-angles snap grapple
// ge:keywords flight spectator noclip q3_move q3_world q3_trace touch jump-pad launch
// ge:skill classic shooter move
// ge:test tests/classic_q3_move_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstdint>

#include "shooter/body_boxes.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"

namespace ge::bsp {
class BrushTracer;
}
namespace ge::shooter {
struct CollisionSet;
}

namespace ge::classic {

using ge::shooter::Vec3f;

// The move's own numbers.
inline constexpr float kQ3StopSpeed = 100, kQ3DuckScale = 0.25f, kQ3SwimScale = 0.5f;
inline constexpr float kQ3Accelerate = 10, kQ3AirAccelerate = 1, kQ3WaterAccelerate = 4,
                       kQ3FlyAccelerate = 8;
inline constexpr float kQ3Friction = 6, kQ3WaterFriction = 1, kQ3FlightFriction = 3,
                       kQ3SpectatorFriction = 5;
inline constexpr float kQ3MinWalkNormal = 0.7f;  // a ground plane's z below this is too steep
inline constexpr float kQ3Overclip = 1.001f;     // a clipped velocity leaves the plane by this
inline constexpr int32_t kQ3StepSize = 18, kQ3JumpVelocity = 270;
inline constexpr int32_t kQ3LandTimer = 130, kQ3GestureTimer = 34 * 66 + 50;
inline constexpr int32_t kQ3BoxMinZ = -24;
inline constexpr int32_t kQ3ViewStand = 26, kQ3ViewDucked = 12, kQ3ViewDead = -16;
inline constexpr int32_t kQ3DefaultGravity = 800, kQ3DefaultSpeed = 320;
inline constexpr int32_t kQ3MoveFrameBits = 6;  // `move_frame_count` wraps at 64

// One trace's answer, as the world gives it.
struct Q3Trace {
  bool all_solid = false, start_solid = false;
  float fraction = 1;
  Vec3f end;
  Vec3f normal;  // the plane hit
  int32_t surface_flags = 0;
  int32_t contents = 0;
  int32_t entity = kQ3EntityNone;  // the entity hit: kQ3EntityWorld for the map
};

// The world a move collides through: a box from `start` to `end` against everything `mask`
// names but the entity `pass` (the player itself), and the contents at a point.
struct Q3World {
  void* ctx = nullptr;
  Q3Trace (*trace)(void* ctx, Vec3f start, Vec3f mins, Vec3f maxs, Vec3f end, int32_t pass,
                   int32_t mask) = nullptr;
  int32_t (*contents)(void* ctx, Vec3f point, int32_t pass) = nullptr;
  // The contents bit a ladder's brushes carry, climbed by the rule every move shares
  // (shooter/ladder.hpp); 0: the map has none (Quake III's own maps).
  int32_t ladder = 0;
};

inline constexpr int kQ3MaxTouch = 32;

// The ground, air and water a server runs its players' bodies on, the game's own by default.
// Classic remix's `sv_physics` gives a body another game's: Quake's brakes at 4 and steers the air
// at 10 against a wish held to 30 (its strafing rule), swims at 0.7 of the run through water that
// brakes at 4 and leaves the water at 310; Quake II's waits out a landing before the next jump.
// Both add a jump to a rise the body still has (the stair's double jump, with a collision set
// that climbs a step in the air). A client predicts on the feel its server names.
struct Q3Feel {
  float friction = kQ3Friction;
  float stop_speed = kQ3StopSpeed;  // friction brakes as if at least this fast
  float accelerate = kQ3Accelerate;
  float air_accelerate = kQ3AirAccelerate;
  float air_wish_cap = 0;  // above 0: the air's gain is measured against a wish held to this
  float swim_scale = kQ3SwimScale;
  float water_friction = kQ3WaterFriction;
  float water_jump = 350;  // the speed up a jump out of water onto a bank gives
  float water_accelerate = kQ3WaterAccelerate;
  // A jump from ground met while still rising adds to the rise, never less than the jump's own
  // speed. False: the jump's speed whatever the body had.
  bool jump_adds = false;
  // The landing pause, ms: after landing faster than 200 down (`land_pause_ms`) or 400 down
  // (`hard_land_pause_ms`) the next jump waits this long. 0: the next jump comes at once.
  int16_t land_pause_ms = 0, hard_land_pause_ms = 0;

  bool operator==(const Q3Feel&) const = default;
};

// The weapons' clocks when a match wears another game's weapons (classic remix): by the weapon's
// number, the time a shot adds (0: the weapon's own) and the rounds it takes (a shot with fewer
// left takes what is left). `raise_ms` and `drop_ms`: how long the weapon takes up and down (0: the
// game's own). `swings`: the first weapon fires on the press, touching or not.
struct Q3WornClock {
  int32_t refire_ms[kQ3MaxWeapons] = {};
  int32_t cost[kQ3MaxWeapons] = {};
  int32_t raise_ms[kQ3MaxWeapons] = {};
  int32_t drop_ms[kQ3MaxWeapons] = {};
  bool swings = false;
};

// What the body met on its way through a command, for a server's look at its moves: each a bit of
// `Q3Move::met`.
enum Q3MoveMet : uint8_t {
  kQ3MetStuck = 1,     // it began inside something solid and found no way out
  kQ3MetLeft = 2,      // it walked off a drop deeper than a step
  kQ3MetThrown = 4,    // it was thrown up off the ground
  kQ3MetSteep = 8,     // it stood on ground too steep to stand on
  kQ3MetLanded = 16,   // it came down onto ground
  kQ3MetClimbed = 32,  // it climbed a step
};

struct Q3Move {
  // In. The move may rewrite `cmd` (a talking player's wishes, a held jump's up wish) and
  // `trace_mask` (a dead player's).
  Q3Command cmd{};
  int32_t trace_mask = kQ3MaskPlayerSolid;
  bool no_footsteps = false;  // the server's setting: no footstep events
  bool gauntlet_hit = false;  // the gauntlet touches someone: it only fires then
  int32_t fixed_msec = 0;     // above 0: steps of this length, not of up to 66 ms
  // The collision set the body runs over (shooter/collision.hpp); null: the game's own.
  const ge::shooter::CollisionSet* collision = nullptr;
  // The boxes the body stands, crouches and lies dead in (shooter/body_boxes.hpp); null: the
  // game's own.
  const ge::shooter::BodyBoxes* body = nullptr;
  Q3Feel feel{};
  const Q3WornClock* worn = nullptr;  // another game's weapons in the slots; null: the game's own
  // Out, of the last step run.
  int32_t touch_count = 0;
  int32_t touch[kQ3MaxTouch] = {};  // the entities touched, each once; never the world
  Vec3f mins, maxs;                 // the box
  int32_t water_type = 0;           // the contents at the feet when in a liquid
  int32_t water_level = 0;          // 0 dry, 1 feet, 2 waist, 3 eyes
  float xy_speed = 0;
  uint8_t met = 0;  // `Q3MoveMet` bits, over every slice of the command
};

// Runs `m.cmd` on `ps`.
void q3_move(Q3PlayerState& ps, Q3Move& m, const Q3World& world);

// A jump pad touched (a trigger's, by whoever finds the touch: the rules on a server, the
// prediction on a client): the pad's launch becomes the velocity whole, and a pad not touched on
// the command before raises the pad's event, its parameter 1 for a launch steeper than 45
// degrees and 0 for a flatter one. Only a living, playing player without the flight power is
// launched. `pad` is the pad's entity number; the caller forgets it (`jumppad_entity` and
// `jumppad_frame` to 0) once a command passes with no touch.
void q3_touch_jump_pad(Q3PlayerState& ps, int32_t pad, Vec3f launch);

// The view a command gives a state, alone (step 2's): for a view that turns with no move run.
void q3_view_angles(Q3PlayerState& ps, const Q3Command& cmd);

// The view's three axes from its angles (pitch, yaw, roll in degrees): the aim a shot takes.
ge::shooter::ViewAxes q3_view_axes(const float angles[3]);

// A float rounded to a whole number, halves to even, a zero result +0: the move's last act on
// each part of the velocity.
float q3_snap(float v);

// An angle in degrees as a command's 16-bit turn, and back.
inline int32_t q3_angle_to_short(float degrees) {
  return static_cast<int32_t>(degrees * 65536 / 360) & 65535;
}
inline float q3_short_to_angle(int32_t turn) { return static_cast<float>(turn) * (360.0f / 65536); }

// Queues an event on a player state: the low bit of the sequence picks the slot.
inline void q3_add_event(Q3PlayerState& ps, int32_t event, int32_t parm) {
  ps.events[ps.event_sequence & (kQ3MaxPlayerEvents - 1)] = event;
  ps.event_parms[ps.event_sequence & (kQ3MaxPlayerEvents - 1)] = parm;
  ++ps.event_sequence;
}

// A world of brushes for a move: the map's own model, every hit the world's.
struct Q3BrushWorld {
  ge::bsp::BrushTracer* tracer = nullptr;
  Q3World world();
};

}  // namespace ge::classic
