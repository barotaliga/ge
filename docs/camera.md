# The camera

Where a picture is taken from, and how it moves: a skier's chase boom and helmet lens, a
racer's bumper and trackside cameras, a shooter's eyes with their bob, roll and kick, a
broadcast director's cuts, and every hand-over between them. All of it is built; this page
says how it works and why. The procedures are the `camera` skill's, and the milestone rows are [`goals.md`](goals.md)
M26a–M26f.

The engine is genre-agnostic, so the camera is too. Every game of the kinds the engine serves
asks the same few things of a camera, in different proportions:

| Kind of game | What its camera has to do |
| --- | --- |
| A skier or a snowboarder | A sprung boom behind the rider that leans with the mountain, keeps the rider in frame through a cliff drop, pushes off trunks and conveys speed; worn lenses at the tips and the helmet that pitch and roll with the body |
| A racer (car, sled, craft) | A chase boom with weight, a bumper, a hood and a cockpit lens with a head on a neck, trackside cameras a director cuts between |
| A first-person shooter | The eyes at a view height, stepped up stairs smoothly, bobbed by the stride, rolled by a strafe, kicked by a shot or a hit, dipped by a landing, zoomed; the angles under the mouse with no lag at all |
| A flyer (a wing, a canopy, a plane) | A follow lens in three dimensions that banks with the flyer, a lens that looks down a long fall at the landing |
| Any game | Cuts, blends and flights between views; a shake with a shape; a replay's lenses; a developer's free camera; comfort settings |

All of them are built from the same parts: a POSE, FOLLOWERS with weight, RIGS that turn a
subject into a pose, MODIFIERS added on top, and TRANSITIONS between rigs. A game names the
rigs it uses and writes their numbers as rows.

## The layers

```
games/<game>          its ladder (which rigs, in which order, their rows), its director (when to
        │             cut), what its subject is, its cvars' defaults and units
kits/<world>      a world's own readings for a rig, when a world has them (none yet: the
        │             mountain's lean is the ground callback below, read by any boom)
engine/camera         the pose, the followers, the subject, the rigs, the modifiers, the world
        │             queries (ground, line clear, obstacles), the transitions, the camera
        │             stack, the cvars (console/), and the labs. Pure C++: no GPU, no platform
        ▼
engine/render         FrameView: the eye, heading, pitch, ROLL, fov, near. The renderer reads
                      the pose and nothing else of the camera
```

`engine/camera` depends on `core` only (and `console` for its cvar binding, in one file). It
reads no simulation state: a game fills a `Subject` from its own state each frame, so the same
boom follows a skier, a sled or a car without a word of any of them.

## The frame

The camera runs once per DISPLAY frame, after the simulation's steps and before extraction:

1. The game fills the `Subject` from the INTERPOLATED state between the last two steps (the run
   clock's alpha), so a 144 Hz display over a 120 Hz step sees smooth motion, and a first-person
   game takes the view angles straight from this frame's input (the mouse is never interpolated
   or smoothed: a look that lags the hand is the one thing a shooter cannot forgive).
2. `Camera::update(subject, world, dt)` runs the active rig, keeps the ladder's other rigs warm,
   runs the transition, then adds the modifiers, and returns a `Pose`.
3. `to_frame_view(pose, view)` writes the eye, heading, pitch, roll, fov and near into the
   frame's `FrameView`.

**The camera never feeds the simulation.** A shooter's view angles are the player's input and
go to the simulation as part of the step's command; the bob, the roll, the kick and the shake
are presentation alone, so two players with different `v_bob` play the same game and a replay
plays back the same. **The camera is deterministic for a given sequence of `dt`s**: it uses
`core::libm`, `core::Rng` and nothing else, so a lab that feeds it a fixed frame rate has a
digest on every CI row, and `make libm-check` scans `engine/camera`.

**No allocation in a frame.** A camera's state is fixed-size and made at create time.

## The pose

```cpp
struct Pose {
  double eye[3];        // world metres
  double yaw, pitch;    // the world's conventions (core/math.hpp): yaw 0 = +z, clockwise from above;
                        // pitch positive up
  double roll;          // right side down positive, rad
  double fov_y;         // vertical field of view, rad
  double near_m;
};
```

A pose is blended component by component: the eye linearly (in the subject's frame during a
transition, below), the angles the short way round, the fov by its tangent (so a blend between
a 50° and a 90° lens changes the picture's scale evenly). The renderer's `FrameView` gains a
`roll` (0 by default, and the matrices skip the roll entirely at 0, so no picture moves).

**The field of view** is stored as VERTICAL internally. A player's setting is HORIZONTAL at a 4:3
reference aspect (`fov 90`), converted once: wider screens see more at the sides and the same
height (Hor+), which is what every first-person player expects of the number.

## The subject

What a rig reads of the thing it follows, filled by the game each frame:

| Field | What |
| --- | --- |
| `pos[3]`, `vel[3]` | World metres and metres a second (interpolated) |
| `q` | Body to world (`core/quat`): x right, y up, z forward |
| `heading` | The way the body faces, rad; `travel` is read off `vel` |
| `look_yaw`, `look_pitch` | The player's view angles, where the player aims them (first person, a free look on a boom) |
| `grounded` | Whether it stands on something; the moment it leaves and lands are read off its changes |
| `ground_speed`, `fall_speed` | For the bob and the landing dip (derived from `vel` when the game leaves them) |
| `crouch` | 0 standing .. 1 crouched |
| `surface` | 0..1, how rough the ground is under it (a groomer's chatter, gravel): the tremor's share |
| `events` | This frame's moments with a size: a landing, a hit (and its direction), a shot fired, a teleport |

A teleport (a respawn, a reset, a lift's top) is an event, never a jump the followers chase:
the camera SNAPS its followers and starts the arriving rig fresh.

## Followers: weight without lag where it hurts

Every reading a rig chases goes through a FOLLOWER, never a raw copy and never a bare
exponential ease:

- **The second-order follower** (`f`, `zeta`, `r`): a mass on a damped spring placed by its two
  poles, `f` the natural frequency in Hz, `zeta` the damping ratio (under 1 overshoots and
  breathes, 1 critically damped, over 1 creeps), and `r` the response (0 starts from rest, 1
  meets a step at once, 2 tracks a steady ramp with no lag, over 1 anticipates). A first-order
  ease moves fastest the instant the target jumps, which reads as a lens with no weight; a
  second-order one has to be accelerated into a move and settles out of it, which is what a
  heavy head on a crane looks like. Each frame is solved exactly (the closed form of the
  under-, critically and over-damped cases, the target held over the frame), so a long frame on
  a slow device draws the path a short one would have, never a ringing or exploding one; the
  `camera-follow` lab holds it, and a semi-implicit step with a clamped mass (the cheaper
  choice) strayed by a fifth of a step at 30 Hz there. Scalar, angle (the short way round, free to wind) and vector forms.
- **The critically damped spring by half-life**: one number, the time to halve the distance, for
  the readings that need no character (the arm letting back out after a pull-in).
- **The dead band**: a follower may ignore its target within a band and chase only what leaves it
  (the boom's look keeps a skier anywhere inside a soft middle of the frame, the way a composer's
  dead zone does), entered and left smoothly so the band's edge is never felt.

**Frame-rate independence is a measured property**, not a hope: the `camera-follow` lab runs every
follower at 30, 60, 120, 144 and 240 Hz and with long frames mixed in, and holds the paths to one
another within a bound.

## The rigs

A rig is a ROW of numbers and a function `frame(row, subject, world, state, dt) → Pose`. The
difference between two cameras is the row. The kinds:

### First person (`FirstPerson`)

The eyes of a body that walks, runs and jumps. Every number is a row a game sets and a cvar a
player may change:

- **View height** over the body's origin, eased between standing and crouched.
- **Step smoothing**: a body stepping up a stair rises instantly in the simulation, the eyes
  follow it over a fraction of a second, so a staircase is a ramp to the eye and not a judder.
- **The bob**: the stride as a cycle in time (`bobcycle` s, the share of it that rises,
  `bobup`), its height in proportion to the ground speed (`bob`), clamped; zero in the air. A
  weapon's sway reads the same cycle (a game draws its weapon off the bob it is handed: the
  state keeps each frame's, `FirstPersonState::bob`). The eye carries `bob_eye` of it: 1 its own,
  0 when a game gives the eye's bob up (a raised eye), 2 when the weapon's bob rides the head too.
- **The roll**: a strafe tips the horizon (`rollangle` at `rollspeed`, in proportion to the
  sideways speed, capped) — and a hit from the side rolls it away from the blow.
- **The kick** (the view punch): a shot or a hit hands a pitch and roll impulse to a stiff
  follower that springs back (`kicktime`, `kickpitch`, `kickroll`); the angles under the mouse
  are never touched, only the picture.
- **The landing dip**: a landing's fall speed pushes the eyes down on a spring and lets them
  back up; a long fall dips more and slower, capped.
- **The zoom**: the fov eased to a zoomed one and back, the look's sensitivity scaled with it by
  the game.
- **Idle sway**: a slow breathing drift, off unless a game turns it on.

The classic first-person look is a set of rows: the stride, the roll and the kick at the
numbers a classic config sets, in that game's units (below).

### Shooter's Edge's view

`classic_first_person(unit_m)` is the classic look as a row, in the game's own units, and
Shooter's Edge frames it on the player (`games/shooters_edge/client/view/present.hpp`), its camera
cvars bound at the classic defaults (`add_view_camera_cvars`):

| What | The classic look | Cvars (defaults) |
| --- | --- | --- |
| View height | the mod's view offset (22 units) over the origin; dead, 16 units under it | `v_eyeheight` (0: the mod's) |
| The bob | 0.3 of the horizontal speed × `v_bob` plus 0.7 of it × the sine of the stride's phase (a stride `v_bob_cycle` s long, its first `v_bob_up` rising), clamped to -7..+4 units; its clock runs on the ground only and in the air the last bob is held | `v_bob` 0.02, `v_bob_cycle` 0.6, `v_bob_up` 0.5 |
| The roll | the side speed × `v_rollangle` / `v_rollspeed`, capped at `v_rollangle`; strafing right rolls the right side down | `v_rollangle` 2, `v_rollspeed` 200 |
| The kick | a blow's count (half its armour plus half its blood, at least 10) × its side share × `v_kickroll` into the roll and × its front share × `v_kickpitch` into the pitch, TOWARD the blow (`kick_to_source`); a new blow replaces the last; fading linearly over `v_kicktime` | `v_kicktime` 0.5, `v_kickpitch` 0.6, `v_kickroll` 0.6 |
| Steps | on the ground and higher, the eye rises at 80 units a second, never more than 12 behind; otherwise with the body | |
| Landing | no dip | `v_landdip` 0 |
| Dead | the view rolled 80 degrees | |
| Lens | 90 degrees horizontal at 4:3, wider screens see more at the sides (Shooter's Edge starts every game at `fov` 110, with `v_rollangle` 0 and `v_bob` 0) | `fov` |

These are the first classic client's defaults; the competitive community's client ships the bob,
the roll and the kick at 0, which a player gets by setting them so. The `se-view` lab runs the
view through a scripted run and holds it to these formulas, worked out on their own from the
server's state, within 0.01 units and degrees.

**On a joined server, in a played demo and in a demo's video** the same rig runs on the eye
(`games/shooters_edge/client/demos/demo_eyes.hpp`): a recording keeps the player's place and look, never
the view he saw, so the window rebuilds it with the player's own camera cvars. The velocity is a
joined game's prediction, else the client recording's player state as sent, else (a multiview
recording, a single-player demo) the change of place between the last two frames read; the
ground is the prediction's, else the player's box traced 2 units down the level's player hull
onto a floor no steeper than the move's; the blows are the damage messages to the player, each
taken once however many frames were read since the last picture; dead the eye drops and the
view rolls 80 degrees. Quake II's recordings carry their rules' view and are drawn as sent.
The `se-demo-eyes` lab plays a demo the window's way and charts the eye's height, roll and pitch
as recorded and rebuilt.

**The stride view, any game's choice.** `v_stride 1` swaps the rig's bob and strafe roll for
Quake III Arena's walk (`games/shooters_edge/classic/stride_view.hpp`), on a map played here, a
joined server and a played demo: a stride clock turns with the speed on the ground (0.4 steps a
millisecond, 256 a stride of two feet) and waits in the air; each step lifts the eye (its share
× the floor speed × `v_stride_up`, at most 6 units), nods the view (× `v_stride_pitch`, from
at least 200 units a second) and rocks it to that foot's side (× `v_stride_roll`); running
forward tips it down (× `v_stride_runpitch`) and a strafe leans it (× `v_stride_runroll`).
`v_stride_gun 1` sways the held weapon with the steps and drifts it with the clock, in place of
the hand's own. Both are off by default, so every game keeps its own feel; Quake III Arena
draws its own view through the same code under its own settings (`cg_bobup` and the rest).
Quake II's rules work the walk out on the server, so the window asks them to leave theirs out
(the user info key `cl_stride`: 1 the view's bob and run tilt, 2 the gun's stride sway); its
server then sends the view with only the kicks and the turn's lag, says so in the player's numbers
(`own_walk`), and the window draws the stride there. A server that does not answer the ask (a
game library's rules, another Quake II server) keeps its own walk and the window adds none. The
`se-stride` lab charts the stride against the
game's own bob over a scripted run.

**Quake II's view is the rules'.** On Quake II's rules (a map of brushes) the server works the
view out once a rules frame (0.1 s) and sends it in the player state, so every client, ours or
another, shows the same view; the window turns its own bob, roll and kick off and eases what the
rules sent between their frames. `games/shooters_edge/games/q2/defs/q2_view.hpp` is the rule, any game on the
Quake II's rules calls it, and its server settings are:

| What | The rules' view | Server cvars (defaults) |
| --- | --- | --- |
| The stride | a clock stepping 0.0625, 0.125 or 0.25 a frame by the ground speed (5..100, to 210, past it), its last step kept in the air, 4 times as fast ducked; its share \|sin(clock × π)\| | |
| The bob | the share × the speed × `bob_up` lifts the eye (at most 6 units); × `bob_pitch` nods the view, × `bob_roll` sways it (its side flipped each stride; both × 6 ducked) | `bob_up` 0.005, `bob_pitch` 0.002, `bob_roll` 0.002 (our servers start at 0: no bob) |
| The run | the speed along the view × `run_pitch` dips it, across it × `run_roll` rolls it (a strafe right: right side down) | `run_pitch` 0.002, `run_roll` 0.005 (our servers start at 0: no lean) |
| A blow | the push × 100 / the health, at least half the points (at least 10), at most 50; 0.3 of it rolls the view toward the blow's side and tips it away from its front, fading over 0.5 s | |
| A fall | a severity of 15 or more tips the view down by half of it (at most 40) and lowers the eye by 0.4 of that, over 0.3 s | |
| A shot | the weapon's kick for one frame (the blaster and the launchers 1 degree up and 2 units back, the shotguns 2, the rail gun 3; the machine and chain guns a random shake; the big gun's long kick) | |
| Dead | no kick; rolled 40 degrees, looking 15 up toward the killer | |
| The eye | the view height, less the fall's dip, plus the lift and the shot's push, held to -14..14 across and -22..30 up | |

The `se-view` lab runs the same script on Quake II's rules (`--rules=q2`, or a Quake II's map)
and holds the fixture's bob, strafe roll, blows, shot and dead view to these numbers.

### The own body (`OwnBody`)

A game that draws the player's own figure under the first-person eye (`v_body`) moves the eye
the way a real head carries it (`engine/camera/own_body.hpp`), so a look down at the feet sees the
chest and the legs from where the eyes would be. In the body's forward/up plane, every length
from the eyes looking level:

| Point | Default | What |
| --- | --- | --- |
| the eyes | 0.10 m ahead of the middle line | where a game puts its eye is the middle line, at its eye height |
| the neck's base | 0.21 m under, 0.10 m behind | the neck bends here, `neck_share` 0.45 of the look |
| the nod joint | 0.03 m under, 0.085 m behind | the head nods here through the rest |

The look's pitch is held to 75 degrees down and 60 up (past them only the eyes turn, the head
holds): `E(c) = N + R(c * neck_share)(J - N) + R(c)(E0 - J)`. At the reach down the eyes are about
6 cm further forward and 14 cm lower than level; looking up they go back a little.
`place_own_body_eye` moves a pose's eye by its own yaw and pitch; `own_body_eye` gives the offset.

The figure is drawn only below `hide_below_m` (0.12 m) under the standing eye: its head and neck
are cut off by the morph pass's level cut (`render/morph.hpp`'s `MorphDraw::cut`), so they never
cover the view. Each game hands its player model's build (`CameraDefaults::body`); the player
tunes it with `v_body_ahead`, `v_body_neck` and `v_body_hide` (`own_body_of`).

### The breath (`BreathRow`)

The first-person head breathes (`engine/camera/breath.hpp`, `v_breath`): a game steps it each
frame with the body's speed and adds its offset to the eye, and leaves the offset out while the eye
is under water (Shooter's Edge fades it out in 0.2 s and back in over 0.6 s, the effort still
stepped, so a swimmer comes up breathing hard: `client/figures/own_body.hpp`'s `OwnBreath::air`). The EFFORT (0 rest, 1 the hardest)
follows the speed between a walk (1.5 m/s) and a run (7.5 m/s) slowly: it climbs by a 25 s time
constant, and once the work stops falls in two parts, 60% by 20 s and the rest by 120 s, the way
breathing recovers after exercise (quickly at first, then over minutes). The effort sets:

| | Rest | Hardest |
| --- | --- | --- |
| breaths a minute | 14 | 45 |
| a breath's size | 1 (about half a litre) | 5 (about 2.5 litres) |
| inhaling share of a breath | 36%, the exhale passive and done by 80% of the rest, then a pause | 47%, the exhale filling its time |
| heart (a readout for sound) | 65 | 185 |

On each breath the ribs and collarbones lift the shoulders, which carry the neck and head up; the
neck extends a little, so the head tips back and comes back over the spine: at rest about 1.2 mm
up, 0.8 mm back and 0.1 degrees of tip on a full breath. Past half effort the neck's own
breathing muscles (the scalenes and sternocleidomastoids) join in and lift and tip the head up to
three times more on each gasp, so after a half-minute run the eye heaves nearly a centimetre a
breath and calms over the next minute (`camera-breath` lab). `BreathState::volume` (0..1) is
what a game swells its figure's chest by. Movement is rhythmic; nothing in it is random.

### The jolt (`JoltRow`)

What a fight does to a first-person head (`engine/camera/jolt.hpp`, `v_jolt`). A game tells it what
happened, steps it once a frame and puts its offset on the pose it already made (`place_shake`), so
it sits on any game's own view, a rules' view sent by a server too:

| What happened | What it does |
| --- | --- |
| **A blast** (a place, a reach, a length, a size) | felt by size × (1 − distance / reach)², read against the eye every frame, so running from it takes the shake away; smooth waves up to 9 Hz that rise in 0.03 s and die over its length, and the head rocked away from it once. Blasts at once add as energies and press against the most |
| **A blow** (its direction, its damage) | the head goes with it: from the front it is thrown back, from the right it rolls left side down, the eye 2.5 cm the same way at the most; a spring at its furthest after 0.1 s and still after half a second; 40 points tip about 3 degrees of roll or 1.5 of pitch, and no pile of blows passes 5.5 and 2.5 |
| **A landing** (the fall speed) | nothing to 7.5 m/s, over an ordinary jump; past it the eyes sink (at most 18 cm) and the view nods down with them |

The picture moves, never the aim, so the pitch and the yaw, which take the crosshair off the true
aim while they last, are kept small and the roll carries the tip. A game with a hit kick of its own
leaves that out while the jolt is on, or the two pull against each other. At `v_jolt` 0, or with
nothing happened, the pose keeps its bits. `camera-shake` charts it.

Shooter's Edge's games take it on every first-person view (a map played, a game joined, a recording,
TV, a video): `games/shooters_edge/client/view/view_jolt.hpp`. `v_jolt` is 1 and classic mode holds it at 0.

- **Blasts** come from the shared effects, by what each explosion burns as: a rocket's or a grenade's
  is felt within 12 m, a great one (the BFG10K, a boss) within 25 m, an energy bolt's not at all.
  Quake III Arena's BFG, which fires five a second, is felt as a rocket's.
- **Blows and landings** are told in `HeadKnocks` (`client/view/head_knocks.hpp`: `knock_blow`,
  `knock_landing`), except where the view already reads them (Quake's blows; a player whose move it
  follows). Harm with no place of its own (a fall, slime, drowning) tips the head nowhere.
- **The game's own hit kick and landing dip** stand aside while `view_jolt_strength()` is over 0. Quake
  II's server sends them mixed into one view, so `games/q2/client/q2_own_kick.hpp` tells them apart by the
  frame that flashes him hurt and the frame his feet touch down.
- `v_kickpitch 0` with `v_kickroll 0` turns the blows off here too.

### Boom (`Boom`): the chase camera

A lens on an arm that stands behind the subject on a yaw that FOLLOWS the way it travels, at a
height that is sprung rather than bolted:

- **The yaw** follows the heading, with `slip` of the travel direction blended in (a skid shows
  its slide), on a second-order follower.
- **The height** follows the subject's on the ground and softer in the air (`lift`, `lift_air`),
  which is what makes a flight hang; the lag is let run only to `lag_max`, eased into rather than
  hit, so a subject falling off a cliff never falls out of the frame.
- **The incline**: the arm rises up the slope behind by a share of the ground's pitch read along
  its bearing from just behind to where the subject will be in `ahead` seconds, so the lens tips
  before a face drops away and a steep slope reads steep (a lens that aims level shows half a
  picture of sky; one that tips all the way reads every slope as flat).
- **The composition**: the look pitches to stand the subject at `place` of the half-fov below the
  middle, the same place on a gentle slope and a steep one, and never lets it out of `frame` of
  the half-fov (the look tilts to follow a drop).
- **The sense of speed**: the fov widens with speed while the arm pulls in along its own line by
  `hold` of what keeps the subject its size, so the world rushes out past the edges and the
  subject stays put (widening the field is the one cue measured to raise the speed a player
  reads; running the arm out with speed shrinks the subject and reads slow); the SURGE lets the
  arm out under acceleration and in under braking; the TREMOR buzzes the lens past a brisk pace on
  rough ground and goes quiet in the air.
- **The bank**: the horizon takes a small share of the subject's roll on the ground (`bank`), and
  its own share in the air (`bank_air`, none for a skier's boom): a lens chasing a craft through
  a turn flies it banked with the craft.
- **The fall look**: once a flight's arc says the subject has a long way to fall, the arm climbs
  over its back and the look tips down to hold both the subject and the landing.
- **Clearance**: never closer than `clearance` to the ground under the lens; the arm is pulled in
  AT ONCE to the first thing the line from the subject's head to the lens runs into, and let back
  out slowly; and pushed sideways off point obstacles (trunks, posts) inside a soft radius, the
  way a magnet answers its like pole, so a lens passing a tree gives it a metre and no more
  instead of jolting at the subject.

### Mounted (`Mounted`): a lens worn by the body

A point in the body's own frame (the tips of the skis, a helmet, a bumper, a hood, a cockpit
seat) looking along the body's forward axis, pitching and rolling with it by `roll_share`.
Bolted rigidly it is a still photograph on smooth ground, so a HEAD ON A NECK carries it: the
eye is pushed off upright by the body's acceleration (read by differencing VELOCITIES, never
positions, so a step rate that is not a multiple of the display's cannot shake it), through a
stiff, well damped follower bounded by the neck's arc; a hit throws the head with a directional
impulse. Under that, a fine GRAIN of the surface as motion.

### Orbit (`Orbit`), planted (`Planted`) and free (`Free`)

- **Orbit**: round the subject at a radius, a height and a rate; a menu's drone.
- **Planted**: a lens standing still in the world (a trackside camera, a TV gantry, an impact
  camera waiting for the subject), its aim on a follower that pans to hold the subject and a zoom
  that holds its size in frame; given up when the line to the subject closes.
- **Free**: the developer's flying camera, under the input's actions, through anything.

### The death camera (`HeadView`)

When the player dies, `step_head_view` (`engine/camera/head_view.hpp`) moves the eye from where it
was onto the HEAD (a fallen body's head; a flying head gib; any point the
game names) over `ease_s` (0.4 s, smootherstep, toward the head as it moves) and rides it. Upright
(`kHeadUpright`), the view stays level and turns toward a target the game names (the body, the
scene) by a follower, never more than `pitch_max` off the level; turning (`kHeadTurns`), the view
held at death is turned by the head's turn since death, eased in the same way, so it rolls and
tumbles with the body or the gib (`turn_between` makes a gib's turn from its angles at birth and
now). Coordinate free: the game's units and up, forward and up vectors in and out.

Shooter's Edge's `v_deathcam` (0 the classic death view, 1 upright, 2 turning;
`games/shooters_edge/client/view/death_view.hpp`) runs it after the view is built, in every mode: a map
played here, a joined server, a demo, TV and `-demovideo`. Dead, his own figure is drawn so it
falls (`v_ragdoll`), and the eye rides its head, a little out of the face, looking at
the body's centre of mass; gibbed, it rides his head entity 8 units over its origin, turned by its
angles where the server turns it, else tumbling by how fast it flies, looking back at where he
died. Quake III Arena's drawer answers for its own figures (`WorldThings::head_of`): his fallen
body's head, or the skull of his burst; a body torn apart gives the piece that
carries the head. The `se-deathcam` lab films his own death by rocket at each setting on our rules
(and the pack's), `se-q3-deaths --deathcam=1` Quake III Arena's.

## Modifiers

Added to the rig's pose in a fixed order, each scaled by the player's COMFORT settings:

1. **Kicks** (impulses on stiff followers: a shot, a hit, a landing on a boom).
2. **Shake by trauma**: a source adds trauma (0..1, capped), trauma decays linearly, the shake
   is trauma SQUARED (a small knock barely shows, a big one is violent) times a smooth noise per
   axis (incommensurate oscillators or value noise under 8 Hz, never a fresh random offset a
   frame, which is not a rougher shot but a broken one and aliases into a lurch at 30 Hz). A
   shake's angles move the picture more than its offsets; an outside rig takes shakes from the
   world (an explosion, an avalanche) but not from the subject running into things, which the
   subject's own body shows.
3. **Comfort**: `v_motion` (0..1) scales the bob, the roll, the tremor and every shake at once;
   `v_shake` scales the shakes alone; the fov is the player's own. Every motion a player did not
   command can be turned down to nothing, as accessibility guidance asks.

## The world

A rig asks the world three questions, all callbacks the game supplies (no collision system is
assumed):

| Query | Answers | Used by |
| --- | --- | --- |
| `ground(x, z)` | the surface height under a point, m | every boom's clearance and incline, the orbit |
| `clear(from, to)` | the share of the segment that is open before it hits something solid (0..1), and whether a point is inside something | a boom's pull-in, a planted lens's line of sight, a flight's floor |
| `obstacles(x, z, reach, out)` | the point obstacles (position, radius, height span) near a point | a boom's push-off |

A shooter answers `clear` with a trace through its map's hull; Fall Line with its trees, posts
and arches; a game without one leaves it empty.

## Transitions

A change of view is an EDIT, and the three edits say different things:

- **Cut**: the next frame is the new view. Right for a broadcast's cut to a corner camera (the
  approach is the shot), a respawn, a replay's angle; wrong between two views of the same subject
  a few metres apart, where all a cut tells a player is that the picture was replaced. The
  arriving rig starts fresh (its followers snap).
- **Blend**: for `duration` both rigs are framed, and the pose is blended from the old to the
  new on an ease (smootherstep). The eye's blend is held in the SUBJECT's frame (how far ahead,
  to the side and up of it, and where it looks relative to its heading), rebuilt around the
  subject every frame, so at 140 km/h a lens is not left standing in a field while the subject
  drives out of the frame; it lands ON the arriving rig's pose, not near it; a floor under the
  path keeps it out of the ground between a bumper and a boom over a brow, faded in and out.
- **Inertialize**: only the NEW rig is framed. At the switch the offset between the old pose and
  the new (and its velocity) is recorded, and decays to zero on a quintic over `duration` that
  starts with the offset's own velocity and ends at rest, on each axis of the subject's frame
  and each angle on its own. Unlike the animation version, which keeps only the velocity along
  the offset and drops one moving away, every component of the velocity is kept (one moving
  away carries the offset out and back): the `camera-transitions` lab measured the dropped part
  as a kick of up to 10 m/s at the switch. Continuous in position and velocity,
  half the cost of a blend, and it re-bases cleanly when a second change arrives mid-way. The
  default for a change of rung on the same subject.

Every rig in a ladder is kept WARM: its followers keep swinging behind the scenes, so a switch to
it starts from where it would be, not from a stale frame (the cost is a few followers a rig).
Which edit a change gets is the game's (its ladder says, per pair of rungs); `cam_blend` scales
every duration, and 0 makes every change a cut.

## The camera stack

`Camera` holds the ladder's rigs and their states, the active rung, the transition in flight and
the modifiers, all fixed-size:

```cpp
Camera cam = make_camera(ladder);          // the game's rigs, by rung
cam.set_rung(rung, Edit::inertialize);     // or Edit::cut, Edit::blend
cam.event(Moment::landing, 0.6);           // trauma, a kick, a dip
Pose p = cam.update(subject, world, dt);   // once a display frame
to_frame_view(p, frame_view);
```

A director (a broadcast, a replay's film camera, an impact camera) is a game's function that
calls `set_rung` with a planted rig's row and an edit; the stack has no notion of a TV.

### Fall Line's ladder (`games/fall_line/camera`)

Fall Line's run is seen through six rungs, each a row of an engine rig, in the order its camera
key (C) walks them: `tips` and `helmet` (mounted), `chase`, `far` and `high` (booms, the reference
ladder's rows) and `orbit` (the menu's drone, off the key). Per frame, `frame_camera` does the
game's part around `update`:

- **The subject** is the skier: the skis' base under the boots, the figure's frame (the snow's
  normal on the snow, the flight's pitch in the air) rolled by his lean, the packed share as the
  surface (the boom's tremor is harder on the groomer). A landing and a reset are read off two
  frames' states, so a frame that took several steps misses neither.
- **The worn eyes** are set off the figure each frame: the helmet's in front of the head (the tuck
  folds it down), the tips' a hand over the snow ahead of the boots, raised by the skis' sink.
- **The world** answers the ground, the trunks (`obstacles`: a boom is pushed off them) and the
  gates' posts (`clear`: a boom pulls in for them).
- **The hand-overs**: inertialized between two booms, blended in the skier's frame to and from a
  worn lens (0.6 s; 1 s to and from the orbit). While a lens passes through his head its near
  plane is pushed past it, and no lens goes under 0.15 m over the snow or nearer than 0.12 m to
  a trunk's bark (a wiped-out skier is thrown into the tree he met, and a worn lens with him).
- **The woods seen through** (M26g): the frame is handed the point the rung frames on him
  (`framed_point`: his middle, lower when he is down), and the forest's draw keeps only a
  dithered share of every tree whose crown holds the lens or crosses the line to that point
  (`docs/rendering.md` § Seeing through). A view of the mountain hands none.

The `camera-world` lab follows a run on every rung at once and pictures them at the run's
moments and through the densest wood, and measures how much of him each outside lens sees.

### The machines' lenses (`games/fall_line/camera/machines.hpp`)

On the free ride's machines the run is seen through a ladder of the machine's own, four rungs a
machine, walked by the same key:

| Machine | Worn | Chase | Third | Fourth |
| --- | --- | --- | --- | --- |
| snowmobile | `seat`: his eyes on the boards, the bars' roll, the belt's buzz | `chase`: low and close, its bank through a turn | `far` | `high` |
| helicopter | `seat`: his eyes on the skid, looking down past it, rolled with the airframe | `chase`: well back and over the cabin, banked with it in the air | `far` | `down`: the long fall under it |
| paramotor | `pilot`: his eyes in the harness, rolled with the wing | `chase`: behind him in the air, banked with the wing | `wing`: from up by the canopy, looking down on him | `down` |

- **The subjects**: the snowmobile's CoG and its own frame; the helicopter's skid datum and its
  fuselage's heading, pitch and roll; the paramotor's pilot (his skis' base, hung under the wing)
  and the wing's heading and bank. The worn eye is the figure's helmet eye carried into the
  machine's frame every frame. Landings and resets are read as the skier's are.
- **The booms in the air** keep the fall look off (it would be on for the whole flight) except on
  `down`, where it is the point, and bank with the craft (`bank_air`).
- **The hand-over** (`RideCamera`): as he boards a machine or leaves it, the rung follows him
  (worn to worn, chase to chase, the third and fourth to theirs), the arriving camera is snapped
  onto its subject and the picture blends from the leaving camera's live pose to the arriving
  one's over 1 s on a smootherstep, the eye swung round him at a blended reach (two arms on
  either side of him would otherwise cross through him) and his head clipped all the way. A change back before the hand-over is done runs it backwards
  from where it is. Every lens is settled as the skier's are (the head, the snow, the bark).
- The machines themselves are not drawn in the game's frame yet: the pictures show him.

The `camera-machines` lab takes each machine's outing with the bot and pictures every rung at its
moments and every hand-over as a strip.

## Directors

A director decides which lens the picture is seen through and when it cuts. Two kinds are built
(`engine/camera/plant.hpp`, Fall Line's in `games/fall_line/camera/film.hpp`):

- **Planting by a known path** (`plant_beside`). A replay, and a course, know where the subject
  will go, so a lens can be put where it will SEE the moment before it happens. Candidates stand
  round a key point of the path (the lip, the fall) at the spec's distance across the travel and
  along it, on three rings and five turns round it, on the side the spec asks for; each is
  scored by the share of the path it has a clear line to (`sight_share`: the line marched against
  the ground, the trunks and the world's `clear`), and the first best wins. Nothing is drawn from a
  random stream: the same path and world always plant the same lens.
- **The replay's film camera is a pure function** of the plan and the step (`planted_at`,
  `film_pose`). A live planted lens pans on a follower; a replay has the whole path, so its aim is
  the path averaged over a window round the step (the same smoothness, no state) and its zoom
  holds the subject's height in frame at that range. Any frame can be drawn on its own, which a
  video export needs (`docs/replays.md`), and every shot's first frame is a cut.
- **The broadcast's cut rules** (`direct_broadcast`) over a set of trackside lenses. The live lens
  is kept while it sees the subject. Once held `min_hold_s` it hands over to the best lens the
  subject runs TOWARD (nearest first) when the live one recedes past `behind_m` or out of range,
  and at once, held or not, when it has lost sight for `lost_s`. Among lenses near in range it
  keeps to the side of the subject's line the live lens stands on (the 180° rule: a cut across the
  line flips the direction of travel on screen). The line is the caller's (Fall Line passes the
  piste's direction where he is) or the travel eased over `line_halflife_s`: the way he is going,
  not the swing of one turn. A lens looking nearly along the line (him running at it or away) is
  NEUTRAL, on neither side, and a cut to or from one crosses nothing; `crossed` counts the rest.

### Fall Line's lenses

The replay director's shot rules (`games/fall_line/sim/moments.cpp`) name a lens for each kind of
moment, and the film camera says what each name is:

| Lens | Moment | Where it stands |
| --- | --- | --- |
| `side` | a flight | 16 m across the lip, 6 m ahead, 1.4 m up, keyed 0.4 s after the take-off: the flight crosses the frame |
| `front` | a shoulder pass | 30 m down the line, 6 m off it, 1.6 m up: he runs at the lens |
| `aerial` | the finish | 24 m up, 22 m across and a little back: the finish from high and wide |
| `impact` | a wipeout | 8 m across, 7 m past the fall, 1 m up, waiting for it |
| `chase` | a missed gate (and any name it does not know) | 6.5 m behind the smoothed path, 2.2 m up, at least 0.6 m over the snow; the one lens that moves |

The trackside lenses (`trackside_lenses`) stand one every 110 m of the piste, 8 m off its edge on
its right, 6 m up, each planted where it sees its stretch; one that cannot see 60 % of it, or that
a bend turned onto the piste or across it, is left out, so every lens stands on one side of the
line.

The `camera-director` lab races seed 38, cuts it with the director, and plays the cut through the
film camera (a strip a shot, the first shot through every lens) and the race through the
broadcast (the first cuts, before and after), with a timeline of both.

## Settings and cvars

Every number a player may change is a cvar (`engine/console`, `docs/console.md`), bound to the
`CameraSettings` struct the camera reads each frame, so the camera never looks a name up. A game
registers them with its own defaults (`CvarSpec::fallback`) and its WORLD UNIT: a game whose
world is in inches reads `v_rollspeed 200` as 200 of its units a second, converted once by the
binding; every row inside the engine is in metres, seconds and radians.

| Cvar | Unit | What |
| --- | --- | --- |
| `fov` | deg | the first-person lens, horizontal at 4:3 (0: the rig's own) |
| `v_eyeheight` | world units | the eyes over the body, first person (0: the rig's own) |
| `v_bob`, `v_bob_cycle`, `v_bob_up` | share, s, share | the stride's height per unit of speed, its period, the rising share |
| `v_rollangle`, `v_rollspeed` | deg, world units/s | the strafe roll and the sideways speed that reaches it |
| `v_kicktime`, `v_kickpitch`, `v_kickroll` | s, deg, deg | the view punch |
| `v_idlescale` | deg | the idle sway at its most (0 off) |
| `v_ipitch_cycle`, `v_iyaw_cycle`, `v_iroll_cycle`; `v_ipitch_level`, `v_iyaw_level`, `v_iroll_level` | 1/s (per 2π), deg per deg | each axis's speed and size under `v_idlescale` (a classic game's: Shooter's Edge binds them onto `FirstPersonRow`'s idle shares and periods) |
| `v_landdip` | share | the landing dip |
| `cl_camera` | name | the rung (`chase`, `helmet`, `eyes`, …: the game's ladder), registered only when a game asks for it |
| `cam_chase_dist`, `cam_chase_up` | world units | the arm of every boom named `chase` (0: the rig's own) |
| `fov_speed` | share | how much the fov widens with speed on a boom |
| `cam_blend` | share | every transition's length; 0 cuts |
| `v_motion` | 0..1 | comfort: the bob, the roll, the tremor and the shakes at once |
| `v_shake` | 0..1 | the shakes alone |
| `v_body` | 0/1 | the player's own body under the first-person eye, the eye carried on a neck (registered only when a game sets `CameraDefaults::body_rows`) |
| `v_breath` | 0..4 | the breathing head, times `v_motion` (registered only when a game sets `CameraDefaults::breath_rows`) |
| `v_jolt` | 0..2 | what blasts, blows and hard landings do to the view, times `v_motion` (registered only when a game sets `CameraDefaults::jolt_rows`) |
| `v_body_ahead`, `v_body_neck`, `v_body_hide` | world units | the eyes ahead of the body's middle, the neck's base under the eyes, the cut under the eye (0: the game's build) |

They live in `engine/camera/cvars.hpp`. `add_camera_cvars` registers them on a console with a
game's `CameraDefaults` (its world unit, `unit_m`, and its own fallbacks, in the cvars' units) and
binds them to a `CameraCvars`; `apply_camera_cvars`, once a frame, writes them over the ladder
the camera was made from: the settings struct, every first-person row (in metres and radians)
and the boom named `chase`. A length or a lens of 0 leaves the row its own, so a ladder stands as
it was cut until a player turns it. The `landdip` scales the row's own dip. `cl_camera` changes the
rung by the game's edit when it moves, and a name off the ladder is left with `false`.

Fall Line registers them at the engine's defaults (a world in metres) and names its view with its
own `cl_view` (a rung or a still view) instead of `cl_camera`; the window applies them to the
skis' ladder and every machine's before each frame (`apply_ride_cvars`). `ge cvar ls cl_` lists
them. `camera-rigs --motion=0` runs every rig through every scenario at comfort 0 and fails a
horizon that rolls; `camera-shake` holds the shakes still at comfort 0.

## The labs

| Lab | Question | Writes |
| --- | --- | --- |
| `camera-follow` | Does every follower give the same path at every frame rate, and what are its step and ramp responses? | the responses charted at 30–240 Hz and with long frames; the worst gap between rates |
| `camera-rigs` | What does each rig do through each scripted subject (walk, run, strafe, jump, long fall, stairs, crouch, a skid turn, a cliff drop, a teleport)? | eye, angles and fov over time as charts; the subject's path and the eye's from the side and from above; the subject's place in the frame; jerk; ground and obstacle clearance; `gl::find_teleports` on the eye |
| `camera-transitions` | Is every edit continuous where it should be and instant where it should be? | each edit between each pair of rigs while the subject moves fast: the eye's speed and the look's rate across the switch, the overshoot, the floor; filmstrips |
| `camera-shake` | Does a shake have the shape and the size it should, and does comfort take it away? How far do a blast by distance, a blow by side and a landing by speed take the view? | trauma envelopes, the per-axis motion and its frequency content, at comfort 1, 0.5 and 0; the jolt's roll and dip charted and its peaks tabled |
| `camera-world` (Fall Line, GPU) | What does each rung of Fall Line's ladder SHOW at the named moments of a run, and does any lens stand inside a trunk or the snow? | each rung's picture over seed 38 at the start, the hardest carve, the biggest jump, its landing, the closest pass to the trees and a straight run through the densest wood; the camera key's hand-overs as strips; every lens's least height over the snow and least gap to bark over the whole run; in the woods the trees each lens sees through, and on every sheet the share of him each outside lens sees (`--see-through=0`: the trees drawn whole, the before) |
| `camera-machines` (Fall Line, GPU) | What does each rung of the snowmobile's, the helicopter's and the paramotor's ladders show at the moments of an outing, is the picture handed over on and off without a jump, and does any lens stand inside a trunk or the snow? | each machine's four rungs at four moments of the bot's outing on seed 38 (the board, the climb, the air and the hop off; the lift-off, the cruise, the bank and the drop; the launch, the turn, the height and the landing); every hand-over on and off as a strip on the worn rung and the chase; every lens's least height over the snow, least gap to bark and largest step through a hand-over past his own |
| `camera-director` (Fall Line, GPU) | Does the film camera draw the director's cut with him in every frame, each shot one continuous move, is every lens planted where it sees its moment, and does the broadcast cut between trackside lenses by its rules? | the cut of the bot's race on seed 38 played through the film camera, a strip a shot, and the first shot through every lens; the share of each shot's stretch its lens sees, him in frame and in sight, the most the lens turns in a frame, its least height over the snow; the broadcast's lenses, cuts, cuts across his line, least hold and share in sight, its first cuts before and after; a timeline of the film's shots and the broadcast's live lens |
| `camera-breath` | Does the head breathe slowly and barely at rest, heave after a run and calm over a minute? | the effort, the breath rate and the heart through rest, a 30 s run and the recovery; the eye's lift and tip breath by breath |
| `gpu-morph` (`cut`, `own-body`) | Does a level cut leave out all of a figure above it, and does the own body look like a body from the eyes on the neck? | a runner cut at its shoulders seen level; the runner as the own body looked down at from inside its head and from the eyes on the neck |
| `se-view` (Shooter's Edge) | Does the first-person view bob, roll and kick as the classic look does? | the eye and the angles through a scripted run, against the formulas at the classic configs' values |

## Research

What this design takes from published work on game cameras, restated as the decisions above:

- Second-order followers placed by frequency, damping and response, and critically damped
  springs by half-life, for weight that stays stable at any frame rate: Ryan Juckett, *Damped
  Springs*; Daniel Holden's spring writing on theorangeduck.com; Unreal's `FCriticalDamper`.
- Composition by dead zone and soft zone, damping per axis, and the look-ahead's smoothing: Unity
  Cinemachine's composers.
- Cameras as a STACK of rigs evaluated in isolation and blended (camera modes), beside an
  additive persistent stack (modifiers): Unreal's Gameplay Cameras blend stacks.
- Inertialization (only the new pose evaluated; the old offset decays on a quintic):
  David Bollo, *Inertialization: High-Performance Animation Transitions in Gears of War*, GDC 2018;
  Holden's *Dead Blending*.
- Trauma-driven shake (trauma squared, linear decay, smooth noise, angles over offsets): Squirrel
  Eiserloh, *Math for Game Programmers: Juicing Your Cameras With Math*, GDC 2016.
- The common mistakes (a cut between two views of the same subject, uncommanded motion, a lens
  inside a wall, lag on the look): John Nesky, *50 Camera Mistakes*, GDC 2014.
- The sense of speed: a wider field of view raises the speed players perceive, strong motion blur
  lowers it, and a higher camera at speed raises it (Holm, Skovhus and Kraus, 2017, on
  third-person racing cameras).
- Comfort: let a player turn down every motion they did not command, offer a field-of-view
  setting, avoid repetitive bobbing outside play (Xbox Accessibility Guideline 117).
- Collision: pull in at once and let out slowly, cast a fat line (or the near plane) rather than a
  thin ray so a wall is cleared before it fills half the frame.
