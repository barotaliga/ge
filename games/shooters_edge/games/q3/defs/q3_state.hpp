// QUAKE III ARENA'S SHARED RECORDS: the three plain records every half of the game passes around,
// laid out once so the move, the rules, the wire and a compiled module's host all read the same
// bytes. Each is a standard-layout aggregate of 32-bit integers and floats (the command ends in
// four bytes), in the order and at the offsets a compiled game module keeps them in its own
// memory, so a host copies one in or out whole and a wire table addresses a field by its offset.
//
//  - `Q3Command` (24 bytes): what a client asks for in one frame: the time it was made, where it
//    looks (each angle a wrapping 16-bit turn, stored in an int), its buttons, the weapon it
//    wants, and its three move wishes as signed bytes.
//  - `Q3Trajectory` (36 bytes): a path a thing follows without being resent: a kind, a start
//    time, a length, a start value and a rate. An entity has one for its place and one for its
//    angles.
//  - `Q3EntityState` (208 bytes): what a client is told of one entity.
//  - `Q3PlayerState` (468 bytes): everything the move and the client's prediction keep of one
//    player. The last four fields are never sent: a client's copy of them is its own.
//
// The meaning of a field's values (move types, flags, events, stats' slots) belongs to the piece
// that sets it (q3_move.hpp and the module's rules); this file is only the shape. Angles are
// degrees, times milliseconds, lengths the map's units.
//
// ge:summary Quake III Arena's shared records: the command, trajectory, entity and player state
// ge:keywords q3 q3-state player-state entity-state usercmd command trajectory layout offsets
// ge:keywords standard-layout wire-fields module-memory q3_command q3_trajectory q3_entity_state
// ge:keywords q3_player_state stats persistant powerups ammo delta-angles events
// ge:skill classic shooter
// ge:test tests/classic_q3_state_test.cpp
#pragma once

#include "shooters_edge/games/q3/defs/q3_built.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ge::classic {

// The slots of a player's four counted arrays, and the events a player state holds at once.
inline constexpr int kQ3MaxStats = 16;
inline constexpr int kQ3MaxPersistant = 16;
inline constexpr int kQ3MaxPowerups = 16;
inline constexpr int kQ3MaxWeapons = 16;
inline constexpr int kQ3MaxPlayerEvents = 2;

// Entity numbers: ten bits on the wire. The last two name no entity and the world.
inline constexpr int kQ3EntityBits = 10;
inline constexpr int kQ3MaxEntities = 1 << kQ3EntityBits;
inline constexpr int kQ3EntityNone = kQ3MaxEntities - 1;
inline constexpr int kQ3EntityWorld = kQ3MaxEntities - 2;
inline constexpr int kQ3MaxClients = 64;

// One client frame's wish.
struct Q3Command {
  int32_t server_time;  // ms: the server time this command was made for
  int32_t angles[3];    // pitch, yaw, roll as 16-bit turns (65536 a full turn); delta_angles added
  int32_t buttons;
  uint8_t weapon;       // the weapon wanted
  int8_t forward_move;  // -127..127
  int8_t right_move;
  int8_t up_move;
};

// How a `Q3Trajectory` runs from its start.
enum Q3TrajectoryKind : int32_t {  // NOLINT(performance-enum-size): 32 bits in the game's state
  kQ3TrStationary = 0,             // rests at base
  kQ3TrInterpolate = 1,            // rests at base; the client eases between the frames it is told
  kQ3TrLinear = 2,                 // base + delta × seconds since `time`
  kQ3TrLinearStop = 3,             // linear until `duration` has passed, then rests
  kQ3TrSine = 4,                   // base + delta × sin(turns of `duration`)
  kQ3TrGravity = 5,                // linear, falling by the game's gravity
};

struct Q3Trajectory {
  int32_t kind;      // Q3TrajectoryKind
  int32_t time;      // ms: when it starts
  int32_t duration;  // ms: 0 for the kinds that never stop
  float base[3];
  float delta[3];  // the rate (units or degrees a second), or the sine's reach
};

// What a client is told of one entity.
struct Q3EntityState {
  int32_t number;  // the entity's index
  int32_t type;    // the entity kind; an event entity adds the event's number to the last kind
  int32_t flags;
  Q3Trajectory pos;   // its place
  Q3Trajectory apos;  // its angles
  int32_t time;
  int32_t time2;
  float origin[3];
  float origin2[3];
  float angles[3];
  float angles2[3];
  int32_t other_entity;  // a shot's source and such
  int32_t other_entity2;
  int32_t ground_entity;   // kQ3EntityNone in the air
  int32_t constant_light;  // red + (green << 8) + (blue << 16) + (intensity << 24)
  int32_t loop_sound;      // a sound's index, played while it is set
  int32_t model;           // a model's index; an inline model's number when `solid` says brush
  int32_t model2;
  int32_t client;  // 0..kQ3MaxClients-1: a player or a corpse
  int32_t frame;
  int32_t solid;  // the box packed for a predicting client, or the brush-model mark
  int32_t event;  // a one-shot effect, with a sequence in its high bits
  int32_t event_parm;
  int32_t powerups;  // a player's: one bit a power
  int32_t weapon;
  int32_t legs_anim;  // with a toggle bit that restarts the same animation
  int32_t torso_anim;
  int32_t generic1;
};

// Everything kept of one player between commands.
struct Q3PlayerState {
  int32_t command_time;  // ms: the server time of the last command run
  int32_t move_type;
  int32_t bob_cycle;  // the view's bob and the footsteps
  int32_t move_flags;
  int32_t move_time;  // ms: the clock of whichever timed flag is set

  float origin[3];
  float velocity[3];
  int32_t weapon_time;  // ms until the weapon may act again
  int32_t gravity;
  int32_t speed;
  int32_t delta_angles[3];  // added to a command's angles; set by spawns and teleporters

  int32_t ground_entity;  // kQ3EntityNone in the air

  int32_t legs_timer;  // ms: no lower-priority animation until it runs out
  int32_t legs_anim;
  int32_t torso_timer;
  int32_t torso_anim;

  int32_t movement_dir;  // 0..7: the move's direction against the view, to turn the legs

  float grapple_point[3];

  int32_t entity_flags;  // copied to the entity state's flags

  int32_t event_sequence;  // counts the move's events; the low bits pick the slot
  int32_t events[kQ3MaxPlayerEvents];
  int32_t event_parms[kQ3MaxPlayerEvents];

  int32_t external_event;  // an event another source put on the player
  int32_t external_event_parm;
  int32_t external_event_time;

  int32_t client;
  int32_t weapon;
  int32_t weapon_state;

  float view_angles[3];
  int32_t view_height;

  int32_t damage_event;  // a change tells the client to read the three below
  int32_t damage_yaw;
  int32_t damage_pitch;
  int32_t damage_count;

  int32_t stats[kQ3MaxStats];
  int32_t persistant[kQ3MaxPersistant];  // kept through a death
  int32_t powerups[kQ3MaxPowerups];      // ms: the level time each runs out
  int32_t ammo[kQ3MaxWeapons];

  int32_t generic1;
  int32_t loop_sound;
  int32_t jumppad_entity;  // the jump pad touched this frame

  // Never sent.
  int32_t ping;
  int32_t move_frame_count;
  int32_t jumppad_frame;
  int32_t entity_event_sequence;
};

static_assert(std::is_standard_layout_v<Q3Command> && sizeof(Q3Command) == 24);
static_assert(std::is_standard_layout_v<Q3Trajectory> && sizeof(Q3Trajectory) == 36);
static_assert(std::is_standard_layout_v<Q3EntityState> && sizeof(Q3EntityState) == 208);
static_assert(std::is_standard_layout_v<Q3PlayerState> && sizeof(Q3PlayerState) == 468);
static_assert(offsetof(Q3Command, weapon) == 20 && offsetof(Q3Command, up_move) == 23);
static_assert(offsetof(Q3EntityState, pos) == 12 && offsetof(Q3EntityState, origin) == 92);
static_assert(offsetof(Q3EntityState, solid) == 176 && offsetof(Q3EntityState, generic1) == 204);
static_assert(offsetof(Q3PlayerState, origin) == 20 && offsetof(Q3PlayerState, events) == 112);
static_assert(offsetof(Q3PlayerState, stats) == 184 && offsetof(Q3PlayerState, ammo) == 376);
static_assert(offsetof(Q3PlayerState, ping) == 452);

}  // namespace ge::classic
