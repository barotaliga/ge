Status: done
Milestone: **The older games' movement in Return to Castle Wolfenstein**: `sv_physics` and `sv_body` in its rules, from `cr_physics` and `cr_player_collision`
Exit: a match map run and jumped at each older game's numbers with no miss in the player's prediction; the recorded moves unchanged with neither set
Labs: `rtcw-worn-moves`, `se-remix-physics`, `rtcw-move`

Done 2026-12-24. `sv_physics` (`q1`, `q2` or `q3`, at once) gives the players of the campaign and of a match that game's
movement, `sv_body` (from the next map) its box. The table is `games/rtcw/defs/rtcw_worn_move.hpp`; the campaign's
characters keep their own.

- **Goes**, for the older games have none: the run's and the sprint's share of the speed, the heavy
  weapons' slower walk, `g_speed`, the wait between two jumps, and what a jump and a sprint tire. The
  sprint key does nothing. (The classes never had speeds of their own.)
- **Becomes the other game's**: the running speed, friction, the pull on the ground, in the air and in water, the
  jump on a rise, the pause after a landing, the leap out of water, the slide, the step and the ground check.
- **Stays**: the lean, the ladder, the crouch and its share of the speed (the box's own where it has one), the walk key,
  gravity, what a fall hurts, sounds and animations, flying and watching.
- **From the remix**: `cr_physics` sends `sv_physics` by the rows of `kRemixPhysics`, `cr_player_collision` sends `sv_body`.
- **A joined window** reads both out of the server's system info and predicts with them, a change in play too.
- **A box that rests against a wall** stuck there for good under Quake's and Quake II's trace rules, which
  let it stand touching: the move now looks an eighth of a unit about for a free place (`shake_free`).
- **The prediction no longer walls off a match's objective grounds**: the server has them as triggers, and the window
  met them as solid, so it was corrected 80 to 350 times in half a minute on mp_beach, by this game's
  own movement as well (`open_grounds`).

Checked on the game's own packs. `rtcw-worn-moves --content=<install>` runs, hops, crouches and jumps for 30 s on
mp_beach, mp_village, mp_base, mp_assault, mp_sub and mp_depot by its own movement and by each of the three: no
correction on any (mp_depot kills the runner after ten seconds). On mp_assault:

| Movement | Run | Best hopping | Crouched | Jump height |
| --- | --- | --- | --- | --- |
| its own | 256 | 314 | 80 | 45.5 |
| Quake | 320 | 320 | 269 | 44.2 |
| Quake II | 300 | 370 | 109 | 44.2 |
| Quake III Arena | 320 | 392 | 80 | 45.5 |

The campaign's player gets through escape1 to its exit by each. Bots breach mp_beach's wall by each and win matches with
Quake II's and Quake III Arena's; in one match with Quake II's movement and weapons together their one engineer laid
his dynamite outside the ground from the same spot for five minutes. With neither setting the recorded moves
and every lab's digest are unchanged.

Tests: `rtcw_worn_move_test`, and two cases in `rtcw_remote_test`. Left: M77gt, a bot engineer who moves when his dynamite falls
outside the ground.
