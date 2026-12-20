/*
THE MOVE'S ORACLE, the records both sides share (porting/parity/rtcw-move/README.md). Plain C, read
by harness.c (compiled with the reference's move) and by recorder.cpp (compiled with ours). Every
field of the reference's player state is here under our name, a superset of both releases' (a
field one release lacks stays 0), so neither side needs the other's headers.
*/
#ifndef RTCW_ORACLE_IO_H
#define RTCW_ORACLE_IO_H

#ifdef __cplusplus
extern "C" {
#endif

enum { kOracleEvents = 4, kOracleList = 16, kOracleWeapons = 64, kOracleTouch = 32 };

typedef struct RtcwOracleState {
	int command_time, move_type, bob_cycle, move_flags, move_time;
	float origin[3], velocity[3];
	int weapon_time, weapon_delay, grenade_time_left, gravity;
	float lean;
	int speed, delta_angles[3], ground_entity;
	int legs_timer, legs_anim, torso_timer, torso_anim, movement_dir, entity_flags;
	int event_sequence, events[kOracleEvents], event_parms[kOracleEvents];
	int old_event_sequence, external_event, external_event_parm, external_event_time;
	int client, weapon, weapon_state, item;
	float view_angles[3];
	int view_height, damage_event, damage_yaw, damage_pitch, damage_count;
	int stats[kOracleList], persistant[kOracleList], powerups[kOracleList];
	int ammo[kOracleWeapons], ammo_clip[kOracleWeapons], holdable[kOracleList], holding;
	int weapons[2];
	float mins[3], maxs[3], crouch_max_z, crouch_view_height, stand_view_height, dead_view_height;
	float run_speed_scale, sprint_speed_scale, crouch_speed_scale;
	int view_locked, view_locked_entity;
	float friction;
	int ai_character, team, gun_fx, fire_start, cursor_hint, cursor_hint_value;
	int ping, move_frame_count, entity_event_sequence, sprint_time, sprint_exert_time;
	int class_weapon_time, jump_time, weapon_anim_timer, weapon_anim, released_fire;
	float aim_spread_float;
	int aim_spread, last_fire_time, quick_grenade_time, lean_stop_time;
	int weapon_heats[kOracleWeapons], weapon_heat, venom_time;
	int accuracy_show, accuracy_hide, ai_state;
	float footstep_count;
	int identify_client;
} RtcwOracleState;

typedef struct RtcwOracleCommand {
	int server_time, angles[3];
	int buttons, weapon_buttons, weapon, holdable;
	int forward_move, right_move, up_move, kick;
	int client_damage, class_setup, identify_client;
} RtcwOracleCommand;

typedef struct RtcwOracleMove {
	/* in */
	RtcwOracleCommand cmd, old_cmd;
	int trace_mask, no_footsteps, no_weapon_clips, gauntlet_hit, fixed, fixed_msec;
	int auto_reload, block_center_view_time; /* multiplayer's extension record (the second: in and out) */
	/* out */
	int touch_count, touch[kOracleTouch];
	float mins[3], maxs[3];
	int water_type, water_level;
	float xy_speed;
} RtcwOracleMove;

typedef struct RtcwOracleTrace {
	int all_solid, start_solid;
	float fraction, end[3], normal[3];
	int surface_flags, contents, entity;
} RtcwOracleTrace;

/* What the host answers the move with: the world, the math, the messages. */
typedef struct RtcwOracleHost {
	void *ctx;
	void ( *trace )( void *ctx, RtcwOracleTrace *out, const float start[3], const float mins[3],
					 const float maxs[3], const float end[3], int pass, int mask );
	int ( *contents )( void *ctx, const float point[3], int pass );
	double ( *sin )( double );
	double ( *cos )( double );
	double ( *atan2 )( double, double );
	double ( *sqrt )( double );
	int ( *rand )( void *ctx ); /* 0..0x7fff: the move's own dice (a sound's pick, the aim's spread) */
	void ( *print )( void *ctx, const char *text, int error );
	/* the server settings the move reads */
	int gametype, reloading, soldier_charge_ms, engineer_charge_ms, medic_charge_ms,
		lieutenant_charge_ms;
} RtcwOracleHost;

/* The harness library's entry points (dlsym'd by the recorder). */
typedef int ( *RtcwOracleInitFn )( const RtcwOracleHost *host, int state_size, int move_size );
typedef void ( *RtcwOracleMoveFn )( RtcwOracleState *ps, RtcwOracleMove *m );
typedef void ( *RtcwOracleWeaponFn )( RtcwOracleState *ps, RtcwOracleMove *m, int part );

#ifdef __cplusplus
}
#endif

#endif
