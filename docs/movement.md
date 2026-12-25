# Character movement

How a body that walks, runs, jumps, falls, climbs steps, crouches, slides and steers in the air
is moved, for any game: a first-person shooter's player, a platformer's hero, a third-person
walker, a spectator's free camera. `kits/move` is the mover; a game hands it a row of knobs,
a command a step and a way to ask its world where a box stops, and gets back the body moved and
what happened. Roadmap rows M28 to M28d (`docs/goals.md`); the skill is `move`.

## What each kind of game asks of it

| Game | What it needs from movement |
| --- | --- |
| An arena shooter (Shooter's Edge, M18) | The classic feel to the unit: ground friction and acceleration, an air whose small cap rewards turning (strafe jumping and bunny hopping), jumps pressed afresh, stairs taken without a jump, ramps steep enough to slide (surfing), crouching under things and crouch-jumping onto them; the step on the command's milliseconds so a server and a predicting client move the same body |
| A modern shooter | Sprint, a slide out of a sprint, a jump forgiven a little late off a ledge and a little early before landing, a ground snap that keeps a runner on ramps and down stairs |
| A platformer | Full steering in the air, a jump as high as the button is held, a heavier fall than rise, double jumps |
| A third-person game | A person's walk and run, a modest jump, almost no steering once off the ground |
| Any game | A spectator's free flight with collision, and a developer's noclip |

None of these is a different system. Each is a ROW of the same knobs (`MoveSpec`), and
`kits/move/presets.cpp` holds a starting row for each: `classic_arena`, `strafe_arena`,
`modern_shooter`, `platformer`, `walker`.

## Where it lives (G8)

| Home | What |
| --- | --- |
| `kits/move/` | The knobs (`spec.hpp`) and their names (`knobs.hpp`), the presets, the step (`step.hpp`), the world's one question (`world.hpp`), a box world for labs and prototypes (`box_world.hpp`), the strafe jumper's hands (`strafe.hpp`), the scenarios (`scenarios.hpp`), the knobs bound as cvars (`cvars.hpp`). Depends on `engine/core` and, for the binding, `engine/console` |
| `genres/shooter/` (M18o, M18e) | The classic player move itself (`pmove.hpp`: one command in 32-bit floats over clip hulls, every move type and server setting, held to recordings of the classic move by `tests/shooter_recording_test.cpp` and drawn by the `pmove` lab), clip hulls and their trace (`hull.hpp`), the server's movetypes (`physics.hpp`); and THIS mover on the classic numbers (`row.hpp`, § The classic row) over a brush world (`hull_world.hpp`) |
| `engine/water/swim` (M24d) | Swimming: a body in the water is handed to the swimmer, and back (§ Water) |
| `engine/camera` (M26) | Reads the body (§ What a camera reads); never feeds it |
| A game | Its row, its world's trace, the command from its input actions, the knobs bound to its console |

It is an engine module, not a plugin, because nothing in it belongs to one genre: the shooter's
feel is a row of numbers, and the same step moves a platformer's hero.

## The model

All in the row's own length unit L (a metre, or a map unit; `MoveSpec::unit` says how many make
a metre). Each step, in this order (`step_move`):

1. **The crouch.** Held: the hull drops to `crouch_height` (on the ground the feet stay; in the
   air with `crouch_jump` the feet are drawn up and the head stays, which is what lets a
   crouch-jump clear a ledge). Let go: the standing hull is taken back only where it fits
   (under a ceiling it stays crouched). The eyes travel between `eye_height` and `crouch_eye`
   over `crouch_time`.
2. **The ladder.** A hull swept `ladder_probe` ahead along the view's heading that touches a
   surface flagged `kLadder` holds the body on it: no gravity, no ground, and the stick moves it
   at `ladder_speed` (forward climbs, or descends when the view is pitched down past about 20°;
   sideways slides along it), the motion clipped into the ladder's face. A fresh jump pushes off
   along the ladder's normal at `ladder_jump`; standing at its foot and pulling back walks away.
   The body leaves it at its top by climbing past it onto whatever is there.
3. **The slide.** Crouching on the ground faster than `slide_min_speed` starts a slide: friction
   `slide_friction` instead of `friction`, steering `slide_steer` of the ground's acceleration,
   and once every `slide_cooldown` s a `slide_boost`. It ends slow, standing or airborne.
4. **The jump.** A press is an edge of the button; it waits `jump_buffer` s to be used; with
   `jump_hold` a held button counts too (an automatic bunny hop). On the ground, or within
   `coyote_time` s of walking off it, the vertical speed becomes `jump_speed` (added to a rising
   speed when `jump_additive`, so a ramp's lift is kept). In the air a fresh press spends one of
   `air_jumps`. Letting go while still rising multiplies the vertical speed by `jump_cut`.
5. **The wish.** The stick turned by the view's yaw (`forward` along the heading, `side` to the
   right, held to length 1), times `max_speed` and the shares in force (`back_scale`,
   `side_scale`, `walk_scale`, `sprint_scale`, `crouch_scale` on the ground).
6. **On the ground**: the vertical speed is dropped, then **friction** takes
   `max(speed, stop_speed) * friction * dt` off the speed (on the whole velocity, a landing's
   kept fall included, with `friction_whole`) (times `edge_friction` when nothing
   is under a point `edge_probe` ahead within a step's drop), then **acceleration** adds
   `accelerate * wish * dt` along the wish, never past `wish` along it, then the move (7).
   **In the air**: the same acceleration rule with `air_accelerate`, the speed along the wish
   held to `air_speed_cap` (0: the wish itself), `air_stop_accelerate` while wishing against the
   velocity, `air_strafe_accelerate` and `air_strafe_cap` while only sideways is held; with only
   forward held `air_control` turns the velocity toward the wish keeping its speed; and none of
   it lifts the plan speed past `air_max_speed` (a row that steers in the air without strafe
   jumping: the platformer's, the modern shooter's). Gravity
   (`gravity`, times `fall_gravity_scale` falling, held to `terminal_speed`) is applied by halves
   either side of the move, so a jump's apex is `jump_speed^2 / 2g` at any step length;
   `gravity_lead` moves that share (1: all of it before the move, the classic row's).
7. **The move.** The hull is swept along the velocity; each surface hit takes the part of the
   velocity into it and the rest carries on, up to four surfaces a step (two at once leave the
   crease between them; a third stops it). With `clip_from_start` each surface clips the
   velocity the move started with rather than the one the last surface left. On the ground a move blocked by a wall is tried again
   lifted by `step_height`, carried and set down, and kept when it got farther on walkable ground:
   that is climbing a step.
8. **The ground.** A surface within `contact` under the feet whose normal's up part is at least
   `walk_normal` is ground (anything steeper is a slope slid down, a surf ramp); a body that was
   standing follows a drop of up to `ground_snap` (down stairs, over a ramp's crest); rising
   faster than `unground_speed` is never grounded. Landing drops the speed into the ground (only
   past `land_clip_speed` when the row sets one: a slower fall is kept for the next ground move
   to drop), unless
   the surface has a `bounce` and `impact * bounce` beats `unground_speed`: then the speed into it
   comes back times `bounce` (a trampoline, `kBounced`).

**THE ACCELERATION RULE is why strafe jumping exists.** It adds speed along the wish only until
the speed ALONG the wish reaches the cap. With a small air cap, a wish pointed far enough off the
velocity is always under the cap, so it always takes its full `accel * wish * dt`, and that
addition, mostly across the velocity, lengthens it. The best angle (`best_wish_angle`) is where
the addition just meets the cap, `cos(theta) = (cap - accel * wish * dt) / speed`; a player who
keeps turning the view to hold it gains speed every step in the air, and jumping again at once
keeps ground friction from taking it back. Holding the view straight gains nothing: the speed
along the wish is already past the cap. `move-strafe` charts all of it.

## The world's one question

The mover asks the world only "where does this box, swept from here to there, first touch
something solid, and which way does that surface face?" (`World::trace`, a function pointer and
a context: no virtual, nothing allocated). Its contract (`world.hpp`): the box about the feet,
the fraction travelled, the end point pulled back by a small skin, the surface's normal, and
whether the box started inside something. A brush map's clip hull, a heightfield, a game's own
colliders all answer it. `box_world.hpp` answers it for boxes, ramps and stairs (each a convex
brush of planes, swept by pushing each plane out by the box's reach along its normal), which is
what the labs and tests stand on and what a game prototypes on before its own world exists.
`mesh_world.hpp` answers it for a level that is triangles (a room level's walls, a cave's grown
rock): each triangle met by the swept separating-axis test against the box (the box's three axes,
the triangle's normal and the nine crosses of its edges with the box's axes), so a box slides
over an edge where the triangle really ends, never along the edge's extension; the triangles
bucketed once in a uniform grid, a trace visiting each one once in the first covered cell it lies
in, with nothing allocated. A triangle is solid on both sides and has no inside.

**Keep the skin far under a step's creep.** A body stopped by a riser climbs it only when the
lifted try of one step carries it more than the skin past where it stopped, and from rest that is
`accelerate * wish * dt^2`: about 3 mm for the walker at 120 Hz. A world whose skin is larger
than that (the box world's 1/32 L is 3 cm when L is a metre) leaves a walker stuck at the foot of
a 10 cm sill; the room level's world keeps a millimetre.

A hit also says WHAT it touched, for the surfaces that do something: `solid` (the world's own id,
0 for none), `surface_vel` (how fast that solid is moving, L/s), `surface` (flags: `kLadder`) and
`bounce` (the share of the speed into it a landing gets back). A world with none of these leaves
them zero and the body behaves as before. In `box_world.hpp` each brush carries a `Surface`, and
`move_brush` moves one and sets its velocity.

**A brush map** answers it through its clip hulls: `genres/shooter/hull_world.hpp` traces the
mover's box through a list of brush models (hull 0 for a point, hull 1 for the player's box,
hull 2 for a larger one), turning the map's z-up axes into the engine's y-up ones.

## The classic row

`genres/shooter/row.hpp` (M18e) is the classic arena shooter's movement as rows of this mover and
of the swimmer, built from the server's settings in map units: the walk row (the ground's
factor in the air with the wish held to 30 along it, `gravity_lead` 1, `friction_whole`,
`clip_from_start`, `land_clip_speed` 300, the edge probe at the origin, a contact of one unit),
the fly row and the spectator row, and the kinematic swim (`along_wish`, the feet sample one unit
up). One classic command runs through them over the brush world, the 50 ms split, the swim-up
and the water jump being the plugin's rules over the mover. `tests/shooter_row_recording_test.cpp`
and the `pmove` lab hold it to the classic move's recordings within their own tolerance (0.01
unit, 0.05 unit/s), one command at a time and as whole runs, on 28 of the 35 scenarios (3443
lines; the worst is 1.4e-4 unit); the seven left out need what no row carries (unsticking, the old
spectator, three server settings). `kits/move/presets.cpp`'s `classic_arena` stays a
starting point in the same units, not this row.

## The bunny hop, read and flown

The classic move's air control (`genres/shooter/pmove.cpp`'s air acceleration) adds speed along
the wish only up to 30 units/s of it, so the most a command gains comes with the wish at right
angles to the velocity: it adds 30 across, turns the velocity by atan(30 / v) and raises v^2 by
900. A hopper holds the side key alone, keeps the view on the velocity and turns it with the
velocity: his turn rate IS his gain, at most `max_turn(v, 77)` (about 440 degrees a second at
300 units/s, 220 at 600). The jump runs before friction, so a jump pressed on the command he lands
loses nothing; one more command on the ground costs about 4 x v x dt.

A recorded pro's 2 on 2 (a multiview demo, followed player by player) reads exactly so:
`kits/shooterbots/hops.hpp`'s `read_hops` turns any track (a demo's, a bot's run) into its
frames (velocity, ground, the turn against the most, the view's lag behind the velocity) and its
hops (ground frames before each jump, the chain, the speed gained). Over the match the player
jumped 30 times a minute and chained 8.5% (5 in a row at best); on the long runs between items
he holds the turn at the most the move allows, switches side about once a hop in the air, reaches
about 600 units/s and spends one frame on the ground between chained jumps, his view about 4
degrees outside the turn (a frame late, as a recording shows it).

The bots' pilot flies it as its HOP mode (`bot/brain/pilot.hpp`): on a walk or drop link
at speed it jumps on landing (the button released between, as the move demands), picks its side
from where the route lies against the velocity (held 12 degrees and `hop_side_s`, or swung over
when the route lies 45 degrees off), sets the view ahead of the velocity by the turn it can make,
and, given the map's solids, flips side when the arc it is on meets a wall within 0.12 s. It
leaves the mode near the route's end, slowed on the ground or aiming at a player. Expert and
perfect bots hop with practised hands (no delay, no settle). Average bots hop the SIMPLE way
(`hop_simple`, steady hands): forward held with the side key of the way the route turns, the
view kept so the two keys' wish lies across the velocity at the angle that gives the turn the
route asks for, the side picked at each jump; it keeps its speed on a straight and gains in the
curves (speed p90 372 on the pro's trips, against the walk's 368 and the expert's 450). Novices
walk. On the pro's own
trips over a real map the expert hop takes about 1.2 times his time, the walk 1.6 times.

### The easy jump (`cl_speedjump`)

A player who cannot strafe can still hop for speed. With `cl_speedjump 1` (the player's own
setting, archived, 0 by default) holding forward and jump is enough: the client strafes for him
(`genres/shooter/speedjump_assist.hpp`, `assisted_command`) and every server runs the commands it
sends with its classic move, ours and any other alike. From the player's own state (the listen
server's player, or a remote server's prediction) it sends the jump let go while flying and pressed
while standing, and in the air the side key in place of the forward key with a yaw that puts the
wish where it gains the share asked of the best strafe's gain (a wish whose share along the way
is `30 x sqrt(1 - share)` adds `share x 900` to v^2).

The hops weave like a strafer's. The player's own yaw is the aim (his mouse left and right
steers; his pitch plays no part, the walk's wish being flat). At each takeoff the way turns back
across the aim, and in the air it turns the other way once it is 45 degrees past it
(`kSpeedJumpSwing`); an aim far off is turned to at the strafe's full rate while it gains, so
the player turns while hopping. The sent yaw is the side key's (left for a left turn) with the
wish 90 degrees off it, which keeps it near the way, as a strafer looks.

`cl_speedjump_view` (0..1, archived, 0.5) is how much of that swing the screen shows: the drawn
yaw is the aim plus that share of the sent yaw's swing, eased over a few commands; 0 a still
view, 1 a strafer's. A command with attack carries the view the screen shows, so a shot goes where
the player looks.

The server decides the share. `pm_speedjump` (0..1, a server setting like `pm_ktjump`, always
told to clients in the server info, 0 included) is the share a client strafes at; 0 turns the aid
off. The window's own listen server says 0.8; a dedicated server says 0 unless its owner sets it;
on a server that says nothing (another implementation) the client strafes at 0.8 (`kStockShare`).
The move itself never reads `pm_speedjump`: `tests/golden/shooter_pmove.txt` and the recordings
hold it. Over eight seconds from 320 the easy jump reaches about 611 units/s at 0.5, 733 at 0.8
and 803 at 1, the best weaving strafe the move allows; the heading sweeps about 62 degrees a
flight at 0.8 and 72 at 1, where people hopping past 420 units/s sweep 60-90 and gain 12-20 a
flight (`se-moves --dir` over the bots' 51 dm2 matches and an e1m2 4on4). The weave's width costs only forward distance: the speed comes from each
command's wish angle (`tests/shooter_speedjump_assist_test.cpp`). It is disclosed,
never hidden: the user info says `cl_speedjump 1`, so the server, its admins and the other
players can see it. On a remote server it needs the prediction (`cl_predict 1`).

**On Quake II's move** (`games/shooters_edge/q2/defs/q2_move.hpp`, the window's own server on a map of
brushes) the same aid runs by that move's own rules (`q2_jump_rules`). Its air has two laws:
with the server's air acceleration 0 (its default, and always in a single-player game) the air
adds up to the whole wish speed (300) at an acceleration of 1, so the best wish lies near square
to the way (a share along it of `W - A`, W the wish speed and A its step a command) and the hops
gain fast but turn slowly; with `sv_airaccelerate` in deathmatch it is the classic cap of 30 at
10. The aid's angle comes from one formula for every law (`along`: the share `c` that gains
`share` of the best gain, `c = sqrt(W^2 - share x (W^2 - c*^2))` with `c* = max(0, W - A)`), which
is the classic `30 x sqrt(1 - share)` wherever A passes 30. Its jump is the up move and needs the
same let-go: the window's jump button reaches the move as an up move of 200
(`q2_command`), and the aid lets go of both in the air. Two rules serve a slow air (a command's
step short of the air's cap, so a flight turns less than the swing; never the classic move): a takeoff near the aim turns the way the last takeoff did,
so the hops go out to both sides in turn; and an aim more than 90 degrees off at a landing
(`kSpeedJumpSteer`) is turned to on foot, the jump held back while the walk turns him, as a
player lands and turns at speed. Over eight seconds from 300 it reaches about 866 units/s at
0.5, 1077 at 0.8 and 1192 at 1 with the air acceleration 0, and 567, 688 and 761 with it 1
(measured 2026-12). `pm_speedjump` is a setting of Quake II's rules too, and the
endpoint's grants and votes (`*speedjump`) reach a map of brushes as any other.

The labs: `se-moves` (any demo, any player: the map as a wireframe from above and at an angle,
the path coloured by speed, the longest chain close up with the view's ticks, a chase view from
inside the map and its GIF, the lag and ground-frame histograms) and `se-hop` (the player's
trips replayed by the pilot's ways on the same map from his start and speed: walk, strafe, hop,
hop with human hands, the ideal hop; a trip his time beats the bots' by a quarter is flagged as a
trick or a shortcut the graph lacks).

### The way out of a teleporter (`pm_teleporthold`)

Where another teleporter's mouth stands close behind an exit (dm4, dm5 and dm6 all have such
pairs), QuakeWorld lets a player hold backward and go round and round, and whoever else comes
through is telefragged or telefrags him. Quake's own move ignored walking backward for 0.7 s after a teleport;
QuakeWorld's, which runs on the client, lost that rule. Our own Quake rules bring it back:
for `pm_teleporthold` seconds (0..2, 0.7) the part of the wish that points back against the way
the player was thrown is taken out of his commands (`genres/shooter/teleport_hold.hpp`). It is
measured along the way out, so turning round and running forward is held too; sideways, forward,
the jump and the view stay his. `pm_teleporthold 0` is QuakeWorld as it was made.

The server filters what it runs and tells clients the time in the server info; our client filters
its own commands with the same function before it predicts and sends them, so it is never
corrected. Another client feels a small pull only while it steers back inside that time. A mod's
own program (a `progs.dat` or a compiled module) starts at 0, its own ways kept, and its server's
owner may set it. The original move (`sv_playermove original`) keeps its own rule, backward
only. It is a rule of play, so the look's settings (`r_quality`, `vid_classic`) do not touch it.
Held by `tests/shooter_teleport_hold_test.cpp` and `tests/shooters_edge_remote_play_test.cpp`; the
`se-teleport` lab with a real map counts the times through: holding backward for 10 s on dm4, dm5
and dm6, 28 to 35 at 0 and 8 or 9 at 0.7, his body on one of the exits all of the time at 0 and a
quarter of it at 0.7.

A telefrag, by arriving or spawning, takes a player whose box the newcomer's meets.

## Moving ground and pushes

What moves a body from outside its own step (`push.hpp`), and the order a game runs it in:

1. **Move the solids** (`move_brush` in the box world, the game's own movers elsewhere).
2. **Carry the bodies** on or against them: `carry(spec, world, state, solid, delta)` moves a body
   that stands on that solid (its `ground_solid`) or that the solid now overlaps, by the solid's
   move. It returns false when the body has nowhere to go (a crush), and leaves it where it was:
   what a crush does (stop the mover, hurt the body) is the game's.
3. **Step the bodies.**

While standing, `MoveState::vel` is the body's own velocity RELATIVE to its ground, and the
ground's is in `ground_vel`: a body standing still on a moving platform has zero velocity and is
carried. Leaving the ground (a jump, walking off, a push upward) adds the ground's velocity, so a
jump off a moving platform keeps its speed and lands back on the same spot of it; landing takes
the new ground's plan velocity off again.

- **`push(state, dv)`** adds a velocity change: a knock-back, an explosion. Any upward part takes
  the body off the ground and spends its coyote time, so a knock is never turned into a jump.
- **`launch(spec, state, v)`** sets the velocity outright: a jump pad.
- **`arc_velocity(from, to, apex, gravity)`** is the launch that peaks `apex` above the higher of
  the two points and comes down on `to`, so a pad aims at its landing spot. Gravity by halves keeps
  the arc's height exact at any step rate; where it lands moves by less than one step's travel.
- **Ladders** are a surface flag, not a kind of solid (§ The model, step 2).

A body's state is still all in `MoveState`, so a predicting client replays these the same way:
the ground's id, its velocity and `on_ladder` are part of what it keeps (§ Prediction).

## Knobs as cvars

Every knob has a row in `knobs.cpp` (its bare name, unit, range and help) and nowhere else.
`bind_knobs(cvars, spec, prefix, flags)` (`cvars.hpp`) binds each row to the game's console as
`prefix` + its name: a set parses, clamps and writes straight into the `MoveSpec` field, so the
step reads its own struct with no lookup. The defaults are the row's values when it is bound
(binding moves no bit; `reset` returns to the game's row), and each cvar's help ends with its
unit, which `ge cvar ls` prints beside the value.

The default tier is the server's rules: prefix `sv_` and flags `kServer | kServerInfo`. Only the
server's console or cfg sets them; every client gets their values in the server info and follows
them (`Cvars::apply_info`); a client's own `set sv_gravity 100` is refused with the reason, so a
server and its predicting clients step the same row. A single-player game that lets the player
tune the feel binds them with its own prefix and `kArchive` instead.

A server's row is a cfg file:

```
// server.cfg: a heavier, faster arena
sv_gravity 900
sv_maxspeed 340
sv_airaccelerate 1
sv_jumphold 1        // hold jump to keep hopping
```

`apply_cfg(spec, path, error)` runs one on a spec as a server's console would, with each refused
line named by file and line, and the labs take it as `--cfg=<file>` (applied before `--set`), so
a cfg and the same `--set` give the same digest (`tests/move_cvars_test.cpp`).

## Leaning round a corner

`move/lean.hpp` (its rule alone, in floats or doubles: `lean_moved`, `move/lean_rule.hpp`), off
unless a game sets `lean_limit`. The eye tilts sideways while the body stays
put, so a player can look past a wall's edge without stepping out:

- **The keys** (`MoveCmd::lean`, -1 left and +1 right, both held 0) count only while the stick asks
  for no move forward or back and no jump; crouching is allowed. A game's own reasons (a mounted
  gun, a weapon firing, a held object) set `lean_barred`, which counts as no key.
- **A constant speed, no easing**: the limit over `lean_grow_time` a second toward the side asked
  (switching sides crosses at that speed), held to the limit; with no key, the limit over
  `lean_back_time` back to upright, stopping there. The stance, the speed and the ground change
  nothing.
- **The wall's cut**: while a key counts, a box (`lean_box_half`, `lean_box_low`, `lean_box_high`
  about the eye) is swept from the eye toward the leaned eye with the world's own trace, and the
  lean is multiplied by the share of the way it went; a box that starts inside something gives no
  lean. The way is the view's right turned by its roll plus the lean's (`lean_roll` at the limit),
  or, with `lean_dip` set, the view's right with its height part replaced by the dip (down on
  either side, so the trace looks a little under the eye's line).
- **The body**: while the lean is not 0 the step drops the command's sideways move (no strafing
  while leaned); the hull never changes. The step runs the lean first, in every mode.
- **On the wire**: the lean is a field of the body's row and its keys and bar are buttons of the
  command's bytes, so a predicting client leans as the server does. The view's own roll is not
  sent; a game that rolls the view in its commands carries it.
- **What it leaves to the game**: what leaning does to firing, reloads, the muzzle point, the held
  weapon's tilt, the figure's animation and the crosshair.

The `move-lean` lab charts the lean over a press and a release for two tunings, in the open and
beside a wall, and the lean a wall or a shelf allows by its distance, level and dipped.

## What a camera reads

The camera (M26) reads the body and never writes it: `MoveState::grounded`, the plan speed
(`flat_length(vel)`) for the bob, the vertical speed for the landing dip, `crouch` (0..1) and
`eye_height(spec, crouch)` for the view height, and the step's `MoveEvents`: `kLanded` with its
`impact`, `kJumped`, `kSteppedUp` / `kSteppedDown` with `stepped` (the height the view smooths
over), `kSlideStart`. With a lean, `lean_shift(spec, s, cmd)` is the eye's move off upright and
`lean_view_roll(spec, s)` the roll it adds. A teleport is the game's to report.

## Water

Swimming is not a mode of the mover. When the game's water query says the body is in deep
enough (M24d's immersion levels), it hands the body to the swimmer (`engine/water/swim`), whose
kinematic regime is the classic first-person swim; when the swimmer climbs out, the body comes
back with its position and velocity and `MoveState::grounded` found on the next step. The
swimmer decides only the velocity: `carry_along(spec, world, state, dt, step_up)` moves the body
through the world along it (the slide, and the step's lifted try when asked), with nothing else
applied, so a swimmer meets walls and floors as a walker does.

## Prediction

A server steps each player's body from the player's commands, and the player's own client steps
the same body from the same commands at once, so the hand is never a round trip behind
(`kits/move/wire.hpp`, over `engine/net`'s replication, `docs/networking.md`). Three pieces make
the two steps the same:

- **The body as a row.** `pack_body` turns a `MoveState` into `kWireFields` (16) numbers, each
  with a range and the bits it needs on the wire (`wire_fields()`): the feet (28 bits over
  +-16384, a 1/8192 of a unit), the velocity (26 bits), a word of flags (the mode, on the ground,
  crouched, sliding, the jump's button and its rise, on a ladder, the air jumps left and the
  ground's solid, up to 4095), the crouch's share, the three timers (coyote, the jump buffer, the
  slide's), the ground's normal on the plan (its height rebuilt) and the ground's velocity.
  Everything a step reads is in it: a body rebuilt by `unpack_body` steps as the one it came from
  (`tests/move_wire_test.cpp` replays every static scenario so). The replication keeps the row on
  its grid after every step on both sides, so a client that replays the same commands from a
  snapshot reaches the server's body to the bit.
- **The command as bytes.** `pack_cmd` writes 9: the stick a signed byte a direction, the yaw in
  1/65536 of a turn, the pitch in 1/32767 of a quarter turn, the buttons, and the command's
  milliseconds. The sender predicts with what `unpack_cmd` reads back, never its own doubles.
- **A long command split under a cap.** A frame that hitched sends one long command. `step_wire`
  (the step the server and the client share) steps it in `split_count(dt, max_dt)` equal pieces
  no longer than the cap, the count settled by the length alone, so both sides split it alike and
  the body moves as it would at the fine rate: on the stairs a quarter-second frame stepped whole
  ends 4 m short of the fine run, split under 20 ms it ends 7 cm past it (`move-predict`'s hitch).

What the client does with a correction is the replication's: the commands since the acknowledged
one replayed over the server's word, and the error drawn out through the spring (M17o), never
snapped below `snap_distance`. Measured by `move-predict` at 60 Hz over seven scenarios: on `lan`
nothing is ever corrected; on `broadband` and `wifi` one command at the start (the server steps
the first one twice before the second arrives) leaves the drawn body 12 cm off for a moment; the
worst drawn gap is 17 cm on `mobile`, 33 on `bad` and 66 on `awful`, all under the 1 m bound the
lab holds. A knock-back the client cannot predict (the server shoves the body 8 m/s sideways) is
shown about a round trip later: the prediction jumps onto the server's path and the drawn body
bends over to it, within 10 cm in 0.28 s on `wifi`.

## Determinism and cost

A step is a pure function of the row, the state, the command, `dt` and the world: no clock, no
random draw, no allocation, every transcendental from `core/libm` (the yaw's sine and cosine, the
strafer's arc cosine). So a run replays to the bit from its commands, and every scenario's digest
is held golden (`tests/move_scenarios_test.cpp`). A step costs a handful of traces (the move,
at most four bumps, a step-up's three, the ground probe, the edge probe), so its cost is the
world's trace.

## The labs

| Lab | Question |
| --- | --- |
| `move-strafe` | How much speed does each row let a strafe jumper gain, at which angle, at which step rate? The classic row's speed over a run (a run, straight hops, the strafe jumper two ways), every row strafe jumping, the gain of one step of air against the wish's angle with the best angle marked, the paths from above, and the end speed by step rate |
| `move-predict` | Played over each network preset, how far does a predicted body stray from the server's? Each scenario's hand on the client's prediction, every command's error and drawn gap against the server's body, one box a preset; a knock-back the client could not predict charted (server, prediction, drawn); a long frame on the stairs stepped whole and split under the cap |
| `move-lean` | How fast does a lean grow and return, and how far does a wall or a shelf let it go? The lean over a press and a release for two tunings, in the open and beside a wall; the lean reached by the wall's distance, a wall, a shelf level and dipped |
| `move-trace` | What does each scenario do? The feet and the top of the head from the side with the world's solids (or from above when the path turns), take-offs, landings, bounces, ladders, slides and walking off marked, the moving solids drawn where they start; every row's running jump; a table of every run's numbers and digest. `--preset` and `--set` retune a run |

## Decisions

- **One model, rows of numbers.** The shooter's, the platformer's and the walker's feel differ
  in numbers, not in code paths, so a game tunes by cvars and labs, and a new kind of game is a
  new row.
- **A box hull, not a capsule.** Boxes sweep exactly against brushes, step cleanly onto stairs
  and are what an arena shooter's maps are built for. A capsule is a later row when a game
  needs one.
- **Gravity by halves.** A jump's height does not depend on the step's length, so a 60 Hz client
  and a 250 Hz client jump equally high. Strafe-jump gain still depends on it, as it is gained a
  step at a time; the game fixes its step rate (`move-strafe`'s rate chart).
- **The trace is a function pointer**, not an interface with virtuals: one indirect call per
  sweep, and any world can answer it.

## Later

A rotating platform (carry turns the body and its view), a capsule hull and a heightfield trace
wait for a game that needs them; so does a world that moves under a predicted body (the client
predicting a moving platform with it, M17p's predicted world).
