# The blueprint: a small painted texture grown large

`engine/blueprint` (`ge::blueprint`, M127) takes a texture of 64 or 128 texels painted by hand in
the 1990s and gives back one 2 to 16 times larger with every map a modern surface needs: colour,
normal, height, occlusion, roughness, metal. It does not enlarge the pixels. It reads what the
picture is a picture OF (the shapes, the painter's light, the materials, the rivets), keeps that as
a blueprint, and draws the surface again at the new size from the blueprint.

It has no trained weights, no download and no GPU: a pure function of the texels, the same bytes on
every compiler and OS. Nothing in a game uses it yet.

## Why not an upscaler

An upscaler, trained or not, answers "which pixels would lie between these". Three things go wrong
with that on a small painted texture:

- **The palette's dither is taken for detail**, so flat steel comes back as woven cloth.
- **The light is painted in.** A joint is dark because it is deep and a brick's upper edge is
  light because a lamp stood over it; a height map made from lightness turns a dark stain into a
  hole and a pale brick into a step.
- **The same speckle means different things.** Four grey texels are pits in stone, scuffs on steel,
  blades in grass. Enlarged, they are a blur in all three.

## The way, step by step

| Step | File | What it does |
| --- | --- | --- |
| Colour | `colour.hpp` | sRGB to OKLab and back, by arithmetic alone (no transcendental) |
| Rivets lifted out | `studs.hpp` | A painter draws every small dome alike: a bright cap, a dark rim, a short shadow away from the lamp. That pattern is looked for at four sizes and three lamps, and each find is lifted out of the picture, the hole filled from around it |
| Dither removed | `structure.hpp` | Neighbours that alternate by one palette step are averaged; an edge is not |
| Shapes traced | `trace.hpp` | Texels of like colour merge into regions, and the borders between regions become smooth curves. Borders stay crisp at any size |
| The structure | `structure.hpp`, `flow.hpp`, `strokes.hpp` | The drawing (what the shapes hold), the grain (what varies inside a shape), how strong it is a place, and which way it runs |
| Materials | `material.hpp` | What it is made of, from its name when that tells and from its colours when not, a texel at a time: rust, paint or verdigris on metal, moss on stone, grass in dirt. A material is a row of numbers (`Habit`): how a flake breaks, how it is stretched along the fibres, how deep it lies, how rough it is, what wear does to a proud edge |
| Relief | `relief.hpp` | The painter's light read backwards: a light upper edge over a dark lower one is a step up, both dark is a joint. The slopes are solved into one height, and what the lamp cannot explain stays paint. Metal is then squared off: faces level out, bevels stay short |
| Marks | `marks.hpp` | The grain redrawn at the new size as the material makes it: flakes with ragged crisp outlines, pits, scratches, blades of grass, each with its own height |
| Rivets put back | `studs.hpp` | True domes, with their shadow |
| The proof | `draw.hpp` | The grown colour, shrunk back, is compared with the source and corrected. `Grown::proof` is what is left |

Everything wraps, so a texture that tiled goes on tiling.

## Using it

```sh
ge texture grow wall.png --scale=8 --material=brick --out=build/textures
```

writes `wall_albedo.png`, `wall_normal.png`, `wall_orm.png` and `wall_height.png`, laid out as
`ge texture bake` writes its own ([`textures.md`](textures.md) § The maps). Without `--material` the
file's name is read (`GRASS1_2`, `metal5_4`), and a name that says nothing leaves it to the picture.

In Quake, Quake II and Quake III: `r_upscaler 2` draws the walls and floors by it, once `enhance` has
made them ([`classic-enhance.md`](classic-enhance.md) § The choice of upscaler).

In code: `planes_of` (`maps.hpp`) reads RGBA8, `grow` (`draw.hpp`) does the work, `pack` gives RGBA8
maps back. `GrowOptions::delight` takes the painted light out of the colour map, for a renderer
whose own light should draw the bumps.

## The labs

| Lab | What it shows |
| --- | --- |
| `blueprint-truth` | Textures whose bumps are known: each library recipe painted small as an old texture was (lit, shrunk, dithered to a palette), grown back from that alone and held against the true normals. The number is the cosine between the two fields of slopes (1 is the truth), beside the plain way of taking lightness for height. `--files=a.png,b.png` draws the sheet for pictures kept outside the tree |

`tests/blueprint_grow_test.cpp` holds the bytes (`tests/golden/blueprint_grow.txt`) and the promises:
joints sink, rivets are found and stand out, the dither goes, tiling stays, the colour shrinks back.

## Limits

- Lettering that cannot be read in the source cannot be read in the result.
- A very busy picture (pipes over pipes, a few texels each) comes back softer than a trained
  upscaler draws it: the shapes there are smaller than a region may be.
- It gives no glow map: which colours shine is the palette's knowledge, and the caller's (the
  classic games take theirs from the kernel).

## Decisions

- **No learning.** The measured gain is in the relief and the materials, which a colour upscaler does
  not give at all; a pure function needs no weights, runs anywhere and can be held by a golden.
- **OKLab, not RGB.** The painter's light moves lightness and hardly the hue, so splitting the
  two is most of telling light from paint.
- **A material is a row, not a class.** A new one is a line of numbers in `material.cpp`.
