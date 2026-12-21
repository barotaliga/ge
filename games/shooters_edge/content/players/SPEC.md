# A player figure for Quake and QuakeWorld: what it must hold

This is the contract a player figure is built to so that it works in the game with every weapon,
colour and mod. It holds only what the game's rules and the window need to meet: names, counts,
times, sizes and places. It says nothing of how the game's own figure looks, and a figure made
from it is a new work. `warden/` is the first one; `r_player_model <name>` chooses it.

## What may be used to make one

- This page, the rules this repository already runs (which frame is shown when), and your own
  design. The look to aim for: **a battle-worn warrior**: plate that has been hit, cloth in the
  player's colours, heavy boots, a face you cannot see; readable at 50 metres by its silhouette.
- **Never** the game's own player file, its mesh, its skin, its frames, a picture of it, or
  anyone's model or skin made from it: not opened while designing, not measured, not traced, not
  converted, not used as a base to change.
- No copied parts from other works. Every shape and texel comes from the builder beside the model
  (`build.py` and its sources, run by `ge asset build <name>`), so where each came from can be read.
- Keep clear of the game's own marks: no letter or sign of its logo, no name from it.

## Space

| What | Value |
| --- | --- |
| File | `<name>/<name>.glb`, metres, front toward +z, up +y (glTF's own frame) |
| Scale in the game | 28.7 units a metre: a 1.88 m figure is 54 units tall |
| Origin | on the ground between the feet; the game puts it 24 units over the soles |
| The player's box | 32 x 32 across, 56 tall: from the soles to 32 over the origin |
| Eye | 22 over the origin; a shot leaves 16 over it, so guns point there |
| Leaning out | arms, a gun and a long stride may leave the box; the trunk and the head stay in it |

## Frames

One clip a family, one pose a tenth of a second. Each pose is one numbered frame; the game names
the number, and the window blends from one to the next. The order is fixed, and so is each count.

| First | Family | Frames | Shown |
| --- | --- | --- | --- |
| 0 | `axrun` | 6 | running with the axe, round and round |
| 6 | `rockrun` | 6 | running with any gun, round and round |
| 12 | `stand` | 5 | standing with any gun, round and round |
| 17 | `axstnd` | 12 | standing with the axe, round and round |
| 29 | `axpain` | 6 | hurt, axe in hand; ends as `axstnd` begins |
| 35 | `pain` | 6 | hurt, gun in hand; ends as `stand` begins |
| 41 | `axdeth` | 9 | killed with the axe in hand |
| 50 | `deatha` | 11 | killed: one of five, dealt at random |
| 61 | `deathb` | 9 | |
| 70 | `deathc` | 15 | |
| 85 | `deathd` | 9 | |
| 94 | `deathe` | 9 | |
| 103 | `nailatt` | 2 | nails: the two take turns while the trigger is held |
| 105 | `light` | 2 | lightning: the same |
| 107 | `rockatt` | 6 | a rocket or a grenade; it leaves on the first frame |
| 113 | `shotatt` | 6 | either shotgun; the shot leaves on the first frame |
| 119 | `axatt` | 6 | an axe swing: one of four; the blow lands on the third frame |
| 125 | `axattb` | 6 | |
| 131 | `axattc` | 6 | |
| 137 | `axattd` | 6 | |

143 in all. There is no jump: a player in the air shows his run or his stand, so both must read well
with the feet off the ground. Only the first four frames of a swing are shown. **The last frame of a
death is held** for as long as the body lies there: flat (under 32 over the soles), inside the box's
footprint as far as it can, nothing through the floor.

## Hands and weapons

- Three kinds of mesh: `gun` (the plain gun the figure holds in every frame but the axe's), `axe`
  (put away where it is not in hand) and any others, the body. A server with visible weapons shows
  the body with the weapon each player holds; a server without shows the figure whole.
- The hands are the vertices weighted to `hand_r` (the grip) and `hand_l` (under the front). Each
  weapon of the game is laid in them, in every frame: its grip in the right hand, pointing as `gun`
  points, resting on the left hand. So `gun` points where the figure aims, both hands are on it in
  every living frame, and they stay about as far apart as they stand in `stand1` (33 to 55 cm). In a
  death the right hand keeps its weapon for the first half (the gun, or the axe in `axdeth`) and
  then lets it go, never through the floor: a body that turns limp a third of the way through its
  death (`v_ragdoll_start`) then falls with the weapon in its hand. A weapon let go follows `gun`.

## Bones

Up to 255, four to a vertex. The game reads these by name; `_l` and `_r` are the figure's own left
and right, and a bone's head is its joint:

| Bone | Joint |
| --- | --- |
| `pelvis`, `spine`, `neck`, `head` | the hips' middle, the waist, the neck, the skull's foot |
| `thigh_`, `shin_`, `foot_` | the hip, the knee, the ankle |
| `upper_`, `fore_`, `hand_` | the shoulder, the elbow, the wrist |

A gibbed player's head is cut out by `head`; what starts with `pauld`, `upper`, `fore` or `hand` is
left out of your own body when you look down. The rest are the maker's: `warden` has 26 (the trunk,
the limbs, hanging cloth front and back, tassets, shoulder plates, the gun and the axe).

**Limp bodies.** With ragdolls on (`v_ragdoll`), a killed figure falls on this skeleton: the joints
above are the limp body's, each bends as far as the 143 frames bend it and a little more, a vertex
goes with the limb it weighs most to, and the gun and the axe go stiffly with the limb they touch.
Of the maker's own bones, `chest` and `pauld...` go with the chest and all others with the hips.
So weight a limb's plates to one bone,
blend only at joints, and pose the deaths within what a living joint can do.

## Texture

One square picture, 1024 at most, embedded, 8 bits a channel, light painted in (the game lights the
figure by one colour from the floor). Its alpha is not see-through; it marks what a texel does:

| Alpha | The texel |
| --- | --- |
| 255 | its own colour |
| 254 | glows in the dark |
| 64 to 79 | the shirt's colour, 64 the darkest of its sixteen tones, 79 the lightest |
| 128 to 143 | the pants' colour, the same |
| 0 | no triangle reads it: left out where the picture is halved for figures far off |

Paint it DARK, as the game's walls are: a mean of 30 to 55 of 255 over the texels of its own colour.
Open sky lights a figure to about twice his picture, so steel painted as bright as steel is comes out
white.

Each dyed region covers at least a twentieth of the picture and shows from the front, the back and
both sides, the shirt above the belt and the pants below it: that is how teams are told apart.
Colours are the game's own rows, so a dyed region is painted as tones only.

## Size

8,000 vertices and 14,000 triangles at most (every frame's positions are held on the GPU: 16 bytes a
vertex a frame), 4 MiB on disk. The file format the game shipped with holds far less (about 1,000
vertices, 2,000 triangles, a 480-tall skin, positions in 256 steps), so a figure for other clients
is a lighter build of the same design, not this file.

## Checks

`tests/classic_own_figure_test.cpp` holds a figure to the counts, the box, the lying deaths, the
hands and the dyes; the `se-vweps` lab (`--game=<base>/id1 --figure=<name>`) draws every weapon in
its hands on a real map, plain and carried, and through runs, shots, pains and deaths.
`tests/shooters_edge_own_rig_test.cpp` holds the limp body to the skeleton and the weapon to the
hand, and the `se-deaths` lab (`--cvars="v_ragdoll 1; r_player_model <name>"`) films a death.
