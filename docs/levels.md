# Levels

The level formats the engine reads (`docs/goals.md` M32): its own **room format** (`kits/rooms`),
where a level is a few plain shapes and every room carries the seed its surfaces grow from, and
the **classic BSP families** that existing content comes in (`kits/bsp`, M32b).

## The room format

### Why

A hand-built level stores every triangle; a generated one stores nothing and cannot be authored.
The room format sits between: what a designer (or an agent) decides is stored, small and exact
(where the rooms are, how high, where the doors are, what each surface is made of), and what
nobody needs to decide is grown at load from a seed stored with the room (the stones of a wall,
the rock of a cave). A brick wall is stored and drawn as the flat wall it is, since its bricks are
the texture's; a fieldstone wall or a cave is the same few numbers plus a seed, and grows into
tens of thousands of triangles in about a millisecond, the same bits on every machine.

The sample level (`kits/rooms/levels/halls.gelv.txt`) is ten rooms in about 1.7 KB on disk that
grow into about 360,000 triangles in some 45 ms on one thread (the `rooms` lab measures both).

### The model

Stated once in `kits/rooms/level.hpp`:

- **Units**: a stored coordinate is a whole number of 1/128 m. A room's origin is absolute (i32);
  everything in it is relative to it (i16, up to 256 m from the origin). x/z is the plan, y is up.
- **Room**: a simple polygon of corners, counter-clockwise seen from above (+x right, +z up the
  page), between a floor height and a ceiling height; a material for the floor, the ceiling and
  each wall; a seed; and a shape: `prism` (straight walls, flat floor and ceiling, each surface
  grown with its material's relief) or `cave` (the prism hollowed into rock by a seeded field).
- **Material**: a name, the texture reference the texture generator reads
  (`<name> [seed=<u32>] [<param>=<n>...]`, the room's seed mixed in when it bakes), a fallback
  colour for pictures drawn without textures, and a relief: its kind, its depth (cm) and its
  largest feature (dm).
- **Portal**: an opening in a wall (along it, its width, its sill and head above the floor), into
  another room or onto nothing (a window). The wall it pierces on the far side is found, never
  stored, so the two sides cannot disagree. A `trim` material puts a frame round it; an opening
  into a cave must have one, since it covers the rock's cell-sized edge.
- **Solid**: a box standing in a room, one material (pillars, steps, crates).

`validate` names every problem in the diagnostics' shape (what, where, what to write instead):
limits, indices, a polygon that is clockwise or crosses itself, an opening that does not fit its
wall or room, a far side that is not a wall of the room it names lying on the same line and facing
back, a cave's mouth with no frame, a box that is inside out.

### On disk and as text

`.gelv` (`kits/rooms/codec.hpp` states every byte): a 16-byte header, the materials, rooms,
portals and solids as packed records with inline strings, and an FNV-1a trailer. A six-walled room
is about 60 bytes. `decode` refuses a wrong magic or version, a short file, trailing bytes, a bad
checksum and an unsound level, each with its byte offset; `encode(decode(b)) == b`.

`.gelv.txt` (`kits/rooms/text.hpp`) is the same model a line at a time in metres, the form an
agent writes and reads; `parse(print(level))` is the level again and `print` is canonical:

```
material fieldstone rgb=132,124,110 relief=stones,8,4 tex fieldstone moss=0.3
room cellar at=0,0,0 seed=10 floor=0:cobbles ceiling=2.8:fieldstone
corner 0 -14 fieldstone
corner 8 -14 fieldstone
corner 8 -8 fieldstone
corner 0 -8 fieldstone
portal workshop 0 cellar at=1 width=1.6 sill=0 head=2.2 trim=timber
solid crypt flags -12 0 -7.2 -9 0.34 -6
```

### What grows

`kits/rooms/build.hpp` states the builder; the short of it:

| Surface | How it grows |
| --- | --- |
| A flat wall | As few quads as its openings allow |
| A wall with a relief | A grid fine enough for the relief's smallest feature (at most 6,000 cells a surface, never under 5 cm), every vertex pushed into the room by the relief's height times its depth, faded to nothing at the wall's edges and round every opening, so walls, floors and neighbours still meet on straight lines |
| A floor or ceiling with a relief | The same grid over the footprint, laid over the flat cap so its edge never opens a hole |
| A cave | A field over a grid at the room's cell: the prism's distance with rounded edges, plus seeded noise of the cave's depth (eased to a third on the floor so it stays walkable, faded round a mouth), tunnels cut at the openings; its surface by surface nets, its normals by the field's gradient, the cap across each mouth cut away. The rock grows only inward, so a cave never leaves its footprint |
| A frame | Jambs, a head and (above the floor) a sill round a trimmed opening, half its depth into each room |
| A solid | A box, faces out, its foot left off on a prism's floor |

Every triangle faces into its room, so a view from outside with back faces culled is a cutaway.

The reliefs (`kits/rooms/relief.hpp`):

| Relief | What grows | Its scale is |
| --- | --- | --- |
| `rock` | rough stone, value noise in five octaves, laid out in the world so it runs on across a corner | the largest bump |
| `crag` | broken cliff: ridged octaves, sharp crests and creases (also a cave's grain when its wall is crag) | the largest crest |
| `stones` | a fieldstone or cobbled surface: rounded stones of uneven size in mortar | a stone |
| `ashlar` | dressed blocks in running bond, bevelled, each its own proud | a block's height |
| `tiles` | square tiles in grout, each leaning a little | a tile |
| `planks` | boards with grooves, staggered ends, a little grain | a board's width |
| `corrugated` | sheet metal pressed into arches | the pitch |
| `dents` | hammered or battered plate, dimples round scattered points | the spacing |

Detail finer than the grid is the texture's (the baker's normal map), not the geometry's.

### Determinism and speed

Growing is pure: float arithmetic with exact operations only (no transcendental, no fused
multiply-add; the build's FP flags), noise from an integer lattice hash (`noise3.hpp`), every
room independent, so `build_level` runs rooms side by side on the worker pool and gives the same
bits for any number of workers (`tests/rooms_build_test.cpp` holds each room's digest golden).
A cave evaluates its noise only where the rock can reach the surface.

### In a world: what a body meets

`kits/rooms/clip.hpp` (M32c) hands the mover (kits/move) the level as a mesh world
(`move/mesh_world.hpp`), so a character walks the level the renderer draws with no collision of
the level's own. A **prism is solid where it is stored**: its flat floor, ceiling and walls with
the openings cut out, the frames round them and its solids, built with every relief left off, so
a rock floor is walked as the flat floor it grows from and a body never catches on a relief a few
centimetres deep. A **cave is solid where it is drawn**: its rock is its shape, so the body meets
the grown surface itself. The sample level's world is about 37,000 triangles, built in some 40 ms.

`kits/rooms/walk.hpp` is the proof and the lab's picture: a **tour** of every room linked to
the start room, depth first by its doorways, into each room's middle and out through each
doorway and back, routed inside a room on a quarter-metre grid by the grid A* (`ai/path.hpp`)
where every cell and every step between two is decided by the mover's own sweeps (a probe dropped
onto walkable ground, the standing hull fitting, a step no higher than the step height and no
deeper than a stair), then string-pulled; and the **walk**, the walker preset driven down it,
view toward the next point and stick forward. On the sample level the tour is 58 points and the
walker sprints its 147 m in 3,499 steps at under 10 µs a step, through all ten rooms, down the
crypt's steps and over both caves' rock, never under a floor (`tests/rooms_clip_test.cpp` holds
the walk's bits golden; the `rooms` lab draws it).

### Still to come

The rest of M32c: textures from the texture generator (M31) drawn by the GPU over a room's mesh,
and `ge level info/build/shot`. M32d grows more (sloped floors, stairs, arches, scattered rubble,
stalactites, liquids). M32e and M32f grow the format for classic maps and clone them into it
(§ Cloning a classic map); M32g runs their doors, buttons, platforms and triggers.

## The classic BSP families

`kits/bsp` (M32b) reads maps of the classic BSP families into **one view** (`map.hpp`), so
whatever draws, traces or reasons about a map asks the same questions of any of them:

| Family | Told by | What differs |
| --- | --- | --- |
| 29 | the first word is 29 | fifteen lumps; 16-bit indices; one byte a luxel; miptex with names and sizes; leaf `i > 0` is cluster `i − 1`; three clip hulls |
| BSP2 | the magic `BSP2` | the 29 lumps with node, leaf, face, clipnode, marksurface and edge indices widened to 32 bits and node and leaf bounds as floats (the early `2PSB` form is refused, naming the fix) |
| 38 | `IBSP`, version 38 | nineteen lumps; a texinfo names its texture (its pixels are in other files); RGB luxels; leaves name their cluster and area; the visibility starts with per-cluster offsets |
| 46 | `IBSP`, version 46 | seventeen lumps; vertices carry their own texture and lightmap coordinates; faces are polygons, meshes, curved patches or billboards; shaders by name; 128 × 128 lightmap pages; uncompressed cluster rows |

The view, stated once in `kits/bsp/map.hpp`:

- **Surfaces**: triangles over the map's vertices, counter-clockwise seen from the side they
  face (each family's own winding is checked against its plane or normals and turned when it
  disagrees), with a texture, a lightmap and a kind (planar, patch, mesh, liquid, sky).
- **Marks**: each texture says whether it is the sky, which liquid it is (water, slime, lava,
  teleport, another) and its animation's next frame, set by the family's reader from what that
  family stores (29: the names; 38: the texinfo's flags and chain and the brushes' contents; 46:
  the shader's flags and contents). The renderer, the light bake and the games read the marks,
  never a name, so a map of any family draws its sky, liquids and frames alike.
- **Coordinates** are the file's (map units, z up); `to_engine` turns them into the engine's frame
  in metres at 1/40 m a unit.
- **Lightmaps**: three bytes a luxel in one buffer; a 29 map's grey luxels are repeated three
  times there, so a `.lit` file (`read_lit`) replaces them in place. Each vertex's `lm` is 0..1
  across its surface's lightmap: a face's own in 29 and 38 (one luxel every 16 texels, its size
  `ceil(max / 16) − floor(min / 16) + 1` each way), a page in 46.
- **The tree**: planes, nodes (`child >= 0` a node, `< 0` the leaf `−(c + 1)`), leaves with their
  contents, cluster and bounds; `leaf_at` walks it. A 46 leaf stores no contents: solid there is a
  leaf with no cluster.
- **Visibility**: one row a cluster, decompressed (a non-zero byte is eight bits; a zero and a
  count stand for that many zero bytes); `cluster_sees` asks it. **The PHS** (what a sound can
  reach) is built from it on request (`build_phs`): a cluster hears every cluster any cluster it
  sees can see, so sound carries one set of doorways further than sight. `cluster_hears` asks it.
- **Clip hulls** (29 and BSP2): the clip nodes (`plane`, two children, each a clip node or a
  contents number) and each model's first node for hull 1 (the player's box) and hull 2 (the large
  box). `hull_contents` walks one. A 29 child is read as an unsigned 16-bit number whose top sixteen
  values are contents, so a map of more than 32767 clip nodes reaches them all. A tree or a hull
  that loops back on itself is refused, so nothing that walks it recursively can run forever.
  `genres/shooter/bsp_world.hpp` turns a read map into the server's brush models (hull 0 the node
  tree with its leaves' contents, hulls 1 and 2 the clip nodes), and Shooter's Edge's
  `server/bsp_map.hpp` hands those, the entity lump and the PVS and PHS to the mod server.
- **Entities**: the lump parsed into `{ "key" "value" ... }` blocks.
- **BSPX lumps** (29 and BSP2): extra named lumps a compiler appends behind a `BSPX` directory at
  the first four-byte boundary past the fifteen. Each is kept by name (`Map::bspx`, `bspx_lump`);
  `RGBLIGHTING` (three bytes a luxel) is read as the map's colour, as a `.lit` would be, and one of
  the wrong size is refused. The rest wait for a reader that needs them.
- **Texture sequences** (`anim.hpp`, 29 and BSP2): a texture named `+<frame><name>` is a frame of
  a cycle (`0`..`9` the main one, `a`..`j` the alternate a used button or door shows) that turns at
  five frames a second, every surface of it together; `-<frame><name>` is a random set, each
  surface showing one frame for good, picked by its index. `texture_at` answers which texture a
  surface shows at a moment without allocating; a set with a missing frame keeps the frames below
  the gap and says so.

**Refused, never overrun.** A reader checks every lump against the file and its record size
before it reads it, and every index it keeps against what it points into (planes, nodes, leaves,
edges, vertices, textures, lightmaps, visibility offsets, a patch's grid, a model's surfaces); a
damaged file is refused naming the lump or record and what to do next. A patch's tessellation is
bounded, so a hostile file cannot ask for unbounded memory. `tests/bsp_fuzz_test.cpp` mutates
the fixtures thousands of ways on every run and holds every mutant to that.

**Fixtures of our own.** No map anyone else made is in the tree: `write.hpp` compiles a few
axis-aligned rooms and point lights into a map of any family (every room's inside faces less its
doorways, an axis-aligned tree, visibility two doorways deep, a luxel per 16 texels lit by the
room's own lights, in 29 and BSP2 the player's and the large box's clip hulls, and in 46 a curved
patch), the same bytes on every platform. A box hull is the grid of the rooms' sides moved by the
box, each cell open where the box about its middle fits inside the rooms, split down the middle
of its widest run until a range is uniform (`fixture_hulls.cpp`). The `bsp` lab draws
each (or any map given with `--map`).

**Pictures.** A 29 or BSP2 map can carry its textures' pixels: `Texture::indexed` holds the
full-size picture as palette indices (the palette itself is in the game's files, not the map). The
`bsp` lab draws such a map textured: `labs bsp --pak=<pack> --map=maps/<a>.bsp,maps/<b>.bsp` reads
the maps and `gfx/palette.lmp` out of a pack archive (`engine/vfs/pak.hpp`, the first slice of
M18a), then draws each from its player start and three other starts. Each texel is lit by its
lightmap, so a luxel of 128 shows the picture as painted. The palette's last 32 colours glow
whatever the light, the sky is its two layers along the view, and trigger volumes are left out.
Content read this way stays outside the tree. `--textures-out=<dir>` (a directory outside the
tree) also writes each map's textures there as PNGs, `<dir>/<map>/<name>.png` with `liq_` for a
leading `*` and `anim_` for a leading `+`, and `textures.txt` naming each with its size: what the
procedural texture matcher reads to propose the cloner's texture map (§ Cloning a classic map).

**From the command line.** `ge map info <map>` (or a game's CLI: `secli map info`) answers a
map's family, its counts, its texture sequences and its BSPX lumps; `map ents <map>
[--class=<glob>] [--near=x,y,z]` its entity blocks; `map liquids` its pools, `map slice --z=<h>`
a cross-section; `map check --root=<dir> --game=<name>` reads every `.bsp` on a search path
(`engine/vfs/search.hpp`) and names each one refused. A `<map>` is a file, or with `--root` and
`--game` a name on the search path. The rows are the toolkit's (`engine/cli/toolkit/map.hpp`) over
the bsp plugin's tool, which `ge tool bsp -- <command>` still runs bare.

**Brushes and the trace (38 and 46).** A version 38 or 46 map collides through its brushes, not
clip hulls: the reader keeps every brush (a run of sides and a contents bit set), each side's
plane and surface, and each leaf's run of brushes; from a 46 map also each model's own run of
brushes, each leaf's patches, and every curved patch as a solid (`patch_solid.hpp`: the patch cut
until no piece curves more than 16 units from its chord, each piece a facet of its plane, the
borders round it, the box's bevels and its back). `trace.hpp`'s `BrushTracer` sweeps a box or a
line through them and answers the contents at a point.

**The rules are not the map's format.** How a move is clipped is a game's physics, so it is the
tracer's setting (`TraceRules`, `set_rules`), not the file's: Quake II's rules sweep the box by
its corners and stop 1/32 short of the plane hit; Quake III's sweep it about its middle and stop
1/8 short. A tracer made from a map alone takes the rules of the map's own game
(`map_rules(family)`); either rules run on either family, so a game's physics carries its
collision onto another game's map. The format decides only what it stores: a 46 map's brush
models have no tree of their own (their runs are swept directly), its leaves carry no contents
(the brushes holding a point answer), and only it has patches; under Quake II's rules a patch's
facets are clipped as thin brushes with that game's stop. Each float step's precision is fixed in
the headers, and `tests/golden/brush_trace.txt` and `brush_trace_q3.txt` hold the bits, the
second for both rules on both formats.

`write_brush_world` writes hand-built brushes (boxes, with slanted sides added) and, in 46,
curved patches as a 38 or a 46 map with no drawn faces, its tree cut along the brushes' axial
sides, for the tests and for the moves that collide through it. The `bsp` lab draws a map from
its trace alone (`labs bsp --pak=<pack or zipped pack> --map=maps/<a>.bsp`: a line's view, where
a player's box stands, where it lands) by the map's own rules and by the other game's, and counts
where the two differ. `ge tool bsp -- trace <map> --cases=<file> --out=<file> [--rules=q2|q3]`
answers a file of sweeps and point questions with every float as its bits, for holding the trace
to another program's answers.

**Curved patches drawn (46).** A 46 map stores a curved surface as control points, three to a
curve, and `patch_mesh.hpp` cuts each into the grid it is drawn by: a piece is halved where its
curve stands more than `ReadOptions::patch_error` units (4) from the straight line across it, a
straight piece loses its middle line, the control lines are moved onto the curves, a grid taller
than wide is turned, and each vertex's normal is the mean of the facets round it (looking across
the seam of a closed tube). Texture and lightmap coordinates and the vertex colours are blended
with the points. Every line keeps a level of detail, so a renderer far away can leave it out,
and the patches a compile grouped to thin alike share a centre and radius (`PatchGrid`). The
reader also keeps every vertex's colour (`Map::vertex_rgba`), the fog volumes with each face's
(`Map::fogs`, `Surface::fog`) and the grid of light measured in the open air for lighting what
moves (`Map::light_grid`, placed by the world's box and its `gridsize` key). `brush grid <map>
--out=<file>` prints every grid as text for holding to another program's.

**Patches made to meet (46).** Each patch is cut on its own, so where two share an edge one may
have a vertex between two of the other's and the surface would open there. After the cut
(`patch_seams.hpp`, on unless `ReadOptions::patch_seams` is off), among the patches a compile
grouped to thin alike: a grid's borders are walked in threes, and another grid with two
neighbouring border points on the first and the third gets a line between them through the
second (`close_patch_seams`, until nothing is added; a grid holds 65 lines a way at most); then
lines that share an inner border point take one level of detail, so both sides of an edge thin
together (`share_patch_detail`). A group of more than 512 patches is left as cut (the largest in
the stock maps holds 24). When drawing, a patch's columns are thinned by how far ahead of the
eye its group's ball lies (`app/material_scene.hpp`: `patch_columns` keeps a column whose level
is at most `MaterialLook::patch_detail`, 250, over that distance, never under one unit;
`run_drawn` writes a run's triangles with those columns left out); its rows always stay.

**Out of sight, not drawn (46 at quality 0).** A frame leaves out the world's surfaces its eye
cannot see: those the eye's place does not see (`MaterialView::sight`, the map asked through
`potentially_visible`, with the game's open areas) and those whose box lies wholly off the
picture (`SceneSight`'s planes: the picture's four edges, and for a portal's view the plane
nothing behind is drawn). A run with surfaces left out is drawn by indices written for the
frame over the scene's own vertices; a run with nothing in sight is skipped. A portal's view
has its own sight, from the camera or from the place standing at the mirror, and a portal
surface the eye's place cannot see is never looked through. Brush models and sprites are
always drawn; a material that moves its vertices is held to the eye's place alone.

**Materials from scripts (46).** A 46 map's surfaces name a material, and a material is either a
picture of that name or a definition in one of the game's script files (`scripts/*.shader`): up
to eight stages, each a picture (or an animation, a video, the lightmap or plain white) with a
blend, a depth and alpha test, where its colour and alpha come from (the light, the vertex, the
entity, a wave, a constant), and how its texture coordinates are made and moved (scroll, scale,
rotate, stretch, turbulence, a matrix, the view's reflection); over the stages a sort class, a
cull side, deforms of the vertices (a wave, a bulge, a move, sprites facing the viewer), a sky's
far and near boxes with its cloud height, a fog's colour and depth, and the surface flags and
contents the map compiler read. `material.hpp` reads them into `Material` records, one
`MaterialBook` a game:

- **The text is read as the game reads it** (`material_lex.hpp`): comments cut, words apart at
  any byte up to a space, a quoted run one word, a value read only from the rest of its line.
  Scripts are taken in the order the game lists them. Of several definitions of one name, a
  script's opening definition is found first (the earliest listed script's), then any other (the
  latest listed script's first); the rest are counted as `shadowed`. A name is matched in any
  letter case up to its first dot.
- **A definition that cannot be read is refused whole**, with the script, the line and the reason
  (an unknown word, a picture the files do not hold, a ninth stage, a material with no stage that
  is neither a sky nor a fog), and its name is drawn as the default material. What is merely odd
  (an unknown blend factor, a fourth deform, a texture move short of a number) is kept with a
  note.
- **The finish** settles what the words leave open: the sort class from the blend and the depth
  write, the colour source from the blend, each layer's coordinates, a fog pass for surfaces in
  fog, and the first two stages joined into ONE PASS of two layers when the second multiplies or
  adds onto the first with the same tests and sources (a lightmapped wall: its picture times its
  lightmap). `MaterialOptions` turns the join off, or the adding join alone.
- **A name with no script** is its picture under the lighting its surface asks for
  (`plain_material`: by the lightmap, by the vertex colours, by the light grid, flat for 2D).
- **As text**: `material_text` prints a material as fixed lines, every number at nine digits, so
  two readings are held to each other by a diff. `ge tool bsp -- material <script>...
  [--name=<material>] [--pictures=<list>] [--out=<file>]` reads scripts off disk and answers the
  counts, one material, or every material's text.

A game's own book comes from its files (`games/shooters_edge/classic/content/materials.hpp`'s
`open_materials`): the scripts as `files_as_listed` orders them (the zip searched first first,
each zip's files in its own order), a picture there when the files hold it (a `.tga` name also as
its `.jpg`), a video when its file starts as one. The `q3-shaders` lab reads a game folder's
whole set and counts it: materials kept and refused with the reasons, stages a material, sort
classes, what the stages ask of a renderer, and what answers each material name the folder's maps
use.

**Drawn by its materials, the classic picture (46).** `app/material_scene.hpp` works out on the
CPU everything a renderer needs to draw a 46 map the way the game's own renderer drew it, in
display space at eight bits a channel, and `app/material_draw.hpp` draws it on the GPU, a draw
a stage:

- **Pictures** are kept as that renderer kept them: a side that is no power of two is brought
  down to one, the texture-detail setting halves a picture whose material allows it, and the
  smaller levels are a 2 × 2 box of the last, sums shifted down. A level is filtered within
  itself and the nearest level is taken, never a blend of two.
- **The map's light is stored dark**: lightmap texels and vertex colours are shifted up a bit
  (a channel past 255 brings all three down together, so the hue holds), a material's plain
  white is half, and the finished frame is doubled (`display_frame`).
- **Runs** are the map's surfaces grouped by texture, lightmap page, fog volume and brush model,
  in the order they are drawn: by the material's sort number, then by where a texture and page
  pair is first used. A triangle mesh is lit by its vertices whatever page it names.
- **A stage on a frame** is a record a vertex shader applies (`fill_stage`): the colour rule as
  an add, a sign and a scale on the vertex colour, the alpha rule, each layer's coordinates and
  their moves, and up to three deforms. Waves are read off 1024-step tables by a dropped
  fraction, and a value becomes a colour byte by dropping its fraction too.
- **The sky** is a box round the eye at the far plane, each face drawn only over the part the
  sky's polygons cover, then the material's stages as cloud layers on a dome. The layers hang as
  far off as the view reaches (`app/view_reach.hpp`), which a layer that ripples by place and the
  air's fog over the sky read. A sun or a moon the sky's material names is a square facing the eye
  (`sun_quad`), a fifth of its distance to each side, drawn straight after the sky.
- **Fog** is a volume with a colour and a depth at which it hides everything: a surface lying in
  one is covered, after its stages, by the fog's colour through a 256 × 32 fog picture (across,
  how deep the eye looks into the fog; down, how much of the sight line lies under the fog's
  surface), and a blended stage fades by the same measure at each vertex.
- **The lights that move** (`app/material_light.hpp`: a rocket's glow, a shot's flash, a
  power-up's shine) are one more draw over a run after its stages and before its fog, for each
  light its surfaces hold: a round blob of light (16 × 16, falling off with the square of the
  distance from its middle) looked down on from above whatever way the surface faces, across
  by a vertex's x and y from the light over its radius, as strong as the vertex's height from
  the light allows (whole within half the radius, nothing at the radius), times the light's
  colour, multiplied into the frame and added to it at the surface's own depth. Which surfaces
  hold a light is the game's own rule, kept because it shows: the lights go down the map's
  tree, a surface is asked by the first leaf of the view that marks it (so a light can miss a
  large face it stands beside), and what a surface held on an earlier frame stays until a leaf
  with a light asks again (`LightMemory`, kept in the draw from frame to frame). A brush model's
  surfaces all hold the lights that reach its box, and are asked about the frame's first light
  alone. Materials that sort later than opaque take none; a sky and a material marked so by
  its script take none either. A model that is not the map takes no blob: the lights add to
  its own light instead (`grid_light.hpp`'s `entity_light`: 16 levels of the light's colour at
  its radius, more by the square of how near it stands).
- **Sprites**: a sprite material's four-cornered faces are rebuilt each frame, turned whole to
  the eye or pivoted about their long axis.
- **A brush model** (a door, a lift) is drawn where the view places it (`PlacedModel`: an origin
  and three angles), and the world always in place. Everything a stage works out stays in the
  model's own space (the eye, the fog's measures and the sprites' axes are turned into it), so a
  turned door's shine and waves turn with it. Of two models' surfaces of one material the
  earlier-listed model's are drawn first, and the world's last.
- **Portals and mirrors** (`app/material_portal.hpp`): a surface whose material sorts as a portal
  shows another view when a game stands something at it (`PortalPlace`, within 64 units of its
  plane): nothing more than a place makes it a mirror, a camera elsewhere in the map makes it a
  window onto what the camera sees (held at a roll, swaying 4 degrees either side of it, or
  spinning). A frame looks through one surface, the first in drawing order that is in the
  picture, faces the eye and, for a camera, lies within the material's portal range. The eye is
  carried from the surface's frame to the camera's (a mirror's is the surface's own with its
  normal turned about, so the view is left-handed and its faces are culled the other way), that
  view is drawn first with everything behind the camera's plane cut away, and the frame's own
  picture is drawn over it with a fresh depth buffer, the portal's material blending over what
  lies behind it.

The `q3-look` lab draws a map from set eyes and, given a folder of the game's own frames from the
same eyes, scores each view by the share of pixels within 4 and within 16 levels, with the two
frames and a map of where they part side by side; `--models=1` stands every brush model where its
entity rests, and every `misc_portal_surface` of the map is stood as the game stands it (a
mirror, or the camera it targets). Not drawn yet: a view through a portal seen in another
portal's view, the light grid on what moves.

Left to M18b: a picture of a map from the command line.

**One picture a surface, the modern look (46).** At quality 1 to 10 a 46 map goes through the
same renderer as every other family (`app/draw_data.hpp`'s scene, `app/bsp_draw.hpp`), which
draws one picture a surface under its own light, so `material_face.hpp` reads each material once
and answers what such a renderer asks (`material_pictures`, behind the content layer's
`map_textures`):

- **Its picture**: the first stage that paints the surface itself (a picture file laid by the
  surface's own coordinates). Later stages that lay a still picture over it by alpha, or multiply
  one in, are made part of the one picture (a wall's face over a fire seen through its holes),
  sized by the first layer that does not move. A sky gives the picture its colours are read from
  (its box's top, else its cloud layers laid as its stages blend them).
- **Solid, cut, a window or hidden**: an alpha test cuts the picture; a first stage blended by
  its alpha with nothing opaque under it is a window (a pane by its alpha's mean, a grate cut by
  it); a material that only adds light to the frame, a decal, a fog's drifting cloud and one the
  map says is not drawn are hidden. The map's own mark on a texture decides first: a clip or a
  hint has a script with no stage, which reads as no material at all, and the map still says it
  is never drawn.
- **Its light**: the map's lightmap, the vertices' colours, or none (drawn as painted). The
  scene keeps a 46 map's lightmap pages whole in its light atlas, and gives every triangle lit by
  its vertices a 4 × 4 block of luxels there with its corners' colours at three cells' middles
  and the plane through them carried to the rim, so one filtered read lights both kinds. The
  stored light is shifted up a bit with its hue kept, as at quality 0: an atlas texel of 255 is
  twice the painted colour.
- **Its glow**: a later stage that adds a still picture marks where the face lights itself.

**What one picture cannot show is played over the frame** (`app/material_over.hpp`): the
classic picture's own stages (`app/material_draw.hpp`), drawn INTO the modern frame after its
surfaces, tested against their depth, each stage's colour turned into light at the frame's
white so the bloom and the tone curve take it as they take everything else.
`textures_played_over` says which stages of which textures, and `material_pictures(...,
light_played)` makes the frame's own pictures without what is played, so that light is in the
frame once.

- **A surface with no picture, whole**: a flame, a beam, a teleporter's glow, a decal over a
  wall, a tint multiplied into what is behind, a plain colour (`played_over`).
- **A pictured surface's light**: the later stages that add to the finished face (a lamp's glow
  that pulses, an energy scrolling over a pad, a shine), a bit a stage (`light_stages`).
- **Light under a face with holes, whole** (`light_under`): a material that adds light BEFORE
  the cutout or window that paints it (a swirl behind a teleporter's turning rings, a glow under
  a grate) cannot be one picture; the face is left out and every stage is played.
- **Fog volumes**: the classic fog pass over the frame's surfaces inside a volume, as light at
  the frame's white.
- **A mesh's blend, exact**: an effect's, a figure's or an item's stage that lays its colour over
  what is there by its alpha, or adds it, reads the frame as it stood before the first such
  stage (`MaterialDraw::under`, copied once a frame between two parts of the pass) and gives the
  light that comes to the display blend the classic picture makes, so smoke over a dark wall is
  as faint as there and light added to a lit wall as bright. A layer drawn after the copy counts
  in light as it stands.
- **The map's own sky and sun**: its far box and cloud layers at the far plane, where the
  frame's surfaces left the depth clear, in place of the engine's picked sky; the sun stands
  where the sky's material says (`map_sun`), the light the lightmaps were worked out under.
- **Portals and mirrors** (`looked_through`): the surface is a hole in the frame's own picture.
  The frame's renderer draws the map once more from the eye the portal gives, cut at its plane
  (`app/bsp_views.hpp`'s `BspPortal`; `over_portal`, `portal_frame`), the stages are played over
  that view too, and the surface shows the view pixel for pixel before its own stages.

- **Behind the sky** (`app/sky_behind.hpp`): where the game sets a far land behind the sky
  (`SkyScene`), the map is drawn once more from the scene's own eye, turned as the frame's is, in
  the scene's own fog, with the stages and the sky played over that view; it shows where the
  frame has no surface, and a peak or a chimney that rises through the sky's faces shows past them
  (in the frame's own view alone: `vs_modern_of` in `app/bsp.wgsl`). Under a flat fog that hides some of the sky the empty pixels start as the
  fog's colour, since a sky whose stages only add light gives way to it. A map that stands under
  the engine's sky (`SkyBehindRoom::engine_sky`) has that sky in the far land's own view, past the
  land, and the frame draws none of its own. The fog there hides 55 % of that sky at most, and the
  map's towers and chimneys rise past the sky's faces whole (`Options::sky_behind`).

The frame's passes for it, in order: `bsp.portal`, `sky.behind` and `material.over.scene` (the
far land's view, only where there is one and the sky is in sight), `bsp.portal` and
`material.over.portal` (a portal's view, only when one is in sight), the frame's own surfaces and
sky, `sky.behind`, then `material.over`. Not carried
over: a stage that moves on a pictured face (the face is still), deforms on a pictured face, a
shine that a later stage multiplies, a view through a portal's view, a portal view's
see-through faces, and the engine's lights on a surface played whole (it is lit as at quality
0). The `q3-look` lab's `--modern=1` draws each view both ways, side by side, with the two
pictures' mean levels; `--over=0`, `--own-sky=0` and `--through=0` turn the parts off.

**In the game's window** (`games/shooters_edge/client/world/world_materials.hpp`) a 46 map comes to the
world's frame by its materials; a map of another family answers null there and is drawn as
before. The materials are read with the world, on the loader's thread, for the look in force
(`read_materials`), and the world is asked for again when `r_quality` crosses between 0 and the
rest (`world_reads_differ`).

- **Quality 0**: the whole frame is the classic picture at the surface's size, copied into the
  window's surface as the display showed it (`app/material_show.hpp`: a doubling for each of
  the look's display bits, stopped at the top, then the player's `gamma`), with the 2D drawn
  over it. Nothing of the modern frame is drawn under it, so a surface of the picture's own
  size holds the picture's own bytes.
- **Quality 1 to 10**: the frame is the world's own, with `bsp.portal`, `material.over.portal`
  and `material.over` among its passes. Where the map has a sky of its own the engine's sky,
  far land, cloud and veil are left out, since the map's sky is played at the far plane.
- **Doors, lifts and portal cameras** stand where their entities put them at rest
  (`games/shooters_edge/classic/app/q3_map_places.hpp`) until a game moves them.

The `se-q3-world` lab draws a map through `create_world_draw` and `draw_world` in both looks,
and with `--orig` holds the classic picture to the game's own frames as `q3-look` does: from the
same eighteen eyes of six stock maps the two hold the same share of pixels within 4 levels,
but for a closed door in view (the game's frames were taken with its doors left out).

## Building a map from a plan or a drawing

`kits/bsp/compile/` compiles a level written as an architect draws one into a version 29
map, so a player, a modder or an agent builds a map for a game on the classic brush maps from a
text plan or an SVG floor plan, with the game's player CLI alone:

```sh
secli map build keeps.plan --textures=<the game folder>   # keeps.bsp beside it
secli map plan floor.svg                                  # the plan a drawing reads as
```

**The plan** (`plan.hpp`, every statement in its header) starts from one block of solid: rooms are
carved out of it (a box, or any simple polygon split into convex pieces), solids, walls, stairs
and ramps are added back, liquids fill pools, and entities stand where they are put. What a carve
exposes takes the carve's textures, so a room's floor, walls and ceiling are its own; a sky
ceiling opens the room a slab higher and lays a sky brush there. `symmetry rotate=` or `mirror-`
repeats everything turned or mirrored for a team map, and `once` keeps a centre piece single. A
fault names its line and what to write instead. Because the block encloses every room, a plan
cannot leak.

**The drawing** (`svg.hpp`): any SVG editor draws the plan from above; each shape carries what it
is in a `data-ge` attribute (`data-ge="room hall z=0..192"` on a rect or polygon, `wall` on a
line or polyline whose stroke width is its thickness, entities on circles), `data-ge-scale` on the
root says map units a drawing unit, and y is flipped so up on the page is north.

**The compile** (`compile.hpp`), in the order it runs:

| Step | What it does |
| --- | --- |
| Pieces | Each brush's sides as windings; contents from the texture (`*` liquids, `sky`, `clip`, `trigger`) |
| Tree | Split by the pieces' own sides until every side is used (drawn sides first, axial only while many pieces remain, scored by cuts and balance); a leaf takes the strongest contents in it |
| Portals | Between leaves, the outside a leaf of its own |
| Seal | Flood from every point entity; a leaf of air that reaches the outside is a leak, refused with the way from the entity to the gap (`--leak=<file>` writes it as points); air nothing reaches is filled |
| Faces | From the portals between solid and air (liquids both ways), textured by the brush side on that plane, merged when coplanar and convex, cut at 240 texels |
| Hulls | The player's and the large box's: each brush bevelled with axial sides and grown by the box, its own tree folded into clip nodes |
| Light | A luxel every 16 texels lit by each light entity's falloff and angle, the sun through sky faces (`_sunlight`, `_sun_mangle`), the world's minimum light; styles up to four |
| Write | The fifteen lumps, the limits checked, no visibility yet (every leaf sees every leaf) |

**The pictures** (`library.hpp`) are named by the plan and taken at build time from the maps in
the player's own folder (its packs first, then loose maps), so a plan in the tree carries no
picture of anyone's; with no folder each texture gets a pattern of its own colour.

Shooter's Edge's first map built this way is `games/shooters_edge/content/maps/keeps.plan`, The
Keeps, a four-against-four map. The `map-build` lab compiles a sample plan and shows it from above,
from its starts with its own pictures and lightmaps, and a leak refused with its way out.

Left: the visibility (PVS) from the portals, T-junctions mended, and the version 38 writer.

## The map SDK: maps as Python scripts

An agent writes a map as a **Python script** and the engine builds it. The script is the map's
source: it reads like instructions ("a room here, a hall into the atrium, the wing mirrored"),
runs in a moment with nothing to compile, and is changed by editing a line and running it again.
The split:

| Part | Where | What it does |
| --- | --- | --- |
| The SDK | `tools/mapsdk/mapsdk/` (Python, standard library only) | Makes and changes brushes, entities and the intent; writes `.map` text and `.intent` |
| `ge map import` | `kits/bsp/compile/import.hpp` | Any built map (29, BSP2, 38, 46) back to `.map` text: the common format |
| `ge map export` | `kits/bsp/compile/map_text.hpp` + the compiler above | `.map` text (or a plan) to a version 29 map (tree, seal, hulls, light) or, with `--version=38`, a 38 map that keeps its brushes |

```python
from mapsdk import Map
m = Map("Two Rooms", textures={"floor": "floor", "wall": "wall"})
m.room((0, 0, 0), (512, 512, 192)).room((640, 0, 0), (1152, 512, 192))
m.hall((512, 192, 0), (640, 320, 128), "x")     # a closed way, open into both rooms
m.spawn((64, 64, 24)); m.light((256, 256, 160))
m.area("west", (0, 0, 0), (512, 512, 192), "fight")
m.build("two_rooms.map")                         # two_rooms.bsp beside it, or the leak's place
```

**Making** (each returns the map, so calls chain; an entity call returns the entity): `box`,
`room` (air closed by six slabs), `carve` (air cut out of every brush there, the new faces textured
like the wall they pass through), `hall` (a room open at both ends through the walls it meets),
`pit` (a sunk room open through the floor, with its liquid), `stairs`, `liquid`, `entity`, `light`,
`spawn`, `item`, `brush_entity`. **The intent**: `modes`, `area`, `trick`, written to the
`.intent` the `map-overview` and `map-intent` labs read (the `map-design` skill). **Whole maps**: `move`, `mirror`, `turn` (quarter turns), `cut` (a box
kept and sealed, so a piece of a map builds on its own), `merge` (another map added, its clashing
names numbered), `retexture`, `copy`; `Map.load` reads any `.map` and its `.intent`, and
`Map.import_bsp` runs `ge map import` first, so a proven map's room is cut out and merged into a
new one.

**The common format** is the map editors' `.map` text in its 220 form: every side's three
points, its texture and its projection as two axes with their offsets. The engine reads the
classic form and the 220 form and always writes the 220 form, and so does the SDK. Importing a
version 38 or 46 map gives back its own brushes (the families keep them); a version 29 or BSP2
map keeps none, so its tree's solid cells become brushes, joined where a subtree is one contents,
and each side's texture and projection are taken from the drawn face on that plane.

**Building** a script's map runs `ge map export`, which compiles it as a plan is compiled; a leak
comes back as the error with the entity, the gap and the way through it. `make mapsdk-check` runs
the SDK's tests, the example's real build among them when a `ge` is built;
`tools/mapsdk/examples/crossfire.py` is a small duel map that shows most of it.

Python here is the same exception as the Blender builders: an offline source run by an agent or
`ge`, its output (`.map` text and the built map) read by the engine in C++, never run in a game.

**Version 38** (`--version=38`, `Map.build(..., version=38)`): the same tree, faces and light in the
family's lumps (`write38.cpp`), with the brushes kept (axial bevels added) for the box sweep, clip
brushes that only stop bodies, RGB light, one cluster and no hulls; texture names are written as
they stand, for the game to find. Rooms imported from both families merge into one map this way.

Left: a version 29 import's cells kept as fewer, larger brushes.

## Cloning a classic map

A classic map's STRUCTURE can be carried into the room format: where its solid space is, its
faces' planes and how each texture is laid on them, its moving parts and its entities. Its
TEXTURES cannot: they are someone else's pictures. The cloner (`rooms/clone.hpp`, M32f) therefore
takes every texture's place from a TEXTURE MAP an agent has approved, and never decides one
itself. The loop has an agent in the middle:

1. `labs bsp --pak=<pack> --map=<map> --textures-out=<dir>` writes the map's textures as PNGs
   to a directory outside the tree, with `textures.txt` naming each.
2. The texture matcher (`ge texture match <dir>`, M31) proposes a procedural recipe for each and
   writes `<dir>/textures.texmap` with its scores and comparison pictures.
3. The agent judges each match, turns the recipe's knobs, re-runs the matcher, and pins the lines
   it approves (`# pin`; the matcher never rewrites a pinned line).
4. `labs clone --pak=<pack> --map=<map> --texmap=<dir>` clones the map with that texture map.

A texture the map does not name stops the clone, naming it, unless placeholders are asked for
(drawn plain, and listed). The only thing read from a texture's pixels is its mean colour, the
flat colour a far face is drawn in. No pixel of a source map is ever written into a level, the
tree or a lab's output that is kept.

The texture map is plain text, one line a texture:

```
texture <name in the map> <recipe reference...>     # brick_wall seed=3 tint=#8a5a40
liquid <name> <water|slime|lava|teleport> [<recipe reference...>]
sky <name> [<recipe reference...>]
surface <name> <surface reference...>               # grass meadow height=0.6
```

A `#` starts a comment only at a line's start or after a space, so a recipe's `tint=#rrggbb`
stays whole; a line of any other kind is the matcher's own and is passed over.

### What the format grows (M32e)

Rooms describe empty space; a classic map describes solid space. The room format therefore
gains a second kind of geometry beside its rooms:

- **Brushes**: a convex solid as a list of planes. Each face carries a material and a texture
  projection (two axes and offsets in the face's plane, so a texture lies exactly as it did).
  Brushes can stand alone or within a room.
- **Contents**: what a brush is made of: solid, water, slime, lava, sky, clip (stops a body,
  never drawn) or trigger (neither drawn nor met: a volume an entity acts on). A liquid brush
  is a volume the water and liquid systems (M24, M30) take over.
- **Brush groups**: brushes that move or act together. A door, a button or a trigger volume is a
  group, named by the entity that owns it.
- **Entities**: a class and its key/value pairs, standing at a point or owning a brush group.
  The format keeps them as data. The classic gameplay classes run on M32g's step.
- **Surface replacements**: a material may name a procedural surface (tall grass, short grass,
  moss) drawn in place of its texture. The cloner offers a table from texture names to
  replacements. A surface that starts with `grass` is grass: its floors grow a cover of the
  recipe after it (`kits/rooms/grass.hpp`, `docs/grass.md` § Cover).

Brushes are built into faces at load: each brush's faces are cut by its own planes, and the
parts that lie inside another solid brush are removed (constructive solid geometry, the same
bits on every machine). The mover's world is built from the same faces.

### The clone (M32f)

- **Solid space** comes from the map's tree: each path to a solid leaf bounds a convex cell
  (its planes, clamped to the model's bounds a unit out), and the cell becomes a brush. Each face
  a drawn surface lies on takes that surface's texture and its projection, recovered from the
  surface's largest triangle; a face no surface lies on (one buried in the map's outside) is
  hidden.
- **Merging** (`--merge`, on by default): two brushes of one contents and group that touch face
  to face become one when their union is convex and every plane they share looks the same
  (`rooms::merge_brushes`, which any level can use). A tree's cells are mostly cut so that a pair
  has a dent, so a cloned map loses 6 to 10 percent of its brushes this way; joining three or
  more pieces at once is still to come.
- **Brush models** (doors, buttons, platforms, trains) become brush groups (`model_<n>`) the
  same way, each from its own tree; a `trigger_` entity's model becomes TRIGGER volumes, which
  are neither drawn nor met.
- **Liquids and sky**: water, slime and lava leaves become liquid brushes, and sky leaves sky.
- **Entities** come across with their keys. A brush entity's `model` becomes its group,
  `origin` is written in metres in the engine's frame, and `angle` becomes `heading` (degrees
  clockwise from +z). Other keys keep the map's units for now; M32g reads them.
- **Smoothing** (`--smooth=1`): every face is marked smooth, so neighbours less than about 53
  degrees apart are shaded as one curve (a faceted arch looks round) and right angles stay sharp.
  Replacing such a run of faces with curved geometry is `round_curves` (below).
- **Units**: map units become metres through `bsp::to_engine` (z up becomes y up).

The `clone` lab clones each map given (`--pak`, `--map`, `--texmap`) and draws it beside the
original from the same eyes. Then, at every start, it puts a body down on the original's floor
there (the highest level face under its footprint) in the clone's mover world and checks that it
stands on that floor. It reports the cells, merges, brushes, faces, hidden faces, groups,
entities, bytes and times. `--write=<dir>` (outside the tree) keeps the clone as `.gelv` and
`.gelv.txt`. Without a pack it clones the bsp plugin's fixture, which is what `make
labs-smoke` runs. It also counts each clone's movers by kind, its triggers and the groups whose
classname nothing moves yet.

### Arches and pillars drawn round (`rooms/curves.hpp`)

A level of convex brushes can only facet a curve. `find_curves` finds the runs of faces that
stand for one: visible solid faces with edges on one line (within 2 cm, overlapping or end to end,
so an arch built of staggered slices still links), joined into flat patches, then patches creased
3 to 50 degrees apart along one axis, all bending one way. A run is CONVEX (the solid inside the
bend: a pillar, a rounded corner, the top of an arch ring) or CONCAVE (the open side inside: an
arch's soffit, a vault). Two tests keep flat walls out. A facet of a curve of radius r between turns
a and b is r (tan a/2 + tan b/2) wide, so a patch whose width implies a radius 1.6 times off the
run's median is dropped (the wall a chamfer turns off, the straight a vault springs from). The rest
is fitted with the circle its planes are tangent to (least squares in the plane square to the
axis), and kept only when every plane lies within 15 percent of that radius, the radius is 0.1 to
12 m, it turns through at least three normals, and its normals follow one another round with at
most one open side. A facet the walk or the width test missed (cut off from its neighbours by another
brush, as the inside of a pipe's mouth is) joins the run when its plane is square to the axis,
tangent to the fitted circle on the run's side, and lies within the run's length and near the
circle; the circle is then fitted again. Each `Curve` carries its axis, centre, radius, sweep, length, facets and faces.

`round_curves` draws them round. Each triangle of a curve's faces is cut where the curve turns
through a multiple of `segment_deg` (7.5 by default; one grid a curve, so neighbouring triangles
cut at the same angles and never crack), every corner is moved onto the cylinder and shaded with its normal. A convex curve is drawn on
the circle through the facets' corners, so a pillar still covers the hole its floor and ceiling
leave for it; a concave one on the circle its facets touch, so a soffit or a pipe's inside moves
out into the open and never into the solid behind it. Where a moved edge leaves the flat face
beside it (a pillar's cap, a ring's front), a strip fills the gap between the old edge and the
new one. Only the drawn mesh changes: a body still
meets the facets. `BrushMesh::face` names each triangle's face, which is how the rounding finds
them.

On the shareware maps it finds the octagonal pillars, the rounded wall corners and arch rings
(4 to 30 runs a map, about 20 ms each); the `clone` lab counts them by kind (`curves` table),
and its `-curves` picture draws the ones with the most facets close up: the map, the clone with
each curve painted, and the clone drawn round. An ornate arch whose slices do not meet on one
line within 2 cm is still missed; a pass that groups facets tangent to one circle without a
shared edge would find it.

### Movers (M32g)

`rooms::build_movers` reads a level's brush entities into moving parts, and `rooms::step_movers`
steps them as a pure function of the level, the bodies and the steps (`movers.hpp` states every
key and default). Keys are in metres, metres a second and seconds; the cloner converts a classic
map's `speed`, `lip` and `height`.

- **Doors** (`func_door`) slide along `heading` by their own size less `lip`. They wait, then
  come back. A door with no name opens when touched; a named one waits to be fired. Doors that
  touch each other move as one, and a closing door that meets a body goes back open.
- **Plats** (`func_plat`) rest lowered and rise when a body stands on or touches them. They stay
  up while ridden, then go back down.
- **Buttons** (`func_button`) are pressed in by a touch. They fire their `target` and come back
  out.
- **Trains** (`func_train`) run their `path_corner` chain, looping, and wait at each corner for
  that corner's `wait`.
- **Triggers** (`trigger_multiple`, `trigger_once`) fire their `target` when a body is inside.

The world a body meets (`movers_world`) is the still level plus each mover's brushes built
alone, swept at its offset. A hit on a mover reports its solid number and velocity, so a rider
is carried (`move::carry`). Secret doors, walls that appear or vanish, teleporters, counters,
relays, `killtarget`, delays and messages are still to come. The `rooms` lab's `vault-door`
shot shows the vault's trigger opening its door as a walker comes up to it.

## Map packs

A MAP PACK is one archive beside a map that holds the map and everything it needs, so a map is one
file to hand on (`engine/vfs/map_pack.hpp`, M76). `maps/2forts5.pak` stands beside where
`maps/2forts5.bsp` would be, and its entries are pathed from the game folder, not from the pack:

```
maps/2forts5.pak
  maps/2forts5.bsp
  maps/2forts5.lit
  sound/ambience/wind.wav
  progs/flag.mdl
```

- **Any archive the engine reads.** The pack's kind is told from its first bytes, never its name:
  a pack archive or a zip (`.pak`, `.pk3`, `.pkz`, `.zip`) is mounted as it is; a 7z, RAR or LHA
  archive or a tar is unpacked whole into memory; gzip, zstd, xz or bzip2 around one is peeled
  first (`.tar.gz`), and around a bare map it is the map alone, packed (`maps/2forts5.gz`).
  `kMapPackEndings` lists the endings looked for, the first first.
- **Opened with its map, in every game.** A game folder mounts no map pack; the shooter kit's
  slot (`genres/shooter/map_pack_slot.hpp`, which any shooter game's files call; the classic search
  path, `games/shooters_edge/classic/content/files.hpp`, does) opens one when a map's file is asked
  for and nothing mounted holds it, and keeps one open at a time. While it is open, a name nothing
  mounted holds is read from it, so the calls that already look for a map's sounds, models, sky
  and light find them. `peek_file` reads a map out of its pack without opening it (a list of
  titles), and `map_names` lists a pack's map.
- **Under the game, never over it.** A pack fills in what the game lacks and replaces nothing a
  player has: a pack's own copy of a file the game mounts is never read. An archive in the maps
  folder that does not hold `maps/<its name>.bsp` is not a map pack and is left alone.
- **Inside another archive too.** One archive can carry many maps' packs: `maps.pak` holding
  `maps/2forts5.pak`, or `2forts5.pak` in its top folder. A map's pack is looked for beside the
  map among the mounted files (a loose file or an archive's entry), then in the top folder of a
  mounted archive, then on disk in the game folder (a pack written since the mount); a candidate
  that does not hold the map is passed over. Wherever it lay, the pack is named
  `maps/<name>.<ending>`, and a server hands it on under that name.
- **Whole on its own.** Two maps that share a sound each carry a copy. That costs disk and buys a
  map that is one file.

**Archives inside archives** are the engine's, for every file of every game
(`engine/vfs/search.hpp`): a mounted archive mounts the archives in its own top folder (`.pak`,
`.pk3`, `.pkz`) over itself, as a game folder mounts its own, four deep at most. A whole game
ships as one file (`all.pak` holding `pak0.pak`, `pak1.pak` and `maps.pak`), and every file inside
is found by its plain name. The one inner archive not mounted is a map's pack (named for a map it
carries), which waits for its map as above.

**What a map needs** (`kits/bsp/map_needs.hpp`) is read off the map alone: its entities' sound
keys, the world's music, any other key whose value ends like a sound, a model or a picture (a
mod's entities name files under keys of their own), the sky box's six sides, a 38 map's wall
textures and the pictures standing in for pixels a 29 map does not carry, and the files beside the
map (its coloured light, entity file, place names, notes). What a game's logic loads by itself is
not in the map and is not followed. A 46 map's materials are named by scripts, so building its pack
(`classic/content/map_pack_build.hpp`) follows each name its surfaces and fog volumes give to the
script that defines it and every picture that definition draws (its stages, its sky box), or, with
no definition, to the plain picture of that name.

**Building one** (`classic/content/map_pack_build.hpp`, `secli map pack`): each need is PACKED
when it is a loose file in a game folder (or comes out of the map's own pack, packed again),
INSTALLED when an archive the game mounted holds it (the game's own packs and a mod's are every
player's already, and not ours to hand on), and MISSING when no place holds it. The pack is a
pack archive while every path fits its 55 bytes, a zip of stored entries (`.pk3`) past that,
written whole and renamed in; the same files give the same bytes on every platform. A game whose
every pack is a zip (Quake III Arena) always gets a `.pk3`, so a player of the original game can
mount it too.

```sh
secli map pack 2forts5 --dry-run     # the plan: packed, installed, missing
secli map pack 2forts5               # maps/2forts5.pak written beside the map
secli map pack --all --remove-loose  # every loose map packed, the loose files the packs took deleted
```

`--remove-loose` with one map deletes only the map's own loose files (itself and the files beside
it): a sound it shares may be another loose map's too. With `--all` every loose map is packed, so
every file a pack took goes, and nothing is deleted when any map failed to pack.

**Over the network.** A server reads a map out of its pack as it reads any file, so a client that
knows nothing of packs is sent the map, then each sound and model it lacks, one by one: nothing
changes for it. Only our own client is told the pack's name, and fetches that one file in place of
them all, from the server's web address first, then the channel:

| Game | How the pack is named | Who reads it |
| --- | --- | --- |
| QuakeWorld | the server info key `*mappack` (`maps/2forts5.pak`) | our client; any other client ignores a key it does not know |
| Quake II | the stuffed line `mappack <path>` before `precache` | sent only to a client that agreed bit 32768 of the ge set (`net/ge_ext.hpp`) |
| Quake III Arena | the system info's `sv_mapPack` (`maps/q3ctfx.pk3`), the pack listed among the level's packs under an alias, `baseq3/maps-q3ctfx` | every client fetches the alias; ours, told the path, keeps it beside the map |

Quake III Arena fetches nothing but whole packs, so its server lists a zip map pack among the
packs the level needs under an ALIAS in the game folder's top (`<folder>/maps-<name>`,
`games/q3/net/q3_packs.hpp`): a client of the original game fetches it and mounts it as a pack of its own
(`maps-` sorts before the game's `pak`, so the game's files still win), which is what the loose
files are to the other games' stock clients. Our client, told the pack's path (`sv_mapPack`), keeps
the same bytes as `maps/<name>.pk3` beside the map instead, where it is opened with that map alone,
and counts the pack it holds there among its own, so it is not fetched again. A map pack of any
other kind than a zip is played by the server and not offered.

While a map is read out of its pack, its materials come with it (`classic/content/materials.hpp`):
the pack's scripts are read after every script the game lists, so a name the game defines keeps the
game's definition, and the pack's pictures count as there.

The client takes a pack only for a map it lacks and only when the pack is named after that map;
its files count as fetched, so none is asked for again, and the pack is kept as it came in
`maps/`. A pack that does not come, or does not read, costs nothing: the files are asked for one
by one. A server's download switches for maps gate the pack as they gate the map.

**Kept as a pack** (`cl_map_pack 1`, off by default; `classic/content/downloads.hpp`'s
`MapPackKeeper`): a map fetched file by file from a server with no pack is kept as
`maps/<name>.pak` in the player's folder: the map starts the pack and every file fetched after it
for that level joins it, the pack written whole again each time and opened at once. Players'
skins and figures are no map's and stay where they always went; so does a file the server said
comes out of an archive. Quake III Arena fetches no loose file, so there the setting has nothing
to keep.

**Carried by the map itself.** A map's file may carry its files as a zip on its end
(`maps/<name>.bsp`, the map's bytes and then a whole zip, each file pathed from the game folder):
one file a client that knows nothing of it still reads as the map. Read from the mounted files,
such a map becomes the pack open now (`appended_zip_at` in `engine/vfs/zip.hpp`,
`open_appended_map_pack`, `note_map_read` in `genres/shooter/map_pack_slot.hpp`), named as the
map's own file, so a server offers no second file for it.

## Map repositories

A server need not keep every map it can play. A MAP REPOSITORY (`genres/shooter/map_repo.hpp`,
for every shooter game) is a web address, or a GitHub repository, that holds maps by game folder;
the server fetches a map from it the first time the map is asked for and names the repository to
its players, so a server's library is as large as the repository and its disk holds only what it
has played.

**The layout.** Under the repository's address, `<game>` the game folder's name (`id1`, a mod's
`fortress`), a map is looked for in these shapes, the first found taken:

| Shape | Where | Kept as |
| --- | --- | --- |
| The map's pack | `<game>/maps/<name>.pak` or `.pk3` | that file |
| The map alone, or with its files on its end as a zip | `<game>/maps/<name>.bsp` | that file |
| A flat mirror's file (the folder `.` only) | `<name>.bsp`, `<name>.pk3` or `<name>.bsp.zip` at the address itself, every map side by side (`https://maps.quakeworld.nu/all/`) | `maps/<name>.bsp` (out of the zip), or the pk3 as the map's pack |
| A package folder | `<game>/package/<name>/...`, each file pathed from the game folder (`maps/<name>.bsp`, `sound/...`, `progs/...`) | the map's pack, built from them |

A package folder is listed first (a GitHub repository's tree; a plain web address has no listing,
so only the first two shapes), then its files are fetched several at once. Only the kinds of file
a map carries are taken (`kMapRepoKinds`), at plain paths, up to 2000 files and 512 MB a map; a
file the repository keeps in large file storage (a pointer where the file would be) is fetched
from its media address. Several repositories are tried in the order named.

**The address** (`read_map_repo`): `github:<owner>/<repo>[@<ref>][/<folder>]`, the repository's
page `https://github.com/<owner>/<repo>[/tree/<ref>[/<folder>]]`, or any `http://` or `https://`
address the game folders lie under (an Internet Archive item's download address is one;
`archive:<item>[/<folder>]` and the item's page `https://archive.org/details/<item>` are read as
it). No ref: the default branch.

**The folder** (`sv_map_repo_folder`). `<game>` is the game folder's own name unless the operator
names the folder the maps lie under in the repositories: `quake/fortress` for a repository that
keeps several games' maps under `quake/`, or `.` when `maps/` lies at the repository's top.

**On the server** (`sv_map_repo`, one or more addresses with spaces between; QuakeWorld's and
Quake II's servers, through `games/shooters_edge/net/map_repo_host.hpp`). A change to a map the server lacks (the console's `map`, the rotation, a passed `vote
map`, which is then taken for any plain name) starts the fetch; the match goes on meanwhile and
the players are told as it starts, every five seconds as it comes, and when the map is here, with
the repository's page for a person to get it himself. The file is kept in the game folder and the
change happens. A map no repository holds leaves the server where it is, said. Nothing is fetched
for a map the server has.

**The map list** (`genres/shooter/map_repo_index.hpp`). A repository may list the maps it offers in
`<game>/maps/index.txt`: one map a line, its name first, anything after it on the line passed
over, `#` a note. The server asks each repository's index once it runs and adds the maps it lacks
to its map list (`$com_maplist`, Quake II's `listmaps`, Quake III Arena's map list), so a player
sees what may be asked before anything is fetched. A repository without an index adds nothing.

**What the server keeps** (`sv_map_repo_keep`, in megabytes; 0, the default, no limit). Every file
a repository gave is listed in the game folder's `maps/map-repo-kept.txt` with the time it was
last played, renewed at each change to it. Once those files together pass the limit, the least
recently played are removed, never the one just fetched, and the players are told; the server's
own maps are never listed, so never removed.

**To the players.** QuakeWorld's server info names the game folder and the repositories
(`*maprepo`); Quake II's server tells a client that agreed map packs (`*ge_ext` bit 32768) in the
stuffed line `maprepo <game> <repositories>` before `precache`; Quake III Arena's system info names
them (`sv_mapRepo`), a key the original client sets as a setting and otherwise passes over. A Quake
III Arena player waiting on a change hears it in the game's own prints. Our
client, joining a map it lacks, asks the repositories itself before it asks the server anything
(`cl_map_repo`, on by default), keeps the one file and holds its files as fetched; with nothing
come it falls back to the server's pack and then its files one by one, as any client that knows
nothing of repositories does from the start: the server reads them out of what it kept.

```
// server.cfg of a Team Fortress server
sv_map_repo "github:FortressOne/map-repo"
```

**The player's own map sites** (`cl_map_sources`, each game its own list;
`games/shooters_edge/net/map_sites.hpp`). The last place a joining player's game looks, after the
server and the repositories it names: mirrors of the community's maps and the free builds of Quake's
own maps, each asked at its top (`.`), or, for an address with `%m` in it, once, with the map's name
in that place, the answer a pack, a zip with the map or the map. It serves two cases:

- A map he lacks and the server does not hand out: fetched and kept in the maps folder.
- A map the server plays in ANOTHER VERSION than his (a later release's maps are not the first
  release's). A site's copy is taken only when it is the server's version, any other is said and
  passed over; it is kept beside his own, which is never replaced and is read again once he leaves.
  When no site has it the player is told so and what he can do.

How each game tells a version:

| Game | The server's version is | Kept as | When nobody has it |
| --- | --- | --- | --- |
| QuakeWorld | one of the checksums its refusal names (`MapRepoOptions::accept`); the game joins again with it | `maps/versions/<name>.<checksum>.bsp` | the join ends in words |
| Quake II | the checksum among the level's settings, looked at before the level is entered (`q2_client_maps.cpp`) | the same | the join ends in words |
| Quake III Arena | the id of the pack the level lies in (`MapRepoOptions::accept_pack`; `gen3_remote_versions.hpp`) | `<pack>-v<id>.pk3` beside the game's packs, passed over except on a server that plays it | his own copy is played and he is told; with no copy the join ends |

**Free builds in the player's own textures** (`games/shooters_edge/classic/content/borrowed_textures.hpp`).
The free builds of Quake's maps carry the original texture names over flat colours. When the game
loads one, the pixels are taken by name and size from the maps inside the player's own packs, in
memory only: nothing is written and nothing of the packs is handed on. The upscaled textures then
apply as they do to the original map. A map that is not a stock one, or whose textures are its own,
is left as it is.
