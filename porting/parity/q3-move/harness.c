/*
THE MOVE'S ORACLE, the module's side (porting/parity/q3-move/README.md). Compiled by the reference
checkout's own module compiler together with the reference's move (bg_pmove.c, bg_slidemove.c),
its item table and its math, into one compiled module our module VM runs. It adds no behaviour:
it hands the host a player state and a move record to fill, runs Pmove on them, and asks the
host for every trace, point's contents and vector snap through system calls, as the game's own
module asks its server.

Commands (vmMain's first argument):
  0  the address of the player state (playerState_t, 468 bytes)
  1  the address of the io record below
  2  run Pmove once on the player state with the io record's inputs; fills its outputs
  3  sizeof(playerState_t), 4 sizeof(io_t): the host checks its own layout against them
  5  BG_EvaluateTrajectory: the io record's trajectory at `at_time` into `result`
  6  BG_EvaluateTrajectoryDelta: the same, the rate
  7  BG_TouchJumpPad: the player state touches a jump pad (the io record's number and launch)
*/
#include "q_shared.h"
#include "bg_public.h"

void trap_Trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs,
				 const vec3_t end, int passEntityNum, int contentMask );
int trap_PointContents( const vec3_t point, int passEntityNum );
void trap_SnapVector( float *v );
void trap_Print( const char *text );
void trap_Error( const char *text );

typedef struct {
	/* in */
	usercmd_t cmd;
	int tracemask;
	int noFootsteps;
	int gauntletHit;
	int pmove_fixed;
	int pmove_msec;
	/* out */
	int numtouch;
	int touchents[MAXTOUCH];
	float mins[3];
	float maxs[3];
	int watertype;
	int waterlevel;
	float xyspeed;
	/* the trajectory calls */
	trajectory_t tr;
	int at_time;
	float result[3];
	/* the jump pad call */
	int pad_number;
	float pad_launch[3];
} io_t;

static playerState_t ps;
static io_t io;
static pmove_t pmv;
static entityState_t pad;

/* vmMain is the module's first function: the VM enters at instruction 0. */

int vmMain( int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6,
			int arg7, int arg8, int arg9, int arg10, int arg11 ) {
	int i;

	switch ( command ) {
	case 0:
		return (int)&ps;
	case 1:
		return (int)&io;
	case 2:
		memset( &pmv, 0, sizeof( pmv ) );
		pmv.ps = &ps;
		pmv.cmd = io.cmd;
		pmv.tracemask = io.tracemask;
		pmv.noFootsteps = io.noFootsteps;
		pmv.gauntletHit = io.gauntletHit;
		pmv.pmove_fixed = io.pmove_fixed;
		pmv.pmove_msec = io.pmove_msec;
		pmv.trace = trap_Trace;
		pmv.pointcontents = trap_PointContents;
		Pmove( &pmv );
		io.numtouch = pmv.numtouch;
		for ( i = 0; i < MAXTOUCH; i++ ) {
			io.touchents[i] = pmv.touchents[i];
		}
		VectorCopy( pmv.mins, io.mins );
		VectorCopy( pmv.maxs, io.maxs );
		io.watertype = pmv.watertype;
		io.waterlevel = pmv.waterlevel;
		io.xyspeed = pmv.xyspeed;
		return 0;
	case 3:
		return sizeof( playerState_t );
	case 4:
		return sizeof( io_t );
	case 5:
		BG_EvaluateTrajectory( &io.tr, io.at_time, io.result );
		return 0;
	case 6:
		BG_EvaluateTrajectoryDelta( &io.tr, io.at_time, io.result );
		return 0;
	case 7:
		memset( &pad, 0, sizeof( pad ) );
		pad.number = io.pad_number;
		VectorCopy( io.pad_launch, pad.origin2 );
		BG_TouchJumpPad( &ps, &pad );
		return 0;
	}
	return -1;
}

void QDECL Com_Error( int level, const char *error, ... ) {
	trap_Error( error );
}

void QDECL Com_Printf( const char *msg, ... ) {
	trap_Print( msg );
}
