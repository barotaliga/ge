# Brush detail: bevels and decals

A level built of brushes (boxes, wedges and prisms laid flush) reads as boxes: every edge is a
perfect line, every surface clean. `engine/detail` (`ge::detail`, the `detail` skill) adds what
wear and use leave, for any game whose levels are made of brushes, in two passes that share one
vocabulary (`Solid`, `TriMesh`, `Receivers`). The rows are [`goals.md`](goals.md) M42–M42f.

| Pass | Reads | Writes | When |
| --- | --- | --- | --- |
| Bevels (`bevel.hpp`) | a level's convex solids | the same solids with planes added | once, at load |
| Decals (`decals.hpp`) | the level's triangles (`Receivers`) and a game's events | small meshes in a fixed pool | at run time, as things happen |

Beside them stand three small looks for what goes and what moves, each off until a game calls it:
pieces that thin out, soft shades under bodies and rings round a wader (below). All of it is simulation
code (deterministic, libm only): the same level gives the same bevels, and the same run's events the same decals, on every compiler.

**No props.** Nothing is scattered over a level's floors or walls: the seeded rubble, debris, moss
and the floor clutter by surface (grass tufts, pebbles, twigs, shells, bones) were built once and
taken out again, on the decision that a classic map's floors stay as their maker left them.

## Solids and their faces

A `Solid` is a list of planes, the points inside all of them; that is what a brush is in every
brush-built format. Its faces are not stored: `polygons_of` clips a large square on each plane by
every other plane, and a plane the others cut away has no face. `triangulate` fans the faces into
a `TriMesh` (positions, indices, one tag a triangle) whose winding is the engine's: a triangle's
front is the side `(b - a) x (c - a)` points to.

## Bevels

A real arris is never a line: stone is dressed, timber planed, concrete cast against a chamfer
strip. The bevel pass cuts every exposed sharp edge back into a round of `segments` facets
(one facet: a chamfer) of `radius_m`. It does it by ADDING planes, each tangent to the round's
circle tucked into the edge, and lets the clip find the faces again, so where three bevels meet at
a corner the corner's facets come out with no special case and the solid stays convex.

Every edge gets a verdict:

| Verdict | When | Why |
| --- | --- | --- |
| `bevelled` | none of the below | |
| `flat` | the faces turn by less than `min_turn_deg` (25) | an octagon's 45 degree folds may be rounded; a 10 degree fold is a surface, not an edge |
| `knife` | they turn by more than `max_turn_deg` (165) | the round would eat the solid |
| `thin` | either face is too shallow for a quarter of the radius at `max_share` of its depth | a slab's rim |
| `buried` | a neighbour solid holds a probe just off either face near the edge, or round the edge | the edge is inside the level's union: two blocks of one wall, a wall on its floor, a step on a step; a cut there opens a groove |

The set-back along each face is `radius * tan(turn / 2)` (the radius at a right angle). The
exposure probes sit at five points along the edge, half a set-back in from it on each face and a
quarter of the radius (2 to 20 mm) out; `bevel_all` answers them from a grid of every solid's box
(`SolidIndex`), so a level of thousands of brushes is bevelled in one pass. A bevel plane takes
the tag of the steeper of its two faces, so a floor's material does not wrap down a step's nose.

The test hall's 23 brushes have 300 edges: 111 are rounded and 189 buried (`make lab
LAB=detail-bevel` draws every edge in its verdict's colour). Rounding them at three facets takes
the hall from 308 triangles to 1372, a cost paid once at load.

## Receivers

Decals ask the level's triangles two questions: which triangles are in this box, and
what is the nearest triangle along this ray. `bin_receivers` bins a `TriMesh` once into a grid of
1 m cells; `triangles_in` and `raycast` answer into a caller's scratch, so a frame that places a
decal allocates nothing. `buried_at` says whether a point on a surface is inside a solid: a level
of brushes keeps the faces one brush hides of another (a floor's top under the wall standing on
it), and the first surface met along such a face's normal is met from behind.

## Decals

A decal is a box round a point: `size_m` square across the surface and `depth_share` of that deep
along its normal. Every receiver triangle in the box that faces the decal's way within the kind's
`max_angle_deg` is clipped to the box (Sutherland-Hodgman, six planes), lifted a millimetre off
its surface, and given its (u, v) across the box and a `fade` that thins it on triangles turned
away. A piece wholly on buried faces is dropped. So a scorch at a wall's foot wraps onto the
floor, blood runs over a step's rounded nose, and nothing floats past an edge.

| Kind | Mask (`mask_at`) | Look (`look_at`) | Life |
| --- | --- | --- | --- |
| `scorch` | a ragged burnt core, tongues thrown out by the blast, a soot halo; embers in patches of the core and along the tongues | near-black, matte; its embers glow white-orange at the blast and cool through red, out by 0.6 s (`ember_s`), as the fireball dies | kept |
| `bullet_hole` | a dark hole, a crater to a pale rim, three to six cracks, a halo of dust | dark grey | kept |
| `blood` | a splash with a rim, a run one way, six to ten droplets | a wet dark red, darkening fast at first and then slowly to a near black brown over 40 s, its gloss going sooner | fades over the last 60 s of 120 s, or of `DecalAt::life_s` (a game's setting), its drying and fading shortened to fit a short one |
| `blood_pool` | a puddle on a floor with a lobed edge, a rim a little raised, a few drops beside it; it spreads from the middle out (`arrive`, in the atlas's blue) over 2.5 s | thicker than a splash: darker, wet and glossy (0.95) drying to a near black over 75 s with a faint sheen left; pressed again larger in its own slot as more blood falls in it, spreading on from its old edge (`DecalAt::spread_from`) | as `blood` |
| `blood_drip` | blood running down a wall from a splash: a blot at the top of a box `kDripAspect` (3) times as long as wide, laid down the wall (`along` the world's down), two to four runs from it each ending in a bead; the runs reach their length over 6 s, slowing | as `blood` | as `blood` |
| `blood_print` | a boot's print stepped out of wet blood: the sole's ball and its heel with a gap at the arch, lugs across both, blood taken patchily; toe toward -v, odd variants the right foot | as `blood` (a thin film); `DecalAt::strength` makes each print a step further from the pool fainter | as `blood` |
| `burn_line` | a beam's burnt line along u: a ragged black core wandering a little off the middle (never at the ends), a thin soot halo, both thinned over each end's last stretch; its box `length_m` long along `along` | white-hot, cooling through orange and red to black over 3 s | kept |
| `melt` | the pool a held beam or a hot hit melts: a ragged molten middle, a ring of raised slag, a soot halo | as `burn_line`; `DecalAt::ember_s` lengthens it (a big burst's mark cools slower); pressed again larger in its own slot (`DecalAt::slot`, `serial`) | kept |

The masks are pure functions of the kind, a variant number and (u, v); a renderer bakes them once
(`bake_atlas`: cover in red and alpha, the relief in green, the embers in blue, or blood's
`arrive`: when the spreading blood reaches a texel, as a share of its `DecalLook::spread`), a CPU
lab reads them directly. A look's glow (`er`, `eg`, `eb`, linear and above 1 when hot) times the mask's
`ember` is light the mark gives off: a renderer adds it after lighting, and a light pass may cast
it. The
POOL is made once (`make_pool(capacity, verts_per_decal)`): a decal takes a free slot, else the
oldest one's; one that needs more vertices than a slot holds keeps the triangles nearest its
centre. `expire` frees what is past its life. Every number of a kind is in `decal_spec`.

A HOT MARK BURNS A LITTLE, THEN SMOKES (`engine/render/mark_fire.hpp`, presentation only): a
`burn_line` or a `melt` (a beam's line and melt, a slug's, a blaster bolt's or an energy ball's
glowing mark) burns in a few small flames of burning gas (`mark_flames`: render/flame.hpp's
marched flames, so they lick, puff and snake as a torch's do) for the first 70 % of its glow. A
flame for every 0.035 m² of mark, at most five on one, each on its own spot where the mask glows,
fixed by the mark's serial; each spot has its own strength, so the weak flames are shorter and go
out first and the strongest last, every flame shrinking and cooling (1800 K to 1350 K) with what is
left of the fire; 12 cm tall on a slug's mark, up to 30 cm on a big one; none on a ceiling. Thin
grey smoke (`mark_fire_births`, particles) starts at 30 % of the glow, is thickest at 75 % and is
gone at 160 %, a little after the glow. A scorch's embers are out in 0.6 s under the blast's own
smoke, so it does neither. Shooter's Edge draws them under `r_decals`, the flames in the flames
pass beside the map's fires.

## Marks from a game's events

`detail/hits.hpp` is what a game calls when a fight happens; the game owns the event (its round,
its damage, its seed), this module where the marks go and how big they are. Neither call draws
from anything but a `core::Rng` made of the event's seed.

- `shot_hit(pool, receivers, ShotAt{from, dir, far_m, size_m, now_s, seed})` casts the round's
  ray and presses a bullet hole where it lands, facing back toward the shooter from whichever side
  of the surface the round came; a round into the open presses nothing. A shotgun calls it once a
  pellet.
- `bleed(pool, receivers, WoundAt{at, shot_dir, health_lost, max_health, now_s, seed})` scales
  everything by the share of health the hit took (`s`, 0..1, clamped):

| What | How many | Where | Size (decal across) |
| --- | --- | --- | --- |
| spatter | 1 + round(5 s) | cast on along the shot in a cone of 0.3 + 0.45 s rad, drooping, within 0.8 + 2.7 m s: the wall or floor behind the victim | (0.25 + 0.75 s) m, times 0.7 to 1.1 |
| the pool | 1 | straight down from the wound | (0.35 + 1.75 s) m |
| drops | round(4 s) | down from round the wound, 0.15 to 0.5 + 0.5 s m out | 0.12 to 0.22 m |

So a twentieth of the bar leaves a spot under the victim, a quarter a pool and a mark on the wall,
the whole bar paints the wall behind and leaves a pool about a metre across. A game keeps blood,
holes and scorches in pools of their own when one kind must not push out another.

## Pieces that thin out

`detail/thinning.hpp`. A broken piece or a spent case at the end of its life goes from whole to gone
over a last stretch instead of from one picture to the next.

- `thin_left(ThinLaw, gone_s, now_s)`: how much is left, a straight line over `over_s` (0: it goes at
  once). For the debris pool's pieces `debris_shown` answers the same.
- `thin_shares(law, left)`: the weights of the picture already there and of the piece's lit surface
  added to it. By default the floor under the piece comes back as the piece goes, and the piece is added
  by what is left squared, so it falls dark as it goes; `own_power` 1 is plain see-through. Whole, it is the solid
  piece to the bit.
- `make_thin_book(materials)`: the skin each material's surface wears while it thins: one plain skin a
  picture, the material's first layer that has a picture of its own. A surface with none stays solid.

Drawing is the game's: after the solid things, tested against the depth and writing none, faces
turned away left out, fog on the piece's own light only.

## Soft shades under moving bodies

`detail/shades.hpp`. A dim blot under each foot, the trunk, or the whole of a far body, fainter the
higher it is, so a body stands on its floor and a jump is seen to leave it, with no light needed.

- A game hands `lay_shades` its `ShadeBody`s, each with its parts, and a `ShadeLaw` of kinds (half
  side, darkest, the height it begins to pale at and over how much more it is gone, the distances it
  comes and goes between, foot or round). `figure_shades(tall_m)` is a person's: feet and trunk near,
  one blot from 7 to 14 m on, gone at 40.
- `ShadeWorld` is the level: the ground under a point, and a blot laid. `receivers_world` does both
  over `Receivers`: straight down on every face that looks up, each corner as dark as the part's
  height over it makes it, so each stair carries its own shade and no riser any. A game with a mark
  cutter of its own hands that in.
- Bodies nearest the eye are laid first; past `most_verts` a blot is left out whole and counted.
- Draw the triangles over the ground, times (1 - `shade_mask` x `dark`), writing no depth.

## Rings round a wader

`detail/wading.hpp`, for a liquid drawn flat (one that is simulated has `water/wake.hpp`). A body
wades when the surface lies between its soles and its head. `WadeLaw::left` leaves a ring on
stepping in, each half metre waded and now and then while standing; each grows, thins and goes, in a
pool that gives up its oldest. `WadeLaw::with` keeps one ring round the body that swells on the
clock. `step_wading`, then `wade_quads` for the squares; `ring_mask` is a picture for them.

## Surface classes

A hit's impact is chosen by what the surface it lands on is made of. `classify_name`
(`surfaces.hpp`) reads the class off the texture's NAME: words found in its lower case, in a fixed
order, so `grass_lawn` is grass, `mossy_rock` stone, `metal_floor` metal, `lava_rock` liquid; a name
with none of the words is `unknown`.

## Labs

| Lab | Shows |
| --- | --- |
| `detail-bevel` | the hall sharp and bevelled; five corners sharp, chamfered and rounded; every edge by its verdict |
| `detail-decals` | every kind's masks; the hall after a fire fight; marks wrapping corners; blood drying and fading; the decals' own triangles |
| `detail-hits` | shotgun blasts and a rifle's burst with every round's ray; one victim's blood at four shares of health lost; a scorch's embers cooling |
| `detail-moving` | broken pieces at five stages of thinning, two laws; a figure's shades on the steps, in a jump and going away; rings round a wader; a crowd's cost |
| `gpu-detail` | the bevelled hall and the fire fight's marks drawn by the renderer on the software adapter (the faces as one instanced mesh, the decals as the beams pass's burns, `render/marks.hpp`), each view beside the CPU's picture of it |

They draw on the CPU (`engine/lab/labs/detail_view.hpp`: per-pixel light with a key, a warm lamp,
a sky fill, a glint and a screen-space occlusion), so they run in the GPU-less container and every
pixel is in the lab's digest. The test hall they share is `detail/test_hall.hpp`, and the fire
fight and the cameras are `detail_view.hpp`'s (`hall_fire_fight`, `kHallCam`, `kHallCloses`), so
`gpu-detail` draws the same scene through the renderer.

## Not yet (M42f)

M42f: the
bevels applied to the room format's and the BSP families' levels on load, with a per-material
bevel radius; receivers a BSP model each (the world binned
once, a moving door's or platform's carried by its transform, so a mark rides with it); and the
callers of `shot_hit` and `bleed`, which are a game's code: Shooter's Edge's (M18) and, for the
shareware maps, the temp-entity messages of a demo played back.
