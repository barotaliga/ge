# Ragdolls: bodies that die

A creature that dies falls as a body instead of playing a death animation. It keeps the pose, the
place and the speed it had, takes the killing blow where it landed, and dies as a body does: its
muscles let go one group after another, it folds, topples, drops or is thrown, lands
and lies still. Hit hard enough it comes apart at its joints, and every piece goes on as what it was: a
leg keeps its knee. The engine owns the body (`engine/ragdoll`, `ge::ragdoll`); a game owns when one
is made, the blow, the world it falls through and how it is drawn.

## The corpse

| Piece | What | File |
| --- | --- | --- |
| Skeleton | named parts, each a bone from one point to another in one pose of the mesh, hung on its parent; what kind of joint, what it is made of (flesh, bone, machine, gear) | `engine/ragdoll/skeleton.hpp` |
| Marks | the skeleton as a small text file, one line a part (§ Marks) | `engine/ragdoll/marks.hpp` |
| Draft | marks worked out for a human model that has none, out of the rigid parts its frames move in (`part_tree.hpp`) | `engine/ragdoll/draft.hpp` |
| Physique | each part as a solid: size, weight, inertia, joint and range, muscle, strength, the balls it touches the world with; measured off the mesh once a model | `engine/ragdoll/physique.hpp` |
| Hide | which part each vertex belongs to and how it bends at the joints; the parts' places in any pose of the mesh; the mesh carried by a corpse | `engine/ragdoll/hide.hpp` |
| Corpse | a physique in a pose, with speeds: struck, stepped, torn, resting; events for sounds and blood | `engine/ragdoll/corpse.hpp` |
| Nerves | how it dies: the manner, how hard and how long every muscle still holds | `engine/ragdoll/nerves.hpp` |
| Carving | the mesh cut at its joints with what is inside it | `engine/ragdoll/carve.hpp` |
| World | the game's sweep of a ball: where it stops and what it touched; a world of boxes for tests | `engine/ragdoll/world.hpp`, `box_world.hpp` |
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

## Posed, and alive

`engine/ragdoll/posture.hpp` bends a body that lives by the same marks: `bend_body` turns the named joints
of any frame (an elbow, the neck, both knees), held to what each can do, and makes a part larger or
smaller. What the hand holds goes along. A film's `bends` and `size` use it (`docs/movies.md` § Faces
and limbs); nothing in play does.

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

**The parts in the frames** (`part_tree`). Vertices at one place in every frame (a seam's copies) are
one. Neighbours along the mesh's edges are merged, the cheapest first: a merge costs how much worse
one rigid motion fits the two together than each its own (Horn's quaternion from sums each
cluster keeps), and merging stops at a mismatch of 0.6% of the model's size. The joint of two parts
is the point both carry alike over the frames (least squares), drawn toward the skin between them
where a hinge leaves it free along its axis. The tree is the cheapest set of joints that joins every part;
two parts the mesh does not join cost three times more, so a hand resting on a hip hangs at its wrist.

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

**In Shooter's Edge** (rows M139b to M139d): `client/figures/fallen.hpp` is the bodies that lie about, one
place each (`kFallenPlaces`), the one way for every classic game; `fallen_makeup.hpp` works a
model's bones out once, on a thread of its own, from its marks (`games/<id>/client/<id>_corpse_marks.cpp`),
the human draft or, for a figure of ours, the joints it was built with (`own_skeleton.hpp`);
`fallen_blows.hpp` turns the effects of a frame into blows and `fallen_draw.hpp` lays the skin and
the stumps for the drawer. `fallen_figures.hpp` finds who dies among the figures drawn; Quake III
Arena's three-part figures go by `games/q3/client/q3_fallen.hpp`. A game that draws its figures as meshes
in its own materials (`WorldThings`) hands its bodies to `fallen_meshes.hpp`: a figure's surfaces and
stumps where the body lies, kept while it lies still, lit again when the light changes, with a
game's own numbers in `FallenMeshRules`, what leaves with a hat or lies over the whole body in
`FallenDress`, and the room they need asked for at load. A model with no marks that the draft
cannot read keeps its game's own death. What the game sent (its gibs, its corpse) is hidden only
while a body of ours stands in its place.

Speeds are in the game's units; a blow's push is the speed it gives a body of mass 1.

**Determinism.** Fixed arrays, a fixed step, the engine's own libm, and the corpse's own seed: the
same death twice is the same to the bit (`tests/golden/ragdoll_corpse.txt`).

**The lab.** `ragdoll-falls` (engine): the made-up human of `mannequin.hpp` through seven deaths at
eight moments, a leg torn off, an arm hanging, bursts of three forces, and every joint at both ends
of its range; tables of when each death is quiet, where it lies and what a step costs. It fails when a
body does not rest within 6 s, lies in the floor, ends with its chest up or a joint past its range.
`--film=1` adds each death as a moving picture.
