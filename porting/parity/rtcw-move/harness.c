/*
THE MOVE'S ORACLE, the reference's side (porting/parity/rtcw-move/README.md). Compiled natively
together with the reference's own move (bg_pmove.c, bg_slidemove.c), its item and animation tables
and its math into one shared library the recorder loads. It adds no behaviour: it copies a player
state and a command in, runs Pmove, copies them out, and asks the host for every trace, point's
contents, sine, cosine, arc tangent, square root and random number, the way the game's own module asks its
server and its libm.

The animation data is the least the move runs on: every client has one model holding one still
animation (no speed, so footsteps keep the move's own timing) and no script items, so the move's
animation events play nothing and its conditions are written and never read back.

RTCW_MP builds it against the multiplayer release (its pmove_t carries the server settings and
the mounted gun's record).
*/
/* The reference's move, compiled into this file so its weapon step and its aim's spread (its own
file's) can be run alone (rtcw_oracle_weapon, below). It brings the game's headers with it. */
#include "bg_pmove.c"

#include "harness_io.h"

#define EXPORT __attribute__( ( visibility( "default" ) ) )

static RtcwOracleHost host;
static playerState_t ps;
static pmove_t pmv;
#ifndef RTCW_MP
static animModelInfo_t empty_model; /* the multiplayer release holds its models in the record */
#endif
static animScriptData_t scripts;
#ifdef RTCW_MP
static pmoveExt_t pmext;
#endif

/* The settings the move reads as the game's own console variables. */
vmCvar_t g_gametype, g_reloading, g_soldierChargeTime, g_engineerChargeTime;

/* The math the move calls, answered by the host (the library keeps libm's names to itself). */
double sin( double x ) { return host.sin( x ); }
double cos( double x ) { return host.cos( x ); }
double atan2( double y, double x ) { return host.atan2( y, x ); }
double sqrt( double x ) { return host.sqrt( x ); }
int rand( void ) { return host.rand( host.ctx ); }
float sinf( float x ) { return (float)host.sin( x ); }
float cosf( float x ) { return (float)host.cos( x ); }
float sqrtf( float x ) { return (float)host.sqrt( x ); }

static void host_trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs,
						const vec3_t end, int passEntityNum, int contentMask ) {
	RtcwOracleTrace t;
	memset( &t, 0, sizeof( t ) );
	host.trace( host.ctx, &t, start, mins, maxs, end, passEntityNum, contentMask );
	memset( results, 0, sizeof( *results ) );
	results->allsolid = t.all_solid;
	results->startsolid = t.start_solid;
	results->fraction = t.fraction;
	VectorCopy( t.end, results->endpos );
	VectorCopy( t.normal, results->plane.normal );
	results->surfaceFlags = t.surface_flags;
	results->contents = t.contents;
	results->entityNum = t.entity;
}

static int host_contents( const vec3_t point, int passEntityNum ) {
	return host.contents( host.ctx, point, passEntityNum );
}

/* The server's snap of a vector, which the end of each move asks for: each axis to the nearest
whole number, halves to even, as the machine's rounding mode leaves them. */
void trap_SnapVector( float *v ) {
	int axis;
	for ( axis = 0; axis < 3; axis++ ) {
		v[axis] = (float)lrint( v[axis] );
	}
}

/* The multiplayer release reads one console variable this way (whether to print events): unset. */
void trap_Cvar_VariableStringBuffer( const char *var_name, char *buffer, int bufsize ) {
	if ( bufsize > 0 ) {
		buffer[0] = 0;
	}
}

void QDECL Com_Error( int level, const char *error, ... ) {
	char text[1024];
	va_list args;
	va_start( args, error );
	vsnprintf( text, sizeof( text ), error, args );
	va_end( args );
	host.print( host.ctx, text, 1 );
}

void QDECL Com_Printf( const char *msg, ... ) {
	char text[1024];
	va_list args;
	va_start( args, msg );
	vsnprintf( text, sizeof( text ), msg, args );
	va_end( args );
	host.print( host.ctx, text, 0 );
}

#define COPY3( d, s ) ( ( d )[0] = ( s )[0], ( d )[1] = ( s )[1], ( d )[2] = ( s )[2] )
#define COPYN( d, s, n ) memcpy( ( d ), ( s ), sizeof( ( d )[0] ) * ( n ) )

/* One direction of the state's copy: TO is 1 for the oracle's record into the reference's. */
#define STATE_FIELDS( P, O ) \
	F( P.commandTime, O.command_time ); F( P.pm_type, O.move_type ); F( P.bobCycle, O.bob_cycle ); \
	F( P.pm_flags, O.move_flags ); F( P.pm_time, O.move_time ); V( P.origin, O.origin ); \
	V( P.velocity, O.velocity ); F( P.weaponTime, O.weapon_time ); \
	F( P.weaponDelay, O.weapon_delay ); F( P.grenadeTimeLeft, O.grenade_time_left ); \
	F( P.gravity, O.gravity ); F( P.leanf, O.lean ); F( P.speed, O.speed ); \
	V( P.delta_angles, O.delta_angles ); F( P.groundEntityNum, O.ground_entity ); \
	F( P.legsTimer, O.legs_timer ); F( P.legsAnim, O.legs_anim ); F( P.torsoTimer, O.torso_timer ); \
	F( P.torsoAnim, O.torso_anim ); F( P.movementDir, O.movement_dir ); F( P.eFlags, O.entity_flags ); \
	F( P.eventSequence, O.event_sequence ); N( P.events, O.events, MAX_EVENTS ); \
	N( P.eventParms, O.event_parms, MAX_EVENTS ); F( P.oldEventSequence, O.old_event_sequence ); \
	F( P.externalEvent, O.external_event ); F( P.externalEventParm, O.external_event_parm ); \
	F( P.externalEventTime, O.external_event_time ); F( P.clientNum, O.client ); \
	F( P.weapon, O.weapon ); F( P.weaponstate, O.weapon_state ); F( P.item, O.item ); \
	V( P.viewangles, O.view_angles ); F( P.viewheight, O.view_height ); \
	F( P.damageEvent, O.damage_event ); F( P.damageYaw, O.damage_yaw ); \
	F( P.damagePitch, O.damage_pitch ); F( P.damageCount, O.damage_count ); \
	N( P.stats, O.stats, MAX_STATS ); N( P.persistant, O.persistant, MAX_PERSISTANT ); \
	N( P.powerups, O.powerups, MAX_POWERUPS ); N( P.ammo, O.ammo, MAX_WEAPONS ); \
	N( P.ammoclip, O.ammo_clip, MAX_WEAPONS ); N( P.holdable, O.holdable, 16 ); \
	F( P.holding, O.holding ); N( P.weapons, O.weapons, 2 ); V( P.mins, O.mins ); \
	V( P.maxs, O.maxs ); F( P.crouchMaxZ, O.crouch_max_z ); \
	F( P.crouchViewHeight, O.crouch_view_height ); F( P.standViewHeight, O.stand_view_height ); \
	F( P.deadViewHeight, O.dead_view_height ); F( P.runSpeedScale, O.run_speed_scale ); \
	F( P.sprintSpeedScale, O.sprint_speed_scale ); F( P.crouchSpeedScale, O.crouch_speed_scale ); \
	F( P.viewlocked, O.view_locked ); F( P.viewlocked_entNum, O.view_locked_entity ); \
	F( P.friction, O.friction ); F( P.aiChar, O.ai_character ); F( P.teamNum, O.team ); \
	F( P.gunfx, O.gun_fx ); F( P.onFireStart, O.fire_start ); \
	F( P.serverCursorHint, O.cursor_hint ); F( P.serverCursorHintVal, O.cursor_hint_value ); \
	F( P.ping, O.ping ); F( P.pmove_framecount, O.move_frame_count ); \
	F( P.entityEventSequence, O.entity_event_sequence ); F( P.sprintTime, O.sprint_time ); \
	F( P.sprintExertTime, O.sprint_exert_time ); F( P.classWeaponTime, O.class_weapon_time ); \
	F( P.jumpTime, O.jump_time ); F( P.weapAnimTimer, O.weapon_anim_timer ); \
	F( P.weapAnim, O.weapon_anim ); F( P.releasedFire, O.released_fire ); \
	F( P.aimSpreadScaleFloat, O.aim_spread_float ); F( P.aimSpreadScale, O.aim_spread ); \
	F( P.lastFireTime, O.last_fire_time ); F( P.quickGrenTime, O.quick_grenade_time ); \
	F( P.leanStopDebounceTime, O.lean_stop_time ); N( P.weapHeat, O.weapon_heats, MAX_WEAPONS ); \
	F( P.curWeapHeat, O.weapon_heat ); F( P.venomTime, O.venom_time ); F( P.aiState, O.ai_state ); \
	RELEASE_FIELDS( P, O )

#ifdef RTCW_MP
#define RELEASE_FIELDS( P, O ) F( P.identifyClient, O.identify_client )
#else
#define RELEASE_FIELDS( P, O ) \
	F( P.accShowBits, O.accuracy_show ); F( P.accHideBits, O.accuracy_hide ); \
	F( P.footstepCount, O.footstep_count )
#endif

static void state_in( const RtcwOracleState *o ) {
	memset( &ps, 0, sizeof( ps ) );
#define F( p, q ) ( p = q )
#define V( p, q ) COPY3( p, q )
#define N( p, q, n ) COPYN( p, q, n )
	STATE_FIELDS( ps, ( *o ) );
#undef F
#undef V
#undef N
}

static void state_out( RtcwOracleState *o ) {
#define F( p, q ) ( q = p )
#define V( p, q ) COPY3( q, p )
#define N( p, q, n ) COPYN( q, p, n )
	STATE_FIELDS( ps, ( *o ) );
#undef F
#undef V
#undef N
}

static void command_in( usercmd_t *c, const RtcwOracleCommand *o ) {
	memset( c, 0, sizeof( *c ) );
	c->serverTime = o->server_time;
	c->buttons = (byte)o->buttons;
	c->wbuttons = (byte)o->weapon_buttons;
	c->weapon = (byte)o->weapon;
	c->holdable = (byte)o->holdable;
	COPY3( c->angles, o->angles );
	c->forwardmove = (signed char)o->forward_move;
	c->rightmove = (signed char)o->right_move;
	c->upmove = (signed char)o->up_move;
	c->wolfkick = (signed char)o->kick;
#ifdef RTCW_MP
	c->mpSetup = (char)o->class_setup;
	c->identClient = (char)o->identify_client;
#else
	c->cld = (unsigned short)o->client_damage;
#endif
}

#ifdef RTCW_MP
/* What the multiplayer server (and its clients) change in the tables as a map starts. */
static void tables_as_played( void ) {
	static const struct { const char *name; int slot; } guns[] = {
		{ "MP40", WP_MP40 }, { "Thompson", WP_THOMPSON }, { "Sten", WP_STEN } };
	static int done;
	gitem_t *item;
	int i;
	if ( done ) {
		return;
	}
	done = 1;
	ammoTable[WP_VENOM].maxHeat *= 0.25;
	ammoTable[WP_DYNAMITE].uses = 0;
	for ( i = 0; i < 3; i++ ) {
		item = BG_FindItem( guns[i].name );
		if ( item ) {
			item->giAmmoIndex = guns[i].slot;
		}
	}
}
#endif

EXPORT int rtcw_oracle_init( const RtcwOracleHost *h, int state_size, int move_size ) {
	static char empty[1];
	animModelInfo_t *model;
	int i;
	if ( state_size != (int)sizeof( RtcwOracleState ) || move_size != (int)sizeof( RtcwOracleMove ) ) {
		return -1;
	}
	host = *h;
	g_gametype.integer = h->gametype;
	g_reloading.integer = h->reloading;
	g_soldierChargeTime.integer = h->soldier_charge_ms;
	g_engineerChargeTime.integer = h->engineer_charge_ms;
	memset( &scripts, 0, sizeof( scripts ) );
#ifndef RTCW_MP
	memset( &empty_model, 0, sizeof( empty_model ) );
	scripts.modelInfo[0] = &empty_model;
	model = &empty_model;
#else
	model = &scripts.modelInfo[0];
	tables_as_played();
#endif
	/* an empty script: it makes `scripts` the one the animation code reads */
	BG_AnimParseAnimScript( model, &scripts, 0, "harness", empty );
	model->numAnimations = 1;
	for ( i = 0; i < MAX_CLIENTS; i++ ) {
		scripts.clientModels[i] = 1;
	}
	return (int)sizeof( playerState_t );
}

/* The record of one call into the reference's: the state, the commands, the settings. */
static void move_in( RtcwOracleState *o, const RtcwOracleMove *m ) {
	state_in( o );
	memset( &pmv, 0, sizeof( pmv ) );
	pmv.ps = &ps;
	command_in( &pmv.cmd, &m->cmd );
	command_in( &pmv.oldcmd, &m->old_cmd );
	pmv.tracemask = m->trace_mask;
	pmv.noFootsteps = m->no_footsteps;
	pmv.noWeapClips = m->no_weapon_clips;
	pmv.gauntletHit = m->gauntlet_hit;
	pmv.pmove_fixed = m->fixed;
	pmv.pmove_msec = m->fixed_msec;
	pmv.trace = host_trace;
	pmv.pointcontents = host_contents;
#ifdef RTCW_MP
	memset( &pmext, 0, sizeof( pmext ) );
	pmext.bAutoReload = m->auto_reload;
	pmext.blockCenterViewTime = m->block_center_view_time;
	pmv.pmext = &pmext;
	pmv.gametype = host.gametype;
	pmv.ltChargeTime = host.lieutenant_charge_ms;
	pmv.soldierChargeTime = host.soldier_charge_ms;
	pmv.engineerChargeTime = host.engineer_charge_ms;
	pmv.medicChargeTime = host.medic_charge_ms;
#endif
}

/* What the multiplayer move leaves in its extension record. */
static void extension_out( RtcwOracleMove *m ) {
#ifdef RTCW_MP
	m->block_center_view_time = pmext.blockCenterViewTime;
#else
	(void)m;
#endif
}

EXPORT void rtcw_oracle_move( RtcwOracleState *o, RtcwOracleMove *m ) {
	int i;
	move_in( o, m );
	Pmove( &pmv );
	state_out( o );
	m->touch_count = pmv.numtouch;
	for ( i = 0; i < MAXTOUCH; i++ ) {
		m->touch[i] = pmv.touchents[i];
	}
	COPY3( m->mins, pmv.mins );
	COPY3( m->maxs, pmv.maxs );
	m->water_type = pmv.watertype;
	m->water_level = pmv.waterlevel;
	m->xy_speed = pmv.xyspeed;
	extension_out( m );
}

/* THE WEAPON ALONE: `part` 0 runs the weapon step as the move runs it, 1 the aim's spread after
it. The step's length comes in `m->fixed_msec` (the recorder clamps it as the move does) and the
water's depth in `m->water_level`. */
EXPORT void rtcw_oracle_weapon( RtcwOracleState *o, RtcwOracleMove *m, int part ) {
	static void ( *const parts[2] )( void ) = { PM_Weapon, PM_AdjustAimSpreadScale };
	move_in( o, m );
	memset( &pml, 0, sizeof( pml ) );
	pml.msec = m->fixed_msec;
	pml.frametime = m->fixed_msec * 0.001;
	pmv.waterlevel = m->water_level;
	pm = &pmv;
	parts[part & 1]();
	state_out( o );
	extension_out( m );
}
