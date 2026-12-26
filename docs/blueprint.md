# The blueprint: a small painted texture grown large

`engine/blueprint` (`ge::blueprint`, M127) takes a texture of 64 or 128 texels painted by hand in
the 1990s and gives back one 2 to 16 times larger with every map a modern surface needs: colour,
normal, height, occlusion, roughness, metal. It does not enlarge the pixels. It reads what the
picture is a picture OF (the shapes, the painter's light, how high each part stands, the materials),
keeps that as a blueprint, and draws the surface again at the new size from the blueprint.

It is a pure function of the texels: the same bytes on every compiler and OS, on the CPU, with
nothing to download. A game's owner decides whether to use it.

## Why not an upscaler

An upscaler, trained or not, answers "which pixels would lie between these". Three things go wrong
with that on a small painted texture:

- **The palette's dither is taken for detail**, so flat steel comes back as woven cloth.
- **The light is painted in.** A joint is dark because it is deep and a brick's upper edge is
  light because a lamp stood over it; a height map made from lightness turns a dark stain into a
  hole and a pale brick into a step.
- **The same speckle means different things.** Four grey texels are pits in stone, scuffs on steel,
  blades in grass. Enlarged, they are a blur in all three.

## The idea: learned to read by painting

Nobody has the large original of an old texture, with its heights and its materials, to learn from.
So the learning is turned round. A **painter** (C++, `engine/blueprint/painter`) invents surfaces as the
old artists made theirs: it lays out panels, bricks, planks, rocks, pipes, vents, rivets, lamps and
letters at 512 pixels, KNOWING the height, the material and the paint of every point; lights them
with a lamp from above; shrinks them to 64 texels and dithers them to a small palette. A small network,
the **reader**, is shown only the last picture and learns to say all that went before it. It has seen
no game's texture and no photograph, so its weights hold nobody's work.

At run time only the reader is used, in the engine's own C++, from `reader.weights` (a byte a weight)
built into the library.

## The way, step by step

| Step | File | What it does |
| --- | --- | --- |
| Colour | `colour.hpp` | sRGB to OKLab and back, by arithmetic alone (no transcendental) |
| The reading | `reader.hpp`, `volume.hpp` | A texel becomes 8 x 8 points: the colour as painted and lit, the painted light, height, roughness, metal; and, a texel at a time, how likely each material is. Drawn coarse to fine: each size says what the one before left out |
| Held to the source | `draw.hpp` | The colour is pulled back to the source as a whole, over about a texel, never texel by texel: a texel's own miss is dither or grain, and following it would bend the lines the reader has straightened. Only a texel far off its source, more than dither can be, is pulled back by itself: an edge drawn beside its place, or a lamp that lost its colour |
| Grain let go | `flow.hpp`, `dither.hpp` | What runs one way over some texels is a line; the rest is grain, short edges that each go their own way. Grain is not drawn but grown: there the drawing is softened, and what the source holds beyond it is left for the marks to take. How much of it there is is read from the quietest part of a place, so the lines crossing a panel are not counted as its grain, and beside a line it is held to that amount. On metal and glass what is painted is nearly all shape (`Habit::drawn`), so they keep their drawing. Neighbours that alternate by one palette step are averaged first: dither is no grain |
| Lines redrawn | `flow.hpp`, `draw.cpp` | The reader draws an edge as soft as it is unsure of its place. The colour is smoothed along each line (four texels each way where it runs straight, less the more it bends, so a pipe comes out straight and a ring round; what stands out of its line on both sides, a nail or a joint across it, is left). A line that is nearly upright or level is taken as exactly that, or the corners of a square lamp turn round. Where the smoothing moves a texel's mean colour it is undone: a lamp shorter than the smoothing's reach would be drawn out until it was brown. The colour is then pulled together across it, and each point is pushed away from the mean around it, never past the source's own texels nearby, so nothing rings. Only where the light steps: where it turns, as round a pipe, it stays as drawn, or the pipe comes out in bands. The bumps are left as read: pulled with the colour they came out further from the truth (0.33 for 0.48), and smoothed along its lines they were creased where two lines meet |
| Materials | `material.hpp` | The reading's materials and the texture's name together, a texel at a time: the name settles a doubt and does not turn a surface the reader is sure of. A red hue that holds over a place on metal is rust, unless it is purer than rust can be: that is a lamp, a button or a painted cross, drawn clean with no grain and its outline kept. A material is a row of numbers (`Habit`): how a flake breaks, how it is stretched along the fibres, how deep it lies, how rough it is, what wear does to a proud edge |
| Marks | `marks.hpp`, `strokes.hpp` | The grain redrawn at the new size as the material makes it: flakes with ragged crisp outlines, pits, scratches, blades of grass, each with its own height. None is given a hue the source has nowhere near it, so no chips of the opposite colour hang round a lamp |
| The maps | `draw.hpp`, `maps.hpp`, `picture.hpp` | Normals and occlusion from the height; roughness and metal; `Grown::proof` says how far the colour, shrunk back, is from its source |

**It repeats.** Every filter, search and noise wraps, the picture is laid out as often as the network's
step asks, and all those layouts are averaged, so a texture that tiled goes on tiling. Two tests hold
that: the reader read with the border moved to the middle gives the same bits (`blueprint_reader_test`),
and every map's step over the border is no larger than at the same place grown from inside
(`blueprint_grow_test`).

## Using it

```sh
ge texture grow wall.png --scale=8 --material=brick --out=build/textures
```

writes `wall_albedo.png`, `wall_normal.png`, `wall_orm.png` and `wall_height.png`, laid out as
`ge texture bake` writes its own ([`textures.md`](textures.md) § The maps). Without `--material` the
file's name is read (`GRASS1_2`, `metal5_4`), and a name that says nothing leaves it to the picture.

The classic games are enhanced by it alone: their walls, skies, liquids, skins, sprites and 2D
pictures ([`classic-enhance.md`](classic-enhance.md) § The texture enhancer).

In code: `planes_of` (`maps.hpp`) reads RGBA8, `grow` (`draw.hpp`) does the work, `pack` gives RGBA8
maps back. `GrowOptions::delight` takes the painted light out of the colour map, for a renderer
whose own light should draw the bumps.

**Not only walls.** `grow_picture` (`picture.hpp`) takes any picture, bytes to bytes:

- a side that does not repeat (a figure's skin, a sky's face, a menu's picture: `tiles_x`, `tiles_y`)
  is given a rim of its own last texels, so nothing comes in from the far side;
- see-through parts (`cut`): the colour beside them is carried under them first, so no fringe of a
  colour nobody saw is left, and the alpha is grown along its own outline (`grown_mask`);
- a mask of what shines gives a glow map: the grown colour where it shines, black elsewhere;
- `GrowOptions::drawn` says all of it is meant and none of it grain: lettering, icons and faces come
  out clean where a wall's grain would roughen them.

## Training the reader

Offline, in Python with PyTorch (`engine/blueprint/train`); no game and no build step runs it.

```sh
python3 engine/blueprint/train/train.py --out=~/blueprint-reader --minutes=300      # paints and trains
python3 engine/blueprint/train/train.py --out=~/blueprint-more --begin=~/blueprint-reader/last.pt   # a second run on it
python3 engine/blueprint/train/export.py ~/blueprint-more/last.pt engine/blueprint/reader.weights
GE_GOLDEN_WRITE=1 build/debug/tests/tests_blueprint --file=blueprint_grow_test    # the bytes changed: say why
```

- The painter's threads paint all the time, so hardly any texture is seen more than a few times.
- It learns by distance from the truth, which leaves the drawing soft where the picture is in doubt.
  A critic (a second network that learns to tell a painted surface from a read one) was tried for
  crispness and taken out: within 700 steps it had the reader comb every face with a fine pattern.
  Lines are sharpened by the redrawing step, and grain comes from the materials.
- `alike` in the log is how like the true slopes the read ones are (1 is the truth). A run whose
  `alike` stays near 0 is not learning bumps at all: stop it. `plain` is how far its colour is from
  the truth against plain enlarging. At a rate of 1.2e-3 it stayed at 1 through the first 1,700 steps
  while the bumps improved, and at 5e-4 and below it falls within minutes: the network has no
  normalisation, so a high rate shakes the colour more than it teaches it.
- A new kind of surface the reader should know is a new motif in the painter, then a new run.
  What such things have in common goes with it: walls of electronics were drawn a texel at a time, so
  the painter lays theirs on the texels nine times in ten, and the reader can be sure of an edge.

## The labs

| Lab | What it shows |
| --- | --- |
| `blueprint-truth` | Textures whose bumps are known: each library recipe painted small as an old texture was (lit, shrunk, dithered to a palette), grown back from that alone and held against the true normals. The number is the cosine between the two fields of slopes (1 is the truth), beside the plain way of taking lightness for height. `--files=a.png,b.png` draws the sheet for pictures kept outside the tree |

The library's recipes are another painter's work than the one the reader learnt from, so the number is a
fair exam. `tests/blueprint_grow_test.cpp` holds the bytes (`tests/golden/blueprint_grow.txt`) and the
promises: joints sink, rivets stand out, the dither goes, small lamps keep their colour, a button
leaves no chips round it, tiling stays, the colour shrinks back.

## Limits

- Lettering that cannot be read in the source cannot be read in the result.
- A faint mark one texel wide against a strong grain (a nail in a plank, the joint of two boards) can
  be taken for grain and fade.
- Crowded machinery (gauges, keys and lamps a texel or two wide, side by side) comes out soft in the
  middle. The reader has trained on such walls (`painter/electronics.cpp`), which straightened frames,
  bars and crosses but not the crowd: where parts a texel wide touch, the source does not say which is
  which, and the reader gives their mean.
- It costs time: a texture of 256 x 256 grown 4 times takes about 7 seconds of one core and 280 MB,
  one of 64 x 64 under a second. The time goes with the texels, nearly all of it in the reader. It is
  work for a cache made once, not for a map's load.
- Which texels shine is the palette's knowledge, so the caller says it (`grow_picture`'s `glow`).

## Decisions

- **Learned from invented textures only.** The first version read the picture by hand-written rules
  (regions traced, slopes solved from the painted light, rivets matched). It gave good stone and soft,
  wavy machinery: rules see an edge at a time, a painter's picture has to be seen whole. Weights
  trained on games' textures or on photographs would carry their owners' work into this repository.
- **Trained in Python, run in C++.** The network is a page of layers; `reader.cpp` runs them with no
  library (its sliding kernels by Winograd's way, a quarter of the products), bit for bit the same
  on every platform.
- **OKLab, not RGB.** The painter's light moves lightness and hardly the hue, so splitting the
  two is most of telling light from paint.
- **A material is a row, not a class.** A new one is a line of numbers in `material.cpp`.
