# Ragdolls: limp bodies at death

A creature that dies can fall as a body instead of playing a death animation: it keeps the pose,
place and speed it had, takes the killing blow at the point it landed, and goes limp as if its
brain had just stopped. The engine owns the body (`engine/ragdoll`, `ge::ragdoll`); a game owns
when a body is made, the blow it carries, the world it falls through and how it is drawn.
Row: [M94](goals/M94.md).

## The body

| Piece | What | File |
| --- | --- | --- |
| Shape | joints in a unit box, bones with a share of the mass, the angle range at each joint; `biped`, `quadruped`, `chain`, `lump` built in | `engine/ragdoll/shapes.hpp` |
| Fit | the shape laid over the creature's mesh as it stood at death, in its frame (origin, up, forward); each joint drawn toward the mesh points nearest it, so it follows the pose it died in; each bone as thick as the mesh round it | `engine/ragdoll/shapes.hpp` |
| Body | Verlet points under the game's gravity; every bone four points held rigid (two ends shared at the joints, two fins for its turn); joint ranges and hinges as distance ranges between far ends; tone toward the death pose that runs out over `slack_s` | `engine/ragdoll/body.hpp` |
| Blow | an impulse at a world point: part to the bone it lands on (shared by nearness, so it turns), the rest to the whole body | `strike` |
| World | the game's sweep of a ball from a place to a place: where it stops and the plane it met; contacts keep a point on its side of the plane, lose its way into it and grip along it | `World`, `engine/ragdoll/box_world.hpp` for tests |
| Skin | every mesh vertex bound to its nearest bone (blended with the next at a shared joint) in that bone's frame, posed from the body each frame; normals turn with it | `engine/ragdoll/skin.hpp` |

**Why points and distances.** A body of rigid four-point bones joined at shared points needs no
angles, no matrices and no transcendental per step: every rule is a distance kept, so the step is
plain arithmetic and a square root, bit-identical on every compiler, and it cannot blow up (a
link put right moves its two points along their line, by mass). Joint limits as distances between
far ends are exact for the bend angle and cost one link each. Twist is held only by tone and the
hinges; a limp body twists little.

**Why tone that runs out.** A body whose brain stops does not drop like a sack at once: the
muscles let go over a fraction of a second, knees and neck first because they carry the most
load. `Settings::tone` holds every joint toward the death pose with a stiffness that falls to
nothing over `Settings::slack_s`.

**Units.** None of the engine's own: positions, gravity and speeds are the game's. The blow is an
impulse on a body of mass 1, so a game's knockback speed is the impulse.

**Determinism.** Fixed arrays (no allocation after `make_body`), a fixed step, no random draw:
a body is a pure function of its death and the blows it takes. Clients that see the same death
see the same fall. `tests/golden/ragdoll_body.txt` holds a set of deaths bit for bit.

## For a game

1. When a creature dies (and the game's setting for ragdolls is on), take its mesh as drawn that
   frame, its frame (origin, up, forward), its velocity, and the killing blow's point and
   impulse.
2. `fit_shape` with the creature's shape (a game's table names one per model), `make_body`,
   `strike`, `bind_skin`.
3. Step the body at its fixed step with the game's world as the sweep, and draw the mesh from
   `pose_skin` until the game takes the body away.

The classic look keeps the original death animations: a game's ragdoll setting is off at
`r_quality 0`.

## Labs

`ragdoll` (engine): a biped's deaths under no blow, a shot in the back, a shot in the chest, a
blast from below and a shot toward a step, drawn as side-view onion skins with when each came to
rest, how far it went, how deep any point sank and the worst stretch of a bone.
