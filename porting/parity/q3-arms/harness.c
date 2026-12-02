/*
Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)

THE WEAPONS' AND ITEMS' ORACLE, the module's side (porting/parity/q3-arms/README.md). Compiled by
the reference checkout's own module compiler together with the reference's item table, shared
game code (bg_misc.c) and math (q_math.c) into one compiled module our module VM runs.

The shared code (the item table, BG_CanItemBeGrabbed, BG_PlayerTouchesItem, the trajectories) is
called as it is. The server-only code (g_weapon.c, g_missile.c, g_combat.c, g_items.c,
g_active.c) cannot be compiled without the whole game, so the ARITHMETIC of its routines is
copied here statement for statement, with the entity fields it reads replaced by the io record's:
what the module compiler and the VM make of each expression (every double a float, the casts, the
order) is what the recording holds ours to. The whole game run as a module is the rules row's
oracle (M65j).

Commands (vmMain's first argument); inputs in io.in_i / io.in_f, outputs in io.out_i / io.out_f:
  0  the address of the player state     1  the address of the io record
  3  sizeof(playerState_t)               4  sizeof(io_t)
  10 the number of items                 11 item in_i[0]'s row (string addresses in out_i)
  12 BG_CanItemBeGrabbed                 13 BG_PlayerTouchesItem
  14 a trajectory's place and rate       15 the view's axes and the muzzle point
  16 a bullet's end                      17 the shotgun's pattern
  18 a missile launched                  19 a missile bounced
  20 a blow dealt (G_Damage)             21 a blast's distance and points
  22 an item picked up                   23 one second (ClientTimerActions)
  24 SnapVectorTowards
*/
#include "q_shared.h"
#include "bg_public.h"

void trap_Print( const char *text );
void trap_Error( const char *text );

typedef struct {
	int in_i[32];
	float in_f[32];
	int out_i[32];
	float out_f[64];
} io_t;

static playerState_t ps;
static io_t io;
static entityState_t ent;

#define	MISSILE_PRESTEP_TIME	50
#define DAMAGE_RADIUS				0x00000001
#define DAMAGE_NO_ARMOR				0x00000002
#define DAMAGE_NO_KNOCKBACK			0x00000004
#define DAMAGE_NO_PROTECTION		0x00000008
#define	RESPAWN_ARMOR		25
#define	RESPAWN_HEALTH		35
#define	RESPAWN_AMMO		40
#define	RESPAWN_HOLDABLE	60
#define	RESPAWN_MEGAHEALTH	35
#define	RESPAWN_POWERUP		120
#define MACHINEGUN_SPREAD	200

static void SnapVectorTowards( vec3_t v, vec3_t to );
static int Pickup( gitem_t *item, int count, int dropped, int gametype, int levelTime, int *health );

/* vmMain is the module's first function: the VM enters at instruction 0. */

int vmMain( int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6,
			int arg7, int arg8, int arg9, int arg10, int arg11 ) {
	int i;
	gitem_t *item;
	trajectory_t tr;
	vec3_t forward, right, up, muzzle, end, dir, origin, origin2, v, velocity;
	float r, u, dot, dist, points, radius, damagef;
	int seed, damage, dflags, mod, knockback, take, asave, save, count, max, health, hitTime;

	switch ( command ) {
	case 0:
		return (int)&ps;
	case 1:
		return (int)&io;
	case 3:
		return sizeof( playerState_t );
	case 4:
		return sizeof( io_t );

	case 10:
		return bg_numItems;
	case 11:
		item = &bg_itemlist[io.in_i[0]];
		io.out_i[0] = (int)item->classname;
		io.out_i[1] = (int)item->pickup_name;
		io.out_i[2] = item->giType;
		io.out_i[3] = item->giTag;
		io.out_i[4] = item->quantity;
		io.out_i[5] = (int)item->pickup_sound;
		io.out_i[6] = (int)item->icon;
		for ( i = 0; i < MAX_ITEM_MODELS; i++ ) {
			io.out_i[7 + i] = (int)item->world_model[i];
		}
		io.out_i[11] = (int)item->sounds;
		return 0;
	case 12:
		memset( &ent, 0, sizeof( ent ) );
		ent.modelindex = io.in_i[1];
		ent.modelindex2 = io.in_i[2];
		return BG_CanItemBeGrabbed( io.in_i[0], &ent, &ps );
	case 13:
		memset( &ent, 0, sizeof( ent ) );
		ent.pos.trType = TR_STATIONARY;
		VectorCopy( &io.in_f[0], ent.pos.trBase );
		return BG_PlayerTouchesItem( &ps, &ent, 0 );
	case 14:
		tr.trType = io.in_i[0];
		tr.trTime = io.in_i[1];
		tr.trDuration = io.in_i[2];
		VectorCopy( &io.in_f[0], tr.trBase );
		VectorCopy( &io.in_f[3], tr.trDelta );
		BG_EvaluateTrajectory( &tr, io.in_i[3], &io.out_f[0] );
		BG_EvaluateTrajectoryDelta( &tr, io.in_i[3], &io.out_f[3] );
		return 0;

	case 15:
		/* FireWeapon's aim and CalcMuzzlePoint */
		AngleVectors( ps.viewangles, forward, right, up );
		VectorCopy( &io.in_f[0], muzzle );
		muzzle[2] += ps.viewheight;
		VectorMA( muzzle, 14, forward, muzzle );
		SnapVector( muzzle );
		VectorCopy( forward, &io.out_f[0] );
		VectorCopy( right, &io.out_f[3] );
		VectorCopy( up, &io.out_f[6] );
		VectorCopy( muzzle, &io.out_f[9] );
		return 0;
	case 16:
		/* Bullet_Fire's end */
		AngleVectors( ps.viewangles, forward, right, up );
		VectorCopy( &io.in_f[1], muzzle );
		srand( io.in_i[0] );
		r = random() * M_PI * 2.0f;
		u = sin(r) * crandom() * io.in_f[0] * 16;
		r = cos(r) * crandom() * io.in_f[0] * 16;
		VectorMA (muzzle, 8192*16, forward, end);
		VectorMA (end, r, right, end);
		VectorMA (end, u, up, end);
		VectorCopy( end, &io.out_f[0] );
		io.out_i[0] = rand();
		return 0;
	case 17:
		/* ShotgunPattern, and the aim weapon_supershotgun_fire puts in the event */
		VectorCopy( &io.in_f[0], origin );
		VectorCopy( &io.in_f[3], forward );
		VectorScale( forward, 4096, origin2 );
		SnapVector( origin2 );
		seed = io.in_i[0];
		VectorNormalize2( origin2, forward );
		PerpendicularVector( right, forward );
		CrossProduct( forward, right, up );
		for ( i = 0 ; i < DEFAULT_SHOTGUN_COUNT ; i++ ) {
			r = Q_crandom( &seed ) * DEFAULT_SHOTGUN_SPREAD * 16;
			u = Q_crandom( &seed ) * DEFAULT_SHOTGUN_SPREAD * 16;
			VectorMA( origin, 8192 * 16, forward, end);
			VectorMA (end, r, right, end);
			VectorMA (end, u, up, end);
			VectorCopy( end, &io.out_f[3 + 3 * i] );
		}
		VectorCopy( origin2, &io.out_f[0] );
		return 0;
	case 18:
		/* fire_grenade, fire_rocket, fire_plasma, fire_bfg, fire_grapple: the trajectory */
		VectorCopy( &io.in_f[0], origin );
		VectorCopy( &io.in_f[3], forward );
		tr.trDuration = 0;
		tr.trType = TR_LINEAR;
		r = 0;
		switch ( io.in_i[0] ) {
		case WP_GRENADE_LAUNCHER:
			forward[2] += 0.2f;
			VectorNormalize( forward );
			tr.trType = TR_GRAVITY;
			r = 700;
			break;
		case WP_ROCKET_LAUNCHER:
			r = 900;
			break;
		case WP_PLASMAGUN:
			r = 2000;
			break;
		case WP_BFG:
			r = 2000;
			break;
		case WP_GRAPPLING_HOOK:
			r = 800;
			break;
		}
		VectorNormalize (forward);
		tr.trTime = io.in_i[1] - MISSILE_PRESTEP_TIME;
		VectorCopy( origin, tr.trBase );
		VectorScale( forward, r, tr.trDelta );
		SnapVector( tr.trDelta );
		io.out_i[0] = tr.trType;
		io.out_i[1] = tr.trTime;
		io.out_i[2] = tr.trDuration;
		VectorCopy( tr.trBase, &io.out_f[0] );
		VectorCopy( tr.trDelta, &io.out_f[3] );
		return 0;
	case 19:
		/* G_BounceMissile; in_i[3] the previous frame's time, in_i[4] this one's, in_f[6] the
		   trace's fraction, in_f[7..9] where it stopped, in_f[10..12] the plane, in_i[5] the
		   missile's flags */
		tr.trType = io.in_i[0];
		tr.trTime = io.in_i[1];
		tr.trDuration = io.in_i[2];
		VectorCopy( &io.in_f[0], tr.trBase );
		VectorCopy( &io.in_f[3], tr.trDelta );
		VectorCopy( &io.in_f[7], origin );
		VectorCopy( &io.in_f[10], dir );
		hitTime = io.in_i[3] + ( io.in_i[4] - io.in_i[3] ) * io.in_f[6];
		BG_EvaluateTrajectoryDelta( &tr, hitTime, velocity );
		dot = DotProduct( velocity, dir );
		VectorMA( velocity, -2*dot, dir, tr.trDelta );
		io.out_i[3] = hitTime;
		if ( io.in_i[5] & EF_BOUNCE_HALF ) {
			VectorScale( tr.trDelta, 0.65, tr.trDelta );
			if ( dir[2] > 0.2 && VectorLength( tr.trDelta ) < 40 ) {
				/* G_SetOrigin */
				VectorCopy( origin, tr.trBase );
				tr.trType = TR_STATIONARY;
				tr.trTime = 0;
				tr.trDuration = 0;
				VectorClear( tr.trDelta );
				goto bounced;
			}
		}
		VectorAdd( origin, dir, origin );
		VectorCopy( origin, tr.trBase );
		tr.trTime = io.in_i[4];
bounced:
		io.out_i[0] = tr.trType;
		io.out_i[1] = tr.trTime;
		io.out_i[2] = tr.trDuration;
		VectorCopy( tr.trBase, &io.out_f[0] );
		VectorCopy( tr.trDelta, &io.out_f[3] );
		return 0;

	case 20:
		/* G_Damage on a client, and CheckArmor. in_i: damage, dflags, mod, has a direction,
		   by itself, by another client, that client's max health, noclip, FL_NO_KNOCKBACK,
		   shielded (god mode, or a team mate with friendly fire off). in_f[0..2] the
		   direction, in_f[3] g_knockback. */
		damage = io.in_i[0];
		dflags = io.in_i[1];
		mod = io.in_i[2];
		VectorCopy( &io.in_f[0], dir );
		io.out_i[0] = io.out_i[1] = io.out_i[2] = io.out_i[3] = io.out_i[4] = 0;
		if ( io.in_i[5] ) {
			max = io.in_i[6];
			damage = damage * max / 100;
		}
		if ( io.in_i[7] ) {
			return 0;
		}
		if ( !io.in_i[3] ) {
			dflags |= DAMAGE_NO_KNOCKBACK;
		} else {
			VectorNormalize(dir);
		}
		knockback = damage;
		if ( knockback > 200 ) {
			knockback = 200;
		}
		if ( io.in_i[8] ) {
			knockback = 0;
		}
		if ( dflags & DAMAGE_NO_KNOCKBACK ) {
			knockback = 0;
		}
		if ( knockback ) {
			vec3_t	kvel;
			float	mass;

			mass = 200;

			VectorScale (dir, io.in_f[3] * (float)knockback / mass, kvel);
			VectorAdd (ps.velocity, kvel, ps.velocity);
			if ( !ps.pm_time ) {
				int		t;

				t = knockback * 2;
				if ( t < 50 ) {
					t = 50;
				}
				if ( t > 200 ) {
					t = 200;
				}
				ps.pm_time = t;
				ps.pm_flags |= PMF_TIME_KNOCKBACK;
			}
		}
		io.out_i[2] = knockback;
		if ( !(dflags & DAMAGE_NO_PROTECTION) ) {
			if ( io.in_i[9] ) {
				return 0;
			}
		}
		if ( ps.powerups[PW_BATTLESUIT] ) {
			io.out_i[3] = 1;
			if ( ( dflags & DAMAGE_RADIUS ) || ( mod == MOD_FALLING ) ) {
				return 0;
			}
			damage *= 0.5;
		}
		if ( io.in_i[4] ) {
			damage *= 0.5;
		}
		if ( damage < 1 ) {
			damage = 1;
		}
		take = damage;
		/* CheckArmor */
		asave = 0;
		if ( take && !( dflags & DAMAGE_NO_ARMOR ) ) {
			count = ps.stats[STAT_ARMOR];
			save = ceil( take * ARMOR_PROTECTION );
			if (save >= count)
				save = count;
			if ( save ) {
				ps.stats[STAT_ARMOR] -= save;
				asave = save;
			}
		}
		take -= asave;
		io.out_i[0] = take;
		io.out_i[1] = asave;
		io.out_i[4] = 1;
		return 0;
	case 21:
		/* G_RadiusDamage's distance and points */
		VectorCopy( &io.in_f[0], origin );
		damagef = io.in_f[9];
		radius = io.in_f[10];
		if ( radius < 1 ) {
			radius = 1;
		}
		for ( i = 0 ; i < 3 ; i++ ) {
			if ( origin[i] < io.in_f[3 + i] ) {
				v[i] = io.in_f[3 + i] - origin[i];
			} else if ( origin[i] > io.in_f[6 + i] ) {
				v[i] = origin[i] - io.in_f[6 + i];
			} else {
				v[i] = 0;
			}
		}
		dist = VectorLength( v );
		io.out_f[0] = dist;
		if ( dist >= radius ) {
			return -1;
		}
		points = damagef * ( 1.0 - dist / radius );
		return (int)points;
	case 22:
		/* Pickup_Weapon, _Ammo, _Armor, _Health, _Powerup, _Holdable */
		health = io.in_i[5];
		io.out_i[0] = Pickup( &bg_itemlist[io.in_i[0]], io.in_i[1], io.in_i[2], io.in_i[3],
							  io.in_i[4], &health );
		io.out_i[1] = health;
		return 0;
	case 23:
		/* ClientTimerActions, one second */
		health = io.in_i[0];
		io.out_i[1] = 0;
		if ( ps.powerups[PW_REGEN] ) {
			if ( health < ps.stats[STAT_MAX_HEALTH]) {
				health += 15;
				if ( health > ps.stats[STAT_MAX_HEALTH] * 1.1 ) {
					health = ps.stats[STAT_MAX_HEALTH] * 1.1;
				}
				io.out_i[1] = 1;
			} else if ( health < ps.stats[STAT_MAX_HEALTH] * 2) {
				health += 5;
				if ( health > ps.stats[STAT_MAX_HEALTH] * 2 ) {
					health = ps.stats[STAT_MAX_HEALTH] * 2;
				}
				io.out_i[1] = 1;
			}
		} else {
			if ( health > ps.stats[STAT_MAX_HEALTH] ) {
				health--;
			}
		}
		if ( ps.stats[STAT_ARMOR] > ps.stats[STAT_MAX_HEALTH] ) {
			ps.stats[STAT_ARMOR]--;
		}
		io.out_i[0] = health;
		return 0;
	case 24:
		VectorCopy( &io.in_f[0], v );
		VectorCopy( &io.in_f[3], dir );
		SnapVectorTowards( v, dir );
		VectorCopy( v, &io.out_f[0] );
		return 0;
	}
	return -1;
}

static void SnapVectorTowards( vec3_t v, vec3_t to ) {
	int		i;

	for ( i = 0 ; i < 3 ; i++ ) {
		if ( to[i] <= v[i] ) {
			v[i] = (int)v[i];
		} else {
			v[i] = (int)v[i] + 1;
		}
	}
}

static void Add_Ammo( int weapon, int count ) {
	ps.ammo[weapon] += count;
	if ( ps.ammo[weapon] > 200 ) {
		ps.ammo[weapon] = 200;
	}
}

static int Pickup( gitem_t *item, int count, int dropped, int gametype, int levelTime, int *health ) {
	int quantity;
	int max;

	switch ( item->giType ) {
	case IT_WEAPON:
		if ( count < 0 ) {
			quantity = 0;
		} else {
			if ( count ) {
				quantity = count;
			} else {
				quantity = item->quantity;
			}
			if ( !dropped && gametype != GT_TEAM ) {
				if ( ps.ammo[ item->giTag ] < quantity ) {
					quantity = quantity - ps.ammo[ item->giTag ];
				} else {
					quantity = 1;
				}
			}
		}
		ps.stats[STAT_WEAPONS] |= ( 1 << item->giTag );
		Add_Ammo( item->giTag, quantity );
		if ( item->giTag == WP_GRAPPLING_HOOK ) {
			ps.ammo[item->giTag] = -1;
		}
		if ( gametype == GT_TEAM ) {
			return 30;
		}
		return 5;
	case IT_AMMO:
		if ( count ) {
			quantity = count;
		} else {
			quantity = item->quantity;
		}
		Add_Ammo( item->giTag, quantity );
		return RESPAWN_AMMO;
	case IT_ARMOR:
		ps.stats[STAT_ARMOR] += item->quantity;
		if ( ps.stats[STAT_ARMOR] > ps.stats[STAT_MAX_HEALTH] * 2 ) {
			ps.stats[STAT_ARMOR] = ps.stats[STAT_MAX_HEALTH] * 2;
		}
		return RESPAWN_ARMOR;
	case IT_HEALTH:
		if ( item->quantity != 5 && item->quantity != 100 ) {
			max = ps.stats[STAT_MAX_HEALTH];
		} else {
			max = ps.stats[STAT_MAX_HEALTH] * 2;
		}
		if ( count ) {
			quantity = count;
		} else {
			quantity = item->quantity;
		}
		*health += quantity;
		if ( *health > max ) {
			*health = max;
		}
		ps.stats[STAT_HEALTH] = *health;
		if ( item->quantity == 100 ) {
			return RESPAWN_MEGAHEALTH;
		}
		return RESPAWN_HEALTH;
	case IT_POWERUP:
		if ( !ps.powerups[item->giTag] ) {
			ps.powerups[item->giTag] = levelTime - ( levelTime % 1000 );
		}
		if ( count ) {
			quantity = count;
		} else {
			quantity = item->quantity;
		}
		ps.powerups[item->giTag] += quantity * 1000;
		return RESPAWN_POWERUP;
	case IT_HOLDABLE:
		ps.stats[STAT_HOLDABLE_ITEM] = item - bg_itemlist;
		return RESPAWN_HOLDABLE;
	default:
		return 0;
	}
}

void QDECL Com_Error( int level, const char *error, ... ) {
	trap_Error( error );
}

void QDECL Com_Printf( const char *msg, ... ) {
	trap_Print( msg );
}
