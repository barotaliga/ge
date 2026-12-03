---
name: brush
description: "Use for genres/brush in gameengine2: maps in the classic BSP families (version 29, BSP2, 38, 46) read into one view (surfaces, lightmaps, the tree, clusters, visibility and the PHS, clip hulls, entities, patches), refusing damage; the fixture writers that make test maps of each family; texture sequences and BSPX lumps; the brush trace over 38 and 46 maps (brushes, 46's curved patches as solids, each game's trace rules apart from the format); the `brush` tool behind `ge map` and `secli map` (`info|ents|liquids|slice|check`, and `trace`) and the map survey behind it (leaf cells, liquid bodies, slices, entities near a point); the content scan and asset map (`ge content scan`); the bsp and content-scan labs; the brush fuzz and read tests; the map compiler (a plan or an SVG floor plan to a version 29 map: CSG, the tree, the seal and leaks, faces, clip hulls, light), `map build` in a game's CLI and the map-build lab."
---

# The brush plugin

`genres/brush/` (`ge_brush`, namespace `ge::brush`) reads maps of the classic BSP families into
one view. It depends on the engine's core only. The design is
[`docs/levels.md`](../../../docs/levels.md) § The classic BSP families; each file's header states
its part once. The byte layouts, with where each fact came from, are in the porting area's
format notes (the clean-room rules there say what may be written where).

| File | What |
| --- | --- |
| `map.hpp/.cpp` | The one view, `leaf_at`, `cluster_sees`, the PHS (`build_phs`, `cluster_hears`), `hull_contents`, `to_engine`, `map_digest` |
| `read.hpp/.cpp`, `read_parts.hpp` | The front door (family by the first bytes), lumps, refusals, rle rows, polygons, extents, tree checks, entities, `.lit` (BSPX lumps are read at the end of `read_v29.cpp`) |
| `read_v29.cpp`, `read_v38.cpp`, `read_v46.cpp` | One reader a family (29 also reads BSP2) |
| `anim.hpp/.cpp` | Texture sequences: `+` cycles and their alternates, `-` random sets, `texture_at` |
| `tool.hpp/.cpp`, `tool/main.cpp` | The `brush` tool behind `ge map` and a game CLI's `map` rows (`engine/toolkit/map.hpp`; bare: `ge tool brush`): `info`, `ents` (a class glob, `--near` a point), `liquids`, `slice` (`--near=x,y,z --radius=` a window round a point, so a 4-unit step fits; `--hull=1` the player's clip hull, where an origin cannot be: clip brushes and a lintel's reach show, drawn nowhere), `check` over a search path, as JSON |
| `survey.hpp/.cpp` | A map surveyed: `leaf_cell` by family, `liquid_bodies` (deepest first, `narrowest`), `slice_map`, `entity_place`, `glob_match` |
| `bytes.hpp` | The little-endian cursor and writer |
| `trace.hpp/.cpp` | The brush trace (38 and 46): `BrushTracer::trace` (position test, sweep, brush clip; its precision rules), `contents`; `TraceRules` (`q2`, `q3`) are the tracer's, not the map's (`map_rules`, `set_rules`); Quake II's rules and what the format decides |
| `trace_q3.cpp` | Quake III's rules: the box about its middle, 1/8 short, the position test over the leaves, a brush's bounds from its first six sides |
| `crossing.hpp` | What one plane makes of a move, for every solid the trace clips under either rules (`ClipRules`): `crossing` (clear, behind, enters, leaves), `pass_solid` over a convex solid's planes, the tree walked in pieces on a stack (`cut`, `walk_pieces`), and the sides of a plane a standing box reaches (`sides_of`) |
| `patch_solid.hpp/.cpp`, `patch_clip.hpp` | A 46 curved patch as a solid (facets, borders, bevels, back; built from the grid as lists of lines) and a line or a box against it, a facet met plane by plane (`facet_plane`) |
| `patch_mesh.hpp/.cpp` | A 46 curved patch as the grid it is drawn by (`build_patch_mesh`: lines halved by `ReadOptions::patch_error`, flat lines thinned, normals, colours blended, a level of detail a line; `patch_mesh_indices`); `brush grid` prints every grid |
| `patch_seams.hpp/.cpp` | Patches of one group made to meet after the cut (46): `close_patch_seams` (a line through a neighbour's border point where a grid is a point short, `patch_mesh_insert`), `share_patch_detail` (lines on a shared inner border point take one level); `ReadOptions::patch_seams`; drawn thinned by distance by `patch_columns` and `run_drawn` (`app/material_scene.hpp`) |
| `world_writer.cpp` | `write_brush_world`: hand-built brushes (`box_brush`, `add_side`) and, in 46, curved patches (`WorldPatch`) as a 38 or 46 map with no drawn faces, its tree cut along their axial sides |
| `write.hpp`, `write_parts.hpp`, `fixture.cpp` | Fixtures: the sample, the weather's (a hall, a yard, a store), the compile every writer shares |
| `fixture_hulls.cpp` | The fixtures' player and large-box clip hulls (29, BSP2): the box's grid of cells, split to a tree |
| `write_v29.cpp`, `write_v38.cpp`, `write_v46.cpp` | One writer a family |
| `jpeg.hpp/.cpp` | The JPEG reader (`decode_jpeg`): sequential Huffman pictures (grey or three components, any sampling up to 4, restart intervals) to RGBA with FIXED numbers, the bytes held by `tests/golden/brush_jpeg.txt`; progressive and 12-bit refused with the reason; the tool's `picture` command prints a file's size and hash |
| `material.hpp/.cpp`, `material_lex.hpp/.cpp`, `material_text.cpp` | A 46-family game's material scripts read into `Material` records and a `MaterialBook` (`read_materials`): the text cleaned and cut into words as the game does (`ScriptText`, `Cursor`), a definition's words through two tables of small functions (`kGeneralWords`, `kStageWords`), the finish (sort, colour source, fog pass, the first two stages joined into one pass), a name with no script as its picture (`plain_material`), a material as fixed lines (`material_text`); a damaged definition refused with file, line and reason; the tool's `material` command; `tests/brush_material_test.cpp` |
| `material_face.hpp/.cpp` | A 46 material read as ONE face, for a renderer that draws one picture a surface (the modern look): `material_face` (its picture: the first stage that paints the surface; later still pictures laid over by alpha or multiplied in become `layers` of the one; solid, cutout, window or hidden; its light: the map's, its vertices' or none; its glow), `face_picture` (the pixels: layers laid in order, the cut, a pane's opacity, the glow marks), `material_pictures` (every texture of a map, what the content layer's `map_textures` answers for a 46 map); what a renderer that plays stages over its frame asks: `played_over`, `looked_through` (a portal or mirror), `light_under` (light added under a face with holes), `stages_played_over` and `textures_played_over` (a bit a stage), `map_sun`. `tests/brush_material_face_test.cpp` |
| `content.hpp/.cpp` | The content scan (what a set ships, what its maps' entities name with or without the `sound/` folder in front, `model2`, the world's `music`, the numbered sets they pick), the asset map's parse and the match, the fixture set |
| `labs/content_scan_lab.cpp` | The `content-scan` lab behind `ge content scan` (skill: free-assets): a pack, a `.pk3` or a folder of them (a zip's maps unpacked, its other files known by name) |
| `labs/bsp_lab.cpp` | The `bsp` lab (`--map`, `--lit`, `--pak`, `--textures-out`: a map's textures as PNGs for the matcher) |
| `labs/collision_view.hpp/.cpp` | The `bsp` lab's collision view: a map drawn from its trace alone (a line's view, where a box stands, where it lands) by both rules; its fixture hall |
| `labs/textured_view.hpp/.cpp` | The lab's textured software view of a 29 or BSP2 map: its own pictures through a palette, its lightmaps, sky layers |
| `compile/geom`, `source`, `tree`, `hull.cpp`, `light.cpp`, `write29.cpp`, `compile` | The map compiler (`compile_map`): brushes to a version 29 map, its seal, faces, hulls and light (`docs/levels.md` § Building a map) |
| `compile/plan`, `svg`, `library` | A map plan (`read_plan`, CSG `subtract`), an SVG floor plan read as a plan, the texture library from a folder's packs |
| `cli/commands.hpp/.cpp`, `labs/map_build_lab.cpp` | `map build` and `map plan` for a game's player CLI (`ge_brush_cli`); the `map-build` lab |
| `app/material_scene.hpp/.cpp` | A 46 map as its materials draw it at quality 0, on the CPU (`build_material_scene`): pictures prepared (`prepare_picture`: down to a power of two, the detail setting, boxed levels), the stored light lifted (`lift_light`), runs in drawing order, a stage on a frame as a vertex shader's record (`fill_stage`: colour rule, coordinate moves, deforms), the sky's covered box faces and cloud coordinates, fog (`fog_on_frame`, `fog_factor`, `fill_fog_pass`), sprite faces (`sprite_quad`); `tests/brush_material_scene_test.cpp` and its golden |
| `app/material_draw.hpp/.cpp`, `app/material.wgsl` | That scene on the GPU, a draw a stage into an RGBA8 target (`create_material_draw`, `prepare_material_draw`, `encode_material_draw`, `display_frame`): one pipeline a blend, depth and cull state, the sky and sprites from buffers written each frame; the `q3-look` lab (`games/shooters_edge/labs`) scores it against the game's own frames |
| `app/material_over.hpp/.cpp`, `app/material_white.wgsl` | A material's own stages played over the MODERN frame (`open_over`, `prepare_over`, `encode_over`): the picture-less surfaces, a pictured face's added light, fog volumes and the map's own sky drawn by `material_draw` into the HDR frame against its depth, colours as light at the frame's white (`FrameWhite`, `over_parts`), placed by the frame's projection (`frame_clip_rows`); a portal's or mirror's view (`over_portal`, `portal_frame`, `encode_over_portal`) with `bsp_views.hpp`'s `BspPortal` (`prepare_bsp_portal`, `encode_bsp_portal`); `tests/brush_material_over_test.cpp` |
| `app/material_light.hpp/.cpp` | The lights that move on that scene (a rocket's glow, a power-up's shine), on the CPU: the blob (`light_picture`), which materials take them (`takes_moving_lights`), which surfaces hold which lights by the map's tree (`walk_world_lights`, `mark_model_lights`, the `LightMemory` kept from frame to frame), the record of a light's draw (`material_scene.hpp`'s `fill_light_pass`); `material_draw` draws each held light over a run after its stages (`MaterialView::lights`); `grid_light.hpp`'s `entity_light` adds them to a model's own light; `tests/brush_material_light_test.cpp` |
| `app/material_show.hpp/.cpp`, `app/material_show.wgsl` | The classic picture copied into a window's surface as the display showed it (`create_material_show`, `bind_material_show`, `set_material_show`, `encode_material_show`): a doubling a display bit stopped at the top, then the gamma; a surface of the picture's size holds its bytes. The game's window uses it at quality 0 (`games/shooters_edge/client/world_materials.hpp`) |
| `app/material_portal.hpp/.cpp` | The view through a portal or mirror surface of that scene, on the CPU: `ScenePortal` (a portal-sorted surface's plane and range), what a game stands there (`PortalPlace`: a mirror, or a camera still, swaying or spinning), the one surface a frame looks through (`portal_seen`, `place_at`, `portal_view`) and the eye carried to it with the plane to keep (`through`); `material_draw` draws that view first and the frame over it |
| `app/bsp_weather.hpp/.cpp`, `labs/gpu_bsp_weather_lab.cpp` | The weather on a map by cvars (`sv_weather` …), its shelter along the fall in `bsp_draw` and `bsp.wgsl`'s `weathered`; the `gpu-bsp-weather` lab |

## Reading a new field or lump

1. Run the lab first: `make lab LAB=bsp ARGS=--tag=before`.
2. Read it in its family's reader through a `detail::Cursor` over the lump, after `count_of` has
   checked the lump's size; check every index it keeps against what it points into and refuse
   with `detail::refuse` (what, where, `next:`). Nothing in the view may point out of range.
3. If the view grows, add the field to `map.hpp` (and `map_digest`), and teach the fixture writers
   to write it so a test can read it back.
4. `make lab LAB=bsp ARGS=--compare=before`; rewrite the golden
   (`GE_GOLDEN_WRITE=1 build/<preset>/tests/brush_read_test`) and the smoke digest
   (`build/<preset>/labs bsp --smoke --write-digests=tests/labs_digests.txt`), and say in the PR
   why the bits moved.

## Rules

- **Refused, never overrun.** A file is anyone's: every lump bounds-checked before it is read,
  every index checked before it is kept, every size bounded before it allocates. The fuzz test
  (`tests/brush_fuzz_test.cpp`) runs under the sanitizers on CI; a new field joins its `sound()`.
- **No one else's maps in the tree.** Tests and labs use the fixture writers; a real map is looked
  at with `--map=<file>` from outside the repository and never committed.
- **One view.** A family's difference is resolved in its reader (winding, luxel format, cluster
  numbering), never left for a caller to branch on.
- **A look is an entry point.** The world's shader (`app/bsp.wgsl`) is cut by look into entry
  points (`app/bsp_draw.hpp`'s `world_entries`: modern lit, modern whole, OpenGL, software, each
  with its see-through pass), so a pipeline's source holds its own look's code alone. A new look
  or a look's new feature is its own function under that look's `shade_*`, never an `override`
  and never a branch on the look inside a shared function; `tests/brush_bsp_shader_test.cpp`
  holds each entry to its look's functions and to a budget of bytes (name the new functions in
  its lists) and to its `#budget` line in the shader (move the line when the growth is the
  look's own; `make shaders-check` holds it too). `docs/goals/M75.md`.
- **A load makes the look in force.** The world's pipelines are three sets (`kLooksModern`,
  `kLooksGl`, `kLooksSoft`), each from its own module: the shader pruned to the set's entries.
  `create_bsp` takes the sets to make (`looks_for(options, scene)` for the look in force; a lab
  that draws several asks for their union) and a look set later is a load step
  (`add_world_looks` between `gpu::begin_load` and `gpu::end_load`, then the set's `finish`). A
  frame staged for a set that was not made draws no world and says so once: ask for the set,
  never make a pipeline in a frame.
- **Clean room.** Code, comments and docs say "version 29", "BSP2", "version 38", "version 46" and
  describe the format in our own words; a game is named only to say which game uses the version
  (`docs/shooters-edge.md` § The games' names), and no other implementation's code.

## The weather on a map

- **The open sky decides.** Nothing about where it rains is authored: the renderer's third ortho
  map looks along the fall (sky faces never block it) and everything wet, pooled, snowed on or
  splashed reads it. A probe in `gpu-bsp-weather` that changes verdict means the fixture or the
  fall's way moved; read the probes table before the pictures.
- **Geometry is honest, not tidy.** At the steepest slant (75 degrees) a fall slants ten metres
  into a hall through a window and on through a doorway in line with it; the weather fixture
  keeps its store's door off that line rather than clamping the physics.

## Building a map

- **A plan is the source.** A map for one of our games is a `.plan` (or an SVG floor plan) in the
  game's `content/maps/`, built with `<game>_cli map build <plan> --textures=<folder>`; the `.bsp`
  is never committed (its pictures are the player's). Check a change in the `map-build` lab
  (`--plan=<file> --textures=<folder>`), then walk it in the game's labs (`gpu-bsp --pak=<a pack
  holding maps/<name>.bsp>`, `se-client --map=<name>`) and play bots on it (`se-team --map=<name>`:
  its "items no route leads to" line and its trails from above).
- **The compiler is held by tests, not goldens.** `tests/brush_compile_test.cpp` reads each
  compiled map back through `read_map` and asks it questions (faces, contents, hulls, light);
  a change that moves bits rewrites only `tests/digests/map-build.txt`.
- **A plan cannot leak; a hand-made source can.** The block encloses every room, so leaks come
  from brushes given directly (`Source`), a later `.map` reader, or a brush removed by hand (the
  lab's leak shot); the report's `leak_path` starts at the entity.
