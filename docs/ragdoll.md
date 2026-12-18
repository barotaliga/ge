# Ragdolls: limp bodies at death

A creature that dies can fall as a body instead of playing a death animation: it keeps the pose,
place and speed it had, takes the killing blow at the point it landed, and goes limp as if its
brain had just stopped. The engine owns the body (`engine/ragdoll`, `ge::ragdoll`); a game owns
when a body is made, the blow it carries, the world it falls through and how it is drawn.
Row: [M94](goals/M94.md).

## The body

| Piece | What | File |
| --- | --- | --- |
| Shape | joints in a unit box, bones with a share of the mass, each joint's swing and twist limits; `biped`, `quadruped`, `chain`, `lump` built in | `engine/ragdoll/shapes.hpp` |
| Limits | every bone's orientation (rest space to world); a child's turn against its parent split into a swing (an ellipse a quarter, so a knee folds back only and a hip swings far forward, little back) and a twist (a head turns 90 degrees each way at most); held each pass by turning the limb and the rest of the body against each other, without adding energy | `engine/ragdoll/limits.hpp` |
| Fit | the shape laid over the creature's mesh as it stood at death, in its frame (origin, up, forward); each joint drawn toward the mesh points nearest it, so it follows the pose it died in; then each bone fitted as a capsule: every point goes to the bone it lies deepest in (its distance from the axis as a share of the bone's radius), each bone is moved across its axis onto its points' middle and takes their mean distance as its radius, so an arm hanging against a chest lies in the arm and not in the flank; each bone as thick as the mesh round it (its girth in the body); a free end's ball (a foot, a hand, the head) as far as the skin bound there reaches, up to 1.15 times the girth, so a sole's rim never lies through the floor | `engine/ragdoll/shapes.hpp` |
| Body | Verlet points under the game's gravity, run as small steps (8 a step, 2 passes each); every bone four points (two ends shared at the joints, two fins for its turn) put back in its shape at death every pass; a bone's mass a sixth on each end and a third on each fin, so it swings as a solid limb; joint limits by swing and twist (below); tone toward the death pose that runs out over `slack_s`; tissue damped while it touches the world | `engine/ragdoll/body.hpp` |
| Blow | an impulse at a world point: part to the bone it lands on (shared by nearness, so it turns), the rest to the whole body | `strike` |
| World | the game's sweep of a ball from a place to a place, once a step: where it stops and the plane it met; contacts keep a point on its side of the plane, lose its way into it, and rub along it with dry friction (`grip`, times what pressed it in) | `World`, `engine/ragdoll/box_world.hpp` for tests |
| Skin | every mesh vertex bound to the bone it lies deepest in by the fit's capsule radii (blended with the next at a shared joint) in that bone's frame; by distance alone a chest's flanks went to the thin arms beside them and tore into sheets as the arms swung; given the mesh's triangles, each vertex's bones are then smoothed with those of the skin round it, measured ALONG the skin (a fifth of the body's height), up to four bones a vertex, so skin joining two parts the body keeps apart (a gun hand on the hip) stretches over the gap instead of tearing, while a flank near a hanging arm through the air but far from it over the skin keeps its own bone; posed from the body each frame; normals turn with it | `engine/ragdoll/skin.hpp` |

**Why points and distances.** A body of four-point bones joined at shared points needs few angles
and no matrices to step: joints are balls by construction (a point shared), and nothing can blow up
(a rule put right moves points, by mass).

**Joint limits by swing and twist** (M94j; Niclas, 2026-12-10: "encode human anatomy into bipeds
... heads rotate, but not more than 90 degrees each way"). A distance between two bones' far ends
holds one bend angle, the same in every direction, and nothing about a bone's turn about its own
length: a hip swung a leg sideways as far as forward, a head could turn right round, and a joint
derived from a model folded either way. Now every bone carries its ORIENTATION, the turn from its
shape's rest space (the unit box, or a derived rig's first frame) to the world: at death from the
body's frame down the tree with no twist for a built-in shape (a fit from joints cannot see one),
from each part's own turn for a derived rig; after it, the bone's turn since death that shape
matching finds anyway. The child's turn against its parent splits into a swing (where its rest
direction points now, as a vector across the joint's centre) held inside an ellipse a quarter
(forward, back, out and in are four half-axes, so a one-way hinge is a few degrees on one side),
and a twist about its own length held in a range. Each limit is read from the middle of its range
(the centre moved to halfway between the stops, the ellipse made symmetric), so the twist is never
read near half a turn from where the joint stands: read from the rest direction, a folded knee's
twist jumped with every small move and the stops jerked the leg. Where a joint is past its bounds,
it goes to the nearest point of its ellipse (pulling the whole swing toward the centre straightened
a knee that had only drifted sideways) and into its twist range: the limb below the joint and the
rest of the body turn against each other about their own centres of mass, shared by inertia, and
slide back together at the joint, so no momentum or spin is made; only the step's own swing past the
stop leaves the motion, the rest of the correction moves where the points were too, so a stop never
pumps energy in. A joint whose child bone lies on the world is the world's to hold, and one whose
parent lies on it turns the limb alone about the joint: limits fighting the floor's contacts pass
after pass made a lying body bounce, crawl and sink. Bounds are widened at death to take in the
pose it died in.
The biped's: neck 60 nod, 40 sideways, 90 turn; thigh 110 forward, 30 back, 50 out, 25 in, 40
twist; knee 145 back, 3 forward, 10 twist; arm 160 forward, 50 back, 130 out, 30 in, 80 twist;
elbow 145 forward, 3 back, 80 twist. The quadruped's legs fold both ways (a hock back, a stifle
forward), less far sideways. Feet and hands are not bones of their own: on a classic model of a
few hundred vertices they are a handful each, and the ball at a free end stands for them.

**Why small steps and shape matching (no wobble).** Distance links solved a dozen times in one
step cannot hold a bone rigid: the body was jelly, its bones stretched up to 9% on a hard landing
and rang for over a second. Two changes hold them. Small steps: a step is cut into 8, each with 2
passes over the rules, which holds stiff rules far better than 16 passes over one step for the same
work (the world is still swept once a step and its planes held through the small ones). Shape
matching: every pass puts each bone's four points at the rigid placement of its shape at death that
is nearest where they are (the centre by mass; the turn by rotating last pass's turn until its axes
line up with the points' spread, a few small rotations, so it costs a handful of multiplies and one
sine and cosine from the engine's own libm). A bone is then exact after every pass, whatever the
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
  root's bones run from its middle, held rigid to each other. Mass by volume.
- **Limits from the animation.** Each joint's swing and twist are what the animations reach, frame
  by frame from the parts' own turns: the swing measured from straight where the child lies
  within 60 degrees of its parent's line at rest (a limb), from its rest otherwise; its main
  direction the bend; each quarter's half-axes the least that hold every frame, widened 15
  degrees, except a side the joint never folds to (under 5 degrees while the other reaches 30 or
  more: a hinge's stop) which gets 3. So a derived knee folds one way, and a leg hanging off a
  ledge face down stays out straight.
- **At death** `fit_rig` places each part rigidly from its first-frame vertices onto the pose it
  died in, and `bind_rig` binds each vertex to its part's bone, blended along the skin within
  `kRigSmooth` (0.22) of the height.
- **Not split.** A model whose frames move it as one piece (a fish's sway, a breathing blob) gives
  no rig; the game keeps a generic shape.

Measured on the lab's walking figure with a gun in the hand on its hip (three death poses), the
skin's worst edge stretched 1.50-1.64 times against the generic biped's 1.72-1.87. Unblended, the
derived skin stretched 5-6 times: the body still lets a limb turn about its own length and bend
past what the animation does, so the bands of skin across the joints shear. Swing and twist limits
per joint (anatomy for figures, the animation's reach for the rest) are the next step (M94j).

## For a game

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
mesh's own triangles), a sweep of the blend along the skin over three death poses, and the figure
laid over a ledge's brink face up and face down (the knee's bend, how far the thigh and the shin
hang). It fails if
the figure does not split into its ten limbs, the blob splits, or an edge of the derived skin
stretches past 1.8 times. (It once failed if the derived skin stretched more than the generic; with
both bodies holding their joints in ranges, the two worst edges are within a tenth of each other,
and which is lower turns on a few degrees of widening.)
