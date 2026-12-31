// RETURN TO CASTLE WOLFENSTEIN'S SHARED RECORDS: the three plain records the wire, the move and the
// client pass around. Both releases use the same three records; a field only one release sends is
// zero in the other's.
//
//  - `RtcwCommand`: what a client asks for in one frame: the time it was made, where it looks
//    (each angle a wrapping 16-bit turn), its buttons and weapon buttons, the weapon and the held
//    item it wants, its three move wishes and its kick as signed bytes; then what one release adds
//    (single player: the damage the client reports; multiplayer: the class setup flag and the
//    client it identifies under its crosshair).
//  - `RtcwTrajectory`: a path a thing follows without being resent: a kind, a start time, a length,
//    a start value and a rate.
//  - `RtcwEntityState`: what a client is told of one entity: the arena family's fields and the
//    ones this game adds (a light's intensity, the second model, a density, the damage flags,
//    burning, the cast's character, team and alert state, three effect times, the move's
//    animation kind).
//  - `RtcwPlayerState`: everything the move and the client's prediction keep of one player: the
//    arena family's fields, the lean, the delayed shot and the grenade's fuse, the box and the view
//    heights by stance, the speed scales, the locked view, burning, the weapon's heat and spread,
//    the hint under the crosshair, and its six lists (stats, kept values, powerups, held items, and
//    the ammo carried and in the clip of each of 64 weapons).
//
// These records are laid out for this engine: every field a whole 32-bit word (a float or an int),
// so a field table names a field by its word; nothing else depends on the order. The meaning of a
// field's values belongs to the piece that sets it. Angles are degrees, times milliseconds,
// lengths the map's units.
//
// ge:summary Return to Castle Wolfenstein's records: the command, trajectory, entity, player state
// ge:keywords rtcw wolfenstein rtcw-state player-state entity-state usercmd command trajectory
// ge:keywords rtcw_command rtcw_entity_state rtcw_player_state stats persistant powerups holdable
// ge:keywords ammo ammo-clip lean ai-state wire-fields
// ge:skill classic shooter
// ge:test tests/rtcw_state_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace ge::classic {

// The lengths of a player's lists, and the events a record holds at once.
inline constexpr int kRtcwListEntries = 16;  // stats, kept values, powerups, held items
inline constexpr int kRtcwMaxWeapons = 64;   // ammo and clip: one slot a weapon
inline constexpr int kRtcwMaxEvents = 4;

// Entity numbers: ten bits on the wire. The last two name no entity and the world.
inline constexpr int kRtcwEntityBits = 10;
inline constexpr int kRtcwMaxEntities = 1 << kRtcwEntityBits;
inline constexpr int kRtcwEntityNone = kRtcwMaxEntities - 1;
inline constexpr int kRtcwEntityWorld = kRtcwMaxEntities - 2;

// The animation numbers on the wire (with the toggle bit that restarts the same animation).
inline constexpr int kRtcwAnimBits = 10;

// The entity types and flag bits the server reads when it picks what a client is sent.
inline constexpr int32_t kRtcwTypePlayer = 1;
inline constexpr int32_t kRtcwFlagDead = 0x1;
inline constexpr int32_t kRtcwFlagNoDraw = 0x80;            // carries events or sounds, no model
inline constexpr int32_t kRtcwFlagViewingCamera = 0x40000;  // the player watches a camera

// One client frame's wish.
struct RtcwCommand {
  int32_t server_time = 0;     // ms: the server time this command was made for
  int32_t angles[3] = {};      // pitch, yaw, roll as 16-bit turns; the player's delta_angles added
  uint8_t buttons = 0;         // attack, talk, use, walk and the like
  uint8_t weapon_buttons = 0;  // the second fire, reload, lean, zoom and the like
  uint8_t weapon = 0;          // the weapon wanted
  uint8_t holdable = 0;        // the held item wanted
  int8_t forward_move = 0;     // -127..127
  int8_t right_move = 0;
  int8_t up_move = 0;
  int8_t kick = 0;
  uint16_t client_damage = 0;  // single player: damage the client reports
  int8_t class_setup = 0;      // multiplayer: the limbo setup flag
  int8_t identify_client = 0;  // multiplayer: the client under the crosshair
};

// How a `RtcwTrajectory` runs from its start.
enum RtcwTrajectoryKind : int32_t {  // NOLINT(performance-enum-size): a 32-bit wire field
  kRtcwTrStationary = 0,             // rests at base
  kRtcwTrInterpolate = 1,
  kRtcwTrLinear = 2,
  kRtcwTrLinearStop = 3,
  kRtcwTrLinearStopBack = 4,  // as linear-stop, with its own path back
  kRtcwTrSine = 5,
  kRtcwTrGravity = 6,
  kRtcwTrGravityLow = 7,
  kRtcwTrGravityFloat = 8,
  kRtcwTrGravityPaused = 9,  // came to rest; checked now and then for a fall
  kRtcwTrAccelerate = 10,
  kRtcwTrDecelerate = 11,
};

struct RtcwTrajectory {
  int32_t kind = 0;      // RtcwTrajectoryKind
  int32_t time = 0;      // ms: when it starts
  int32_t duration = 0;  // ms
  float base[3] = {};
  float delta[3] = {};
};

// What a client is told of one entity.
struct RtcwEntityState {
  int32_t number = 0;  // the entity's index (not a field: it comes before the delta)
  int32_t type = 0;
  int32_t flags = 0;
  RtcwTrajectory pos;   // its place
  RtcwTrajectory apos;  // its angles
  int32_t time = 0;
  int32_t time2 = 0;
  float origin[3] = {};
  float origin2[3] = {};
  float angles[3] = {};
  float angles2[3] = {};
  int32_t other_entity = 0;
  int32_t other_entity2 = 0;
  int32_t ground_entity = 0;  // kRtcwEntityNone in the air
  int32_t loop_sound = 0;
  int32_t constant_light = 0;  // red, green, blue and intensity, a byte each
  int32_t light_intensity = 0;
  int32_t model = 0;
  int32_t model2 = 0;
  int32_t frame = 0;
  int32_t client = 0;
  int32_t solid = 0;
  int32_t event = 0;
  int32_t event_parm = 0;
  int32_t event_sequence = 0;
  int32_t events[kRtcwMaxEvents] = {};
  int32_t event_parms[kRtcwMaxEvents] = {};
  int32_t powerups = 0;
  int32_t weapon = 0;
  int32_t legs_anim = 0;
  int32_t torso_anim = 0;
  int32_t density = 0;
  int32_t damage_flags = 0;
  int32_t fire_start = 0;  // ms: when it caught fire
  int32_t fire_end = 0;
  int32_t ai_character = 0;
  int32_t team = 0;
  int32_t effect_times[3] = {};
  int32_t ai_state = 0;  // relaxed, query, alert, combat
  int32_t anim_move = 0;
};

// Everything kept of one player between commands.
struct RtcwPlayerState {
  int32_t command_time = 0;  // ms: the server time of the last command run
  int32_t move_type = 0;
  int32_t bob_cycle = 0;
  int32_t move_flags = 0;
  int32_t move_time = 0;
  float origin[3] = {};
  float velocity[3] = {};
  int32_t weapon_time = 0;
  int32_t weapon_delay = 0;       // ms until a delayed shot goes
  int32_t grenade_time_left = 0;  // ms of a held grenade's fuse
  int32_t gravity = 0;
  float lean = 0;  // how far the player leans round a corner
  int32_t speed = 0;
  int32_t delta_angles[3] = {};
  int32_t ground_entity = 0;
  int32_t legs_timer = 0;
  int32_t torso_timer = 0;
  int32_t legs_anim = 0;
  int32_t torso_anim = 0;
  int32_t movement_dir = 0;
  int32_t entity_flags = 0;
  int32_t event_sequence = 0;
  int32_t events[kRtcwMaxEvents] = {};
  int32_t event_parms[kRtcwMaxEvents] = {};
  int32_t client = 0;
  int32_t weapons[2] = {};  // one bit a weapon held, 64 in all
  int32_t weapon = 0;
  int32_t weapon_state = 0;
  int32_t weapon_anim = 0;  // multiplayer only
  float view_angles[3] = {};
  int32_t view_height = 0;
  int32_t damage_event = 0;
  int32_t damage_yaw = 0;
  int32_t damage_pitch = 0;
  int32_t damage_count = 0;
  float mins[3] = {};
  float maxs[3] = {};
  float crouch_max_z = 0;
  float crouch_view_height = 0;
  float stand_view_height = 0;
  float dead_view_height = 0;
  float run_speed_scale = 0;
  float sprint_speed_scale = 0;
  float crouch_speed_scale = 0;
  float friction = 0;
  int32_t view_locked = 0;
  int32_t view_locked_entity = 0;
  int32_t ai_character = 0;
  int32_t team = 0;
  int32_t gun_fx = 0;
  int32_t fire_start = 0;
  int32_t weapon_heat = 0;
  int32_t sprint_time = 0;
  int32_t aim_spread = 0;
  int32_t ai_state = 0;
  int32_t cursor_hint = 0;
  int32_t cursor_hint_value = 0;
  float footstep_count = 0;       // single player only
  int32_t class_weapon_time = 0;  // multiplayer only
  int32_t stats[kRtcwListEntries] = {};
  int32_t persistant[kRtcwListEntries] = {};  // kept through a death
  int32_t powerups[kRtcwListEntries] = {};
  int32_t holdable[kRtcwListEntries] = {};
  int32_t ammo[kRtcwMaxWeapons] = {};
  int32_t ammo_clip[kRtcwMaxWeapons] = {};
};

static_assert(std::is_standard_layout_v<RtcwCommand>);
static_assert(std::is_standard_layout_v<RtcwEntityState> &&
              sizeof(RtcwEntityState) == size_t(72) * 4);
static_assert(std::is_standard_layout_v<RtcwPlayerState> && sizeof(RtcwPlayerState) % 4 == 0);

}  // namespace ge::classic
