# Ragdolls: bodies that die

A creature that dies falls as a body instead of playing a death animation. It keeps the pose, the
place and the speed it had, takes the killing blow where it landed, and dies as a body does: its
muscles let go one group after another, it folds, topples, drops or is thrown, lands
and lies still. Hit hard enough it comes apart at its joints, and every piece goes on as what it was: a
leg keeps its knee. The engine owns the body (`engine/ragdoll`, `ge::ragdoll`); a game owns when one
is made, the blow, the world it falls through and how it is drawn.

There are two bodies in the tree. THE CORPSE (M139, this page's first half) is the one to build on.
The older LIMP BODY of points and distances (M94, § The limp body) stays until the games have moved
to the corpse; `derive.hpp` stays with the corpse (it drafts marks for players nobody marked).

## The corpse

| Piece | What | File |
| --- | --- | --- |
| Skeleton | named parts, each a bone from one point to another in one pose of the mesh, hung on its parent; what kind of joint, what it is made of (flesh, bone, machine, gear) | `engine/ragdoll/skeleton.hpp` |
| Marks | the skeleton as a small text file, one line a part (§ Marks) | `engine/ragdoll/marks.hpp` |
| Draft | marks worked out for a human model that has none | `engine/ragdoll/draft.hpp` |
| Physique | each part as a solid: size, weight, inertia, joint and range, muscle, strength, the balls it touches the world with; measured off the mesh once a model | `engine/ragdoll/physique.hpp` |
| Hide | which part each vertex belongs to and how it bends at the joints; the parts' places in any pose of the mesh; the mesh carried by a corpse | `engine/ragdoll/hide.hpp` |
| Corpse | a physique in a pose, with speeds: struck, stepped, torn, resting; events for sounds and blood | `engine/ragdoll/corpse.hpp` |
| Nerves | how it dies: the manner, how hard and how long every muscle still holds | `engine/ragdoll/nerves.hpp` |
| Carving | the mesh cut at its joints with what is inside it | `engine/ragdoll/carve.hpp` |
| Crowd | whose place a new corpse takes when all are taken, and each one's share of the steps | `engine/ragdoll/crowd.hpp` |

**Solids, not points.** A part is a rigid solid with its own centre, turn, speed and spin, weighed
by its volume (metal more). A joint holds two solids together at a point and turns within a range on
three axes (bend, sideways, twist), each measured as an angle, so a knee bends one way, an elbow the
other, and neither turns sideways. A step is cut into 8 small ones; in each the solids move
freely, then every joint, range, limb-against-limb touch and floor is put right once, and the speeds
are what the solids then did. A joint is as stiff as the small steps are small: there are no springs,
so nothing rings.

**A body only ever loses energy.** After the blow nothing in it makes any: its speed and its height
together (`energy`) may only fall. What puts a joint or a floor right moves a solid, and moving it is
speed out of nothing, so each small step ends with an account for every piece (`speeds_after`): what it
has over what it began with is taken back, first from the parts that gained it, then from all. Taken
from all alike, a foot shaking under a man would brake his trunk and he would sink as if in syrup. A
piece in the air is judged about its own centre and keeps its momentum to the last bit, so its limbs
calm down and its flight does not. A test holds this over many deaths, and the lab fails on it. The one
push from outside is the tip a squatting body gets (below).

**Limbs are not springs.** A slack joint soaks up its own turn (`kDrag`), more where something presses
on it and most in a body whose trunk is on the ground, and holds a fifth or less of what the
weight hanging on it could turn it by (`kDry`): a leg that lands stays where it landed, and no arm is held up in the air.

**A joint has a speed.** Flesh resists a turn, and past 20 rad/s much harder (`kWhips`), so a blast
does not send a hand round like a whip's end.

**Joints under weight.** A range is pushed back at no more than `kLeanBack` (100 rad/s), so a
body's weight can lean on a locked knee for a moment, and each piece that bears weight gets a second
pass over its ranges and joints, so a lying body's ankle is where an ankle can be, and every joint of a body
that lies is closed after the floor has had its say. At rest no joint
is 15 degrees past its range (the `ragdoll-falls` lab fails if one is).

**Landing and lying.** Up to four balls a part meet the world, by the game's own sweep, once a step;
friction is dry, and a part also rolls with a little of it (flesh is not round). A body that lies and
is slow takes half the small steps. A piece still for 0.35 s sleeps and costs nothing until something
wakes it. A limb that nothing holds up is waited for until it is down.

**Nobody dies squatting or kneeling.** Folded legs under a trunk are a stable stool to a solver and to
no dead man. A body that sits or kneels on its own legs, slow and upright, holds nothing in its joints
and has no grip under its feet, so they slide out, and is tipped over them the narrow way, harder the
longer it takes (`topples` in `corpse_step.cpp`). A beast that stands on folded legs is tipped for a
second at most, since it may well lie on them. Only what bears the trunk's own piece counts, his seat
before his feet: a man lying on stairs, or one with a leg torn off and lying a floor below, does not
squat.

**Nor does one arch** on his head and his heels: for 0.6 s after he lands, what he landed on slides
(`kArched`) until his trunk is down. After that he lies on whatever bears him and grips it as a body
on its back does, so a beast that never puts its trunk down does not slip on for ever, nor does one
who lands at speed.

## How it dies

What people do who faint or are knocked out was the model: half go slack at once and half go stiff
first, most fall backward, and they are down in about a second.
The blow decides (`begin_dying`), and the corpse's own seed the rest:

| Manner | What | When |
| --- | --- | --- |
| `drop` | every muscle off within a tenth of a second, down where it stood | the head |
| `topple` | stiff all through, over like a plank, slack as it lands | lightning; the head, at times |
| `fold` | the waist and hips first, then the knees | the belly, the chest |
| `buckle` | one leg gone, down over it | a leg |
| `reel` | driven back over legs that still hold | the chest, hard |
| `thrown` | tumbling, nearly slack | a blast |
| `sag` | strength running out slowly | no blow |

**A muscle holds, it never pulls.** It is a brake on its joint: up to its strength (a share of the
body's weight times its height) the joint does not turn, over it the joint turns against that drag. A
manner is only which joints give first and how long the rest hold, the left and the right not together;
the weight does everything else. So nothing twitches, jerks or springs back. Once the head or the
trunk has landed, whatever still holds lets go within 0.2 s.

A creature that does not stand like a man (`stands no` in its marks) keels over or sinks from the
pose it died in.

## Coming apart

- **When.** A blow wears the joints near it by its push and its `harm`; past a joint's strength it
  tears. `burst` is for a game whose rules say the creature is gibbed: `force` 1 takes a limb or two,
  5 leaves a few pieces joined, 8 nearly none. A joint may keep a strip of skin and hang (`hang`).
- **Still one corpse.** A torn joint is a joint no longer held. Both sides keep their other
  joints and their skin, and rest by themselves; a body in nine pieces costs what it
  did whole and takes no more room.
- **What is inside.** `carve` splits the mesh once a model along a ragged line where each joint
  crosses it, and closes both sides with a stump: skin, fat, muscle, and the bone, snapped off on
  one side and out of its socket on the other; a trunk shows its insides, a machine its works. All of
  it uses one small texture (`flesh_texture`), so a game draws every stump in one call. Nothing is
  made until a joint tears.
- **Gear.** A gun is a part of its own (`tissue gear`): it falls from the hand when the grip goes
  (event `let_go`), never bleeds and shows no stump.

## Many at once

A game keeps a fixed number of corpses. `room_for` always answers with a place for a new one: a free
one, else the one least missed (out of sight before in sight, still before moving, far before near,
old before new), so NO DEATH IS EVER WITHOUT A BODY. `share_steps` gives each moving body its small
steps within a budget: 8 near the eye, 4 and then 2 farther off; over the budget the least missed get
coarser first, and only a body nobody sees may wait. At 2 small steps a body falls and rests as
well (`tests/ragdoll_crowd_test.cpp`); its joints give a little more.

Measured on one container core at -O2, 120 steps a second: a man of 16 parts 17 to 33 us a step
while it falls, near nothing once it lies; carrying the skin 8 to 12 us a frame; `make_hide` a few
ms and `carve` under 1 ms, once a model.

## Marks

```
ragdoll-marks 1
name soldier
pose stand1                   # the frame of the mesh the points are in
height 49.4                   # the mesh's height there, in the points' units
forward 1 0 0                 # y is up
#    name     parent  kind      side tissue  from          to
part pelvis   -       pelvis    -    flesh   0 1 0         0 5 0
part thigh.l  pelvis  thigh     l    flesh   1 1 -4        2 -11 -5
part gun      hand.r  gear      -    gear    8 6 2         20 6 0
```

A part's first point is its joint. Its kind gives its range, its muscles and its strength; a line may
say its own (`flex`, `side`, `twist` in degrees, `strong`, `thick`). `piece X Y Z` gives a part the
loose piece of the mesh there. The points say where the bones are; WHOSE each vertex is comes from
the creature's own frames (the part whose motion explains the vertex's), so twenty lines mark a
creature and a remade model in the same pose takes the same file. `read_marks` answers a fault with
its line and what to do. A model built like a human needs no file: `draft_human` finds the legs, the
trunk, the head and the arms in how its frames move, in 0.1 to 0.4 s, once a model, off the frame.

## For a game

1. Once a model, off the frame: `read_marks` (or `draft_human`), `make_hide` over the model's
   frames (y up; the marks may be in any units), `carve`.
2. At a death: `place_parts` for the pose drawn now and the one a moment before, `make_corpse` with
   the creature's velocity, `tie_skin` with the pose drawn now, then `strike` with the killing blow,
   or `burst` when the rules gib it. A place for it comes from `room_for`.
3. Each fixed step: `step_corpse` with the game's world as the sweep, `CorpseSettings::substeps`
   from `share_steps`. Read `events`: `tore` and `opened` bleed, `landed` thuds, `let_go` clatters.
4. Each frame: `carry_skin`. Once a joint has torn: `lay_bare` once, `raw_index` after each tear
   and `carry_raw` each frame, drawing the stumps with `flesh_texture`.
5. A later blow is another `strike`. The classic look keeps the original deaths: a game's ragdoll
   setting is off at `r_quality 0`.

Speeds are in the game's units; a blow's push is the speed it gives a body of mass 1.

**Determinism.** Fixed arrays, a fixed step, the engine's own libm, and the corpse's own seed: the
same death twice is the same to the bit (`tests/golden/ragdoll_corpse.txt`).

**The lab.** `ragdoll-falls` (engine): the made-up human of `mannequin.hpp` through seven deaths at
eight moments, a leg torn off, an arm hanging, bursts of three forces, and every joint at both ends
of its range; tables of when each death is quiet, where it lies and what a step costs. It fails when a
body does not rest within 6 s, lies in the floor, ends with its chest up or a joint past its range.
`--film=1` adds each death as a moving picture.

## The limp body

The older body (row [M94](goals/M94.md)), still the one the games fall with.


| Piece | What | File |
| --- | --- | --- |
| Shape | joints in a unit box, bones with a share of the mass, the angle range at each joint; `biped`, `quadruped`, `chain`, `lump` built in | `engine/ragdoll/shapes.hpp` |
| Fit | the shape laid over the creature's mesh as it stood at death, in its frame (origin, up, forward); each joint drawn toward the mesh points nearest it, so it follows the pose it died in; then each bone fitted as a capsule: every point goes to the bone it lies deepest in (its distance from the axis as a share of the bone's radius), each bone is moved across its axis onto its points' middle and takes their mean distance as its radius, so an arm hanging against a chest lies in the arm and not in the flank; each bone as thick as the mesh round it (its girth in the body); a free end's ball (a foot, a hand, the head) as far as the skin bound there reaches, up to 1.15 times the girth, so a sole's rim never lies through the floor; where a bone's skin still bulges past the hull of its two end balls by more than 2% of the body's height (a chest wider than its girth, a fist round a gun), up to three SKIN BALLS (`add_probes`, `Fit::probe`), the farthest bulge first, each half as wide as the bulge is far from the axis and touching the skin there from inside, so the body lies on its skin, not in it (derived rigs) | `engine/ragdoll/shapes.hpp` |
| Body | Verlet points under the game's gravity, run as small steps (8 a step, 2 passes each); every bone four points (two ends shared at the joints, two fins for its turn) and its skin balls (a quarter of its mass between them, taken from the fins, met by the world like any point) put back in its shape at death every pass; a bone's mass a sixth on each end and a third on each fin, so it swings as a solid limb; joint ranges and hinges as distance ranges between far ends; tone toward the death pose that runs out over `slack_s`; tissue damped while it touches the world | `engine/ragdoll/body.hpp` |
| Blow | an impulse at a world point: part to the bone it lands on (shared by nearness, so it turns), the rest to the whole body | `strike` |
| World | the game's sweep of a ball from a place to a place, once a step: where it stops and the plane it met; contacts keep a point on its side of the plane, lose its way into it, and rub along it with dry friction (`grip`, times what pressed it in) | `World`, `engine/ragdoll/box_world.hpp` for tests |
| Skin | every mesh vertex bound to the bone it lies deepest in by the fit's capsule radii (blended with the next at a shared joint) in that bone's frame; by distance alone a chest's flanks went to the thin arms beside them and tore into sheets as the arms swung; given the mesh's triangles, each vertex's bones are then smoothed with those of the skin round it, measured ALONG the skin (a fifth of the body's height), up to four bones a vertex, so skin joining two parts the body keeps apart (a gun hand on the hip) stretches over the gap instead of tearing, while a flank near a hanging arm through the air but far from it over the skin keeps its own bone; posed from the body each frame; normals turn with it | `engine/ragdoll/skin.hpp` |

**Why points and distances.** A body of four-point bones joined at shared points needs few angles
and no matrices to step: joints are balls by construction (a point shared), joint limits are
distances between far ends (exact for the bend angle, one link each), and nothing can blow up (a
rule put right moves points, by mass). Twist is held by tone and the hinges, and the head's by a
limit of its own: a biped's or a quadruped's head turns no more than 90 degrees each way about its
neck from its death pose (`LimitDef::twist_deg`). The turn is read from the two bones' turns since
death (shape matching finds them each pass); past the limit the head bone is turned back whole
about its own line and its points put back in its shape, so it stops at the limit without
stretching. A bend limit is a cone: a child bent off its parent's line may swing all round it at
that angle. A joint with a lean (`LimitDef::lean_deg`) also keeps the child's far end within the
distance from the parent's side fin that leaning that many degrees either way would give, so a
trunk that died bent forward cannot swing round to the side or the back. The human skeleton's
waist leans 7 degrees: the Quake player's first frame runs bent 53 degrees at the waist, and its
chest swung 120 degrees round its hips (worst stretch 2.37x to 2.06x; the ogre 1.75x to 1.63x).

**Why small steps and shape matching (no wobble).** Distance links solved a dozen times in one
step cannot hold a bone rigid: the body was jelly, its bones stretched up to 9% on a hard landing
and rang for over a second. Two changes hold them. Small steps: a step is cut into 8, each with 2
passes over the rules, which holds stiff rules far better than 16 passes over one step for the same
work (the world is still swept once a step and its planes held through the small ones). Shape
matching: every pass puts each bone's four points at the rigid placement of its shape at death that
is nearest where they are (the centre by mass; the turn by rotating last pass's turn until its axes
line up with the points' spread, a few small rotations, each a quaternion by its half tangent,
so it costs a handful of multiplies, two divisions and a square root). A bone is then exact after every pass, whatever the
passes.

**Why the mass sits where it does (real inertia).** A quarter of a bone's mass on each of its four
points gave it a swing about its middle of m L^2/8, half again a solid limb's, and a twist a third
of one's: limbs swung sluggishly and spun about their length. A sixth on each end and a third on
each fin gives exactly a solid rod's swing, m L^2/12, and twice the twist.

**Why tissue damping on contact.** A dead body is mostly water in muscle and fat; when it lands,
that soaks up the blow, so it neither rings nor bounces. While any point touches the world, the
motion of the parts against each other (each point's way less the way it would have if the body
moved as one rigid body, along with its centre and turning about it at the rate its spin and its
spread give: one 3x3 solve) dies by `tissue_per_s` (12) a second. In the air nothing is damped, so a
thrown body's limbs still swing. Unlike joint drives it needs no angles.

**Why dry friction, as a change of way.** Without the jelly's losses a landing body slid far; dry
friction (`grip` 0.8 times what pressed a point in: its weight and its fall) stops it as a body on a
floor stops. It changes a point's way, not its place: moving the points themselves let the solver's
small shakes walk a lying body across the floor.

**Made inside a surface.** A game's figure often dies with its feet at floor height, so the balls
of its feet start a radius deep in the floor. Put out at once, that push would be speed and throw the
body; a point that starts a step inside is put out at no more than `push_out_speed` (a quarter of the
body's height a second) and the second sweep leaves it to its plane.

**Sleep.** The body sleeps once its mean speed by mass (its kinetic energy) has stayed under
`sleep_speed` for `sleep_s`, with a point's speed taken as how far it really went in a step; a limb
easing down at a fraction of that does not keep the body awake.

**Why tone that runs out.** A body whose brain stops does not drop like a sack at once: the
muscles let go over a fraction of a second, knees and neck first because they carry the most
load. `Settings::tone` holds every joint toward the death pose with a stiffness that falls to
nothing over `Settings::slack_s`.

**Units.** None of the engine's own: positions, gravity and speeds are the game's. The blow is an
impulse on a body of mass 1, so a game's knockback speed is the impulse.

**Determinism.** Fixed arrays (no allocation after `make_body`), a fixed step, no random draw, only
arithmetic, square roots and the engine's own sine and cosine:
a body is a pure function of its death and the blows it takes. Clients that see the same death
see the same fall. `tests/golden/ragdoll_body.txt` holds a set of deaths bit for bit.

## Bones from the model's own animation

A vertex-animated model has no skeleton, but its frames show which vertices move together.
`derive_rig` (`engine/ragdoll/derive.hpp`) reads a model's frames once and gives a rig the same
`Body` takes:

- **Parts.** Vertices at one place in every frame (a seam's copies) are welded. Neighbours along
  the mesh's edges are merged, the cheapest first; a merge costs how much worse one rigid motion
  fits the two together than each its own (each cluster keeps its sums, so a merge's fit is a
  sum and a 4x4 eigenproblem a frame: Horn's quaternion). Merging stops when the mismatch would
  pass `Derive::rigid_share` (1.2%) of the model's size; parts under `Derive::least_part` (2%) of
  the vertices join their cheapest neighbour.
- **Joints.** For every two parts, the point both carry alike over the frames (least squares),
  drawn toward the skin between them where a hinge leaves it free along its axis. The tree is the
  cheapest set of joints joining every part (Kruskal; pairs the mesh does not join cost three
  times more, so a hand resting on a hip is jointed at the wrist), rooted at the steadiest of the
  big parts.
- **Bones and ranges.** A part runs from its joint to each child's joint, or to its tip; the
  root's bones run from its middle, held rigid to each other. Each joint's range is what the
  animations bend it through, widened 15 degrees. Mass by volume.
- **One-way knees and elbows.** A limb's joint the animation bends at least 30 degrees, always to
  the same side of the parent's line (each frame's child end carried back into the parent's rest
  place by the parent's motion; bends under 5 degrees not counted), is a hinge that folds only to
  that side (`LimitDef::fold`): a walk's knees fold back, its elbows forward. Joints on a root of
  several limbs (hips, shoulders) stay balls. At death `fit_rig` turns the parent's front fin
  away from the fold side (`Fit::front`), and each pass the body keeps the child's far end on the
  fold side of the parent's line (3 degrees of slack), moving the child's end and fins across and
  the joint back by momentum. A body that died folded against that side (a pose the frames the
  derivation read never showed) keeps the joint free: held, the limb was thrown across at once
  and Quake II's gunner's skin tore from 1.5 to 3.1 times. Over a ledge's brink the derived figure's knee now bends 36 degrees
  lying face up with the shin hanging, and stays within 7 degrees of straight face down; a
  generic shape's hinges are unchanged.
- **Ties.** Two parts the mesh joins but the tree does not (an ogre's forearm resting on its
  trunk, a hand on a hip) can each stay inside their joints' ranges while the joints between
  them, together, pull the skin across apart. For each such pair `derive_rig` keeps a tie
  (`Rig::ties`, at most `kMaxTies`, 10, the pairs with the longest skin across first): the longest edge across and the range of its length over the
  frames, widened 10%. `fit_rig` places its ends on the two bones (`Fit::tie`) and each pass the
  body keeps them within the range, moving both bones as rigid bodies. Ties between parts the
  tree joins were tried and dropped: the joint's range already holds them.
- **At death** `fit_rig` places each part rigidly from its first-frame vertices onto the pose it
  died in, and `bind_rig` binds each vertex to its part's bone, blended along the skin within
  `kRigSmooth` (0.22) of the height.
- **Not split.** A model whose frames move it as one piece (a fish's sway, a breathing blob) gives
  no rig; the game keeps a generic shape.
- **In Shooter's Edge** (`games/shooters_edge/client/ragdoll_rigs.hpp`): every figure of the
  falling table (Quake's and Quake II's models) has its rig worked out from its first skin's
  morph model when the model is first read, on a thread of its own (70-150 ms a Quake figure at
  -O2, too long for a map's load), kept across maps by the model's file. A figure that dies before
  its rig is ready, or drawn at another size than its file's, falls as the table's shape. Quake
  III Arena's three-part figures keep the generic biped (their legs and torso animate apart).

Measured on the lab's walking figure with a gun in the hand on its hip (three death poses), the
skin's worst edge stretched 1.50-1.73 times against the generic biped's 1.72-1.87. Unblended, the
derived skin stretched 5-6 times: the body still lets a limb turn about its own length, so the
bands of skin across the joints shear. Full swing cones and twist ranges at every joint were
tried (M94j) and dropped: held against the floor's contacts they fought it, the bodies bounced and
the skins tore 2-4 times worse, so only the hinges' fold side and the head's turn are limited.

## A human skeleton laid over the model

A tree derived from the frames alone follows how the mesh moves, not how a body is built: rooted at
a shin or a hip's side, its trunk a star of bones from the middle, its joints in the middle of the
flesh. For a biped `derive_rig` first tries `anatomical_rig` (`engine/ragdoll/anatomy.hpp`,
`Derive::anatomy`), a skeleton built from human anatomy laid over the model's first frame:

- **The template** (`anatomy_shape`): a pelvis, a lumbar and a thoracic spine, a neck and a skull,
  hips and collarbones, thighs, shins, upper arms and forearms; 17 joints, 16 bones in 11 parts
  rooted at the pelvis, each bone's mass a body's share. Bones sit where they do in a body, not in
  the middle of the flesh: the pelvis a third of the trunk's depth from the back, the lumbar and
  thoracic spine a quarter, the neck's pivot behind its middle. Ranges are a body's (a spine that
  bends forward a little, a neck that turns a quarter each way, knees and elbows one way), widened
  to every angle the frames reach.
- **Landmarks** on the skin, in the model's frame (up `y`, facing `Animation::forward`, which the
  game gives): the feet (the farthest reaches along the skin, low on each side), the crotch (where
  the paths up from them meet), each hip a little above it over the middle of its thigh's
  cross-section (the thigh: the skin reached from the foot over the mesh's own edges, never a
  bridge to another piece, below the crotch), the knees where each leg is halfway down; the
  shoulders at the trunk's edge below the crown, each hand the farthest straight reach from its
  shoulder over that side's skin, elbows and wrists along the way; hips and shoulders level and
  mirrored; the spine's joints at their depth in the trunk's cross-section.
- **The frames refine it**: each vertex goes to the part whose rigid motion carries it best among
  those near it (a gun with the hands that hold it; skin above the hips never to a leg), and each
  joint moves toward the point its two parts turn about, at most 6% of the height off its landmark
  (the spine's 4%): pinned to the landmarks the ogre's skin stretched up to 3.1 times, left free the
  joints wandered off the anatomy (legs crossed). Each joint also holds part of the way to its
  landmark (`kHold`: the waist, chest and neck 35%, the hips and shoulders 25%), so the skeleton
  pulls hardest where a vertex animation's trunk folds where no spine bends. The hips and
  shoulders keep at least half the skeleton's width.
- **A straight spine, square shoulders**: seen from in front, the waist and the chest are moved
  across onto the line from the pelvis to the neck, and both shoulders across until they sit
  square on the top of it. A skeleton's spine curves only fore and aft (that stays, as the frames
  put it), the line may lean and the shoulders may tilt. Straightening it fore and aft as well
  cost 5 to 15% more stretch (the fiend's 1.94x to 2.26x); seen from in front it costs nothing.
- **A stride**: a foot is looked for up to half the height ahead of or behind the body's middle,
  so a model whose first frame runs (the Quake player) is laid out too.
- **Pieces of their own**: a head, an arm or a gun may be a piece of the mesh with no edge to the
  trunk (the Quake II soldier's are). The core is looked for on the biggest piece (the soldier's
  left arm hangs in front of its belly), a head of its own piece gives no arm its hand (the
  soldier's head leans onto its left shoulder, and the left hand was laid on the crown), and an
  arm of its own piece (at least 12% of the nodes, reaching up to the shoulders, 30% of the height
  tall) is the arm on its side: shoulder, elbow and hand along it. The soldier's worst stretch
  2.63x to 1.96x over sixteen blows; no other model moved.
- **Seams only where the tree joins**: skin left joining two parts the skeleton does not join (a
  shin straight to the pelvis, the head to the pelvis down an ogre's hunched front) tears at two
  joints at once, so each vertex on such a seam moves to the neighbouring part that leaves it the
  fewest; the head takes no skin more than 5% of the height below the neck (a head sunk between
  broad shoulders took the shoulders' tops). Eight blows each: the ogre's worst stretch 2.50x mean,
  4.36x max before, 1.87x and 2.04x after; the soldier's 1.81x and 2.04x, then 1.57x and 1.70x.
- **Its skin**: each rigid part's skin goes to the part's first bone (bound to a held collarbone
  or skull it went wherever that bone spun about its own length), and the blend along the skin
  weighs each place by the skin round it, not by its vertices (a fine head outweighed the coarse
  chest under it). Sixteen blows each, worst stretch: ogre 2.02x to 1.72x, Quake II gunner 2.00x
  to 1.85x (the tree's 1.66x), soldier 1.61x to 1.66x.
- **Not fitted**: a model with no two feet or hands, a part left without vertices, or whose facing
  the game does not give, keeps the tree (`Rig::anatomical` false). A facing worked out from the
  mesh's mirror symmetry was 15 to 75 degrees off on game models, so it is not guessed.

**A figure built with bones** needs no such search: the template is laid on its own joints. A game
that knows the skeleton fills the `Rig` itself (Shooter's Edge's player figures,
`games/shooters_edge/client/own_rig.hpp`): the joints as its rest pose has them, a vertex the limb it
weighs most to, a joint's range what the figure's frames reach and 15 degrees more, and what it
holds bound stiffly to the limb it touches at death.

On the game models' death dumps (4 blows each, against the tree): Quake's soldier 1.6-2.0x worst
stretch (2.1-2.2x), its skin at most 0.1 cm under the floor (0.4-1.3 cm); the ogre 2.1-2.5x (1.8-2.0x); Quake
II's gunner 1.7-1.9x (1.5-1.8x). The bodies settle in 2.5-6 s against 2-3 s (the games' own settle
pass stops them a second after landing).

## The limp body in a game

1. When a creature dies (and the game's setting for ragdolls is on), take its mesh as drawn that
   frame, its frame (origin, up, forward), its velocity, and the killing blow's point and
   impulse.
2. `fit_shape` with the creature's shape (a game's table names one per model), `make_body`,
   `strike`, `bind_skin`. Or, with a rig derived from the model's frames once per model
   (`derive_rig`, kept beside the model): `fit_rig`, `make_body(rig.shape, ...)`, `strike`,
   `bind_rig`.
3. Step the body at its fixed step with the game's world as the sweep, and draw the mesh from
   `pose_skin` until the game takes the body away.

The classic look keeps the original death animations: a game's ragdoll setting is off at
`r_quality 0`. With it on, `v_ragdoll_start` (a share of the death animation, a third by default)
plays the start of the death as the game drew it, the stagger and the first of the fall, and the
body goes limp from that pose.

## The head and the spin

`engine/ragdoll/head.hpp` gives a game what a death camera rides: `head_bone` (the bone ending at
the joint called "head" or "nose"; a derived rig, whose joints have no such names, the free end
highest along the world's up), `head_pose` (an eye on that bone's axis, 0.8 of the way out, and the
bone's turn since death) and `spin_of` (the body's spin about its centre of mass: its angular
momentum over its inertia tensor). A blow lands on the bone nearest its point, so a blast at the
head or the feet turns the body as well as throwing it; one at the centre of mass turns it less (it still lands on one bone)
(`tests/ragdoll_body_test.cpp`). The camera half is `engine/camera/head_view.hpp`
(`docs/camera.md` § The death camera).

## Labs

`ragdoll` (engine): a biped's deaths under no blow, a shot in the back, a shot in the chest, a
blast from below, a shot toward a step, a body made with its feet in the floor, a shot off a
ledge's brink and a fall across one (what lies past the brink must hang, its lowest point 15 units
or more under the ledge's top), drawn as side-view onion skins with when each came to
rest, when it went quiet (its energy under 0.5 units^2/s^2 for good), how many times its energy
rose again after 0.6 s (wobble), how far it went, how deep any point sank, the worst stretch of a
bone and its stretch at rest; and a chart of every death's energy over time. Beside each death a
skinned figure (a torso as wide as a chest, the arms against its flanks, each hand joined to the
hip by a strip of skin, its triangles given to the bind) is fitted, bound and posed
the same way: the worst stretch of any mesh edge over the death and at the end, and a sheet of the
skins at rest from the side and from above, edges stretched past 25% in red.

`ragdoll-derived` (engine): four made-up vertex-animated models (a hinge, a limb of three, a
walking figure with a gun in its hand on its hip, a breathing blob) split into parts, drawn with
each part its colour and the derived joints and bones; the figure's death mid-stride with the
derived rig against the generic biped (the skins at rest, the worst edge stretch over time on the
mesh's own triangles), a sweep of the blend along the skin over three death poses, and the
figure laid over a ledge's brink face up and face down (the knee's fold, the thigh's and the shin's
drop); last, the human skeleton laid over the figure from the front and the side, how far its
spine sits from the trunk's back, and the worst stretch of a body of it. It fails if
the figure does not split into its ten limbs, the blob splits, the derived skin stretches more
than the generic, the human skeleton does not fit, or its spine sits past 0.45 of the trunk's
depth.
