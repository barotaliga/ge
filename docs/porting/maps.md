# Maps: the families, collision, movers, entities, place names

A classic game's levels: the map file read into one view, its collision for the move and the
shots, its movers (doors, plats, trains), its entity text, its place names, and the tools that
build, check and survey maps. The player meets it as every level they walk; remix meets it as
"one game's maps played by another's rules and move".

## Shared

| Layer | File | What it gives |
| --- | --- | --- |
| Reader | `kits/bsp/read.hpp`, `map.hpp`, `read_parts.hpp` | Every BSP family (29, BSP2, 38, 46) into ONE map view: surfaces, lightmaps, tree, clusters, PVS and PHS, entities, 46's patches tessellated; damage refused with what and where |
| Reader | `kits/bsp/pictures.hpp`, `wal.hpp`, `anim.hpp` | The map's own pictures, the 38 family's wall texture files, texture sequences |
| Reader | `kits/bsp/material.hpp`, `material_lex.hpp`; `games/shooters_edge/classic/content/materials.hpp` | A game's material scripts read into ONE book (stages, blends, colour and alpha sources, moving coordinates, deforms, sky, fog, surface flags), in the order the game lists its scripts, a damaged definition refused with its line; a material as text (`docs/levels.md` § The classic BSP families) |
| Reader | `kits/bsp/lights.hpp`, `light_probe.hpp`, `rebake.hpp` | Light entities, the baked light under a point, the lightmaps rebaked finer with bounce |
| Reader | `kits/bsp/survey.hpp`, `tool.hpp`, `content.hpp` | A map surveyed (leaf cells, liquid bodies, slices, entities near a point), `ge map` / `secli map`, the content scan |
| Reader | `kits/bsp/compile/*.hpp` | The map compiler: a plan, an SVG floor plan or `.map` text to a version 29 map with hulls and light |
| Reader | `kits/bsp/write.hpp` | Fixture maps of every family for tests |
| Shooter kit | `genres/shooter/hull.hpp`, `brush_hull.hpp`, `bsp_world.hpp`, `cells.hpp` (brush) | Clip hulls (from the tree, or built from convex brushes), the version 29 cells as brushes |
| Shooter kit | `genres/shooter/world.hpp`, `trace.hpp`, `hull_world.hpp`, `kits/bsp/trace.hpp` | ONE TRACE for both families: `MoveWorld`'s solids are hulls or `brushes`, so `player_trace`, `box_free`, contents and `point_trace` answer on any map |
| Shooter kit | `genres/shooter/push.hpp`, `mover_motion.hpp` | Movers: doors, plats and trains on their own clock, the plain, accelerated and turning motion |
| Shooter kit | `genres/shooter/map_spec.hpp` | A map as the rules start it: brush models with hulls, entity text |
| Progs plugin | `kits/quakec/entity_text.hpp` | The entity text: blocks of keys, a block's keys into fields |
| Classic plugin | `games/shooters_edge/classic/locs.hpp` | Place names: the `.loc` format, macros, the nearest place |
| Classic plugin | `games/shooters_edge/classic/content/map_versions.hpp`, `games/shooters_edge/net/map_sites.hpp` | A stock map in several versions (the first release's, a later rerelease's, any other a server plays): another version fetched from a server that refused the player's copy, kept hidden as `maps/versions/<name>.<checksum>.bsp` beside it, read in its place while that server is joined, the version each server took remembered |
| Engine | `engine/overview/plate.hpp` with `kits/bsp/app/overview_floors.hpp` | The map from above for the live map (`features.md`) |
| Engine | `engine/texgen/texture_map.hpp` | A map's painted textures replaced by procedural recipes (`.texmap`) |
| Tools | `tools/mapsdk` | Maps written as Python scripts by agents, saved as `.map` text (`docs/levels.md` § The map SDK) |
| Shell | `games/shooters_edge/server/bsp_map.hpp`, `client/content/map_load.hpp`, `client/world/map_line.hpp` | The map as the mod server plays it; loaded behind the window on a thread; a line's stop on either family |

## Each game's

| | Quake | Quake II | Quake III Arena | Later: the sector family |
| --- | --- | --- | --- | --- |
| Family | 29 and BSP2 | 38 | 46 (`kits/bsp`, patches too) | sectors and linedefs, converted to 3D once (`docs/porting-sprite-games.md`) |
| Collision | clip hulls from the tree | brushes traced (`brushes` solids) | brushes and curved patches traced (`brushes` solids; a patch is a solid of facets) | the converted solids, with a thin fit per move |
| Pictures | in the map | wall files beside it (`wal.hpp`) | materials from scripts over picture files (`material.hpp`; drawn stage by stage at quality 0, `app/material_draw.hpp`, the lights that move laid over them, `app/material_light.hpp`; one picture a surface at 1 to 10, `material_face.hpp`) | the archive's flats and wall patches |
| Movers | in its rules (`rules/`, the progs) | `games/q2/server/q2_map.hpp` on the kit | its own on the kit (`games/q3/server/q3_movers.cpp`) | sector movers (floors, ceilings, doors) on the kit |
| Place names | `locs/<map>.loc` | none: named off the map's items | none: named off the items | none: named off the items |

## Adding a game

1. The family's reader into `kits/bsp`'s one view (a new family is a new reader beside the
   others, its refusals named). Fixture writer in `write.hpp` and a fuzz case.
2. Its collision behind `MoveWorld` (a new solid kind only if neither hulls nor brushes fit). Every
   `sv_playermove` value and every rules program must then run on the map.
3. Its movers as rows of `mover_motion.hpp`; the state machine stays shared.
4. Its pictures through the adapter's `map_textures`.
5. Its overview floors beside `overview_floors.hpp`; its liquids, fog and sky through the brush
   plugin's `app/` (`picture.md`).
6. Its maps in `ge map` / `secli map` (survey, check) for free once the reader lands.

## Brought and left behind

| Benefit, now every game's | From | Layer |
| --- | --- | --- |
| Place names and their macros in team chat | Quake's community | `locs.hpp`; a game without loc files names places off its items |
| Brush collision exact to the authored solid | Quake II | the kit's trace, any rules on any family |
| Curved surfaces that collide as curves (a solid of facets a patch) | Quake III | `kits/bsp/patch_solid.hpp`, traced by either game's rules |
| Lightmaps rebaked finer with colour bounce | ours, on every family | `rebake.hpp`, `r_rebake` |
| A map's fog, sky box, liquids as real bodies | the later clients of both games, ours | `kits/bsp/app/` |

| Drawback left behind | How |
| --- | --- |
| Collision only on three fixed hull sizes | hulls built from brushes for any box (`brush_hull.hpp`) |
| Each game's rules only on its own family | one trace: Quake's rules run on Quake II's maps by tracing its models as brushes; how a brush clips a move (the box by its corners or about its middle, the stop short of a plane) is the tracer's `TraceRules`, picked by the physics a match plays, so Quake II's and Quake III's each run on the other's maps, curved patches too |
| A turned brush model traced in one frame and drawn in another, or not drawn turned | one frame for both (`genres/shooter/turned.hpp`): the server's trace, the client's prediction and the picture (`bsp/app/bsp_draw.hpp`'s `Mover::rotation`), held to the same frame by `tests/shooter_turned_test.cpp` |
| Map loading stalls the window | read and decoded on a thread, compiled while drawing |
| A server whose map is another version of the player's refuses him (a later release rebuilt the stock maps) | the client keeps every version it meets by checksum and joins each server with the version it plays (`map_versions.hpp`); a map rebuilt only in its visibility (a water-vis build) has the same checksum and needs no version. Quake II states its checksum before the level, so its client fetches first; Quake III Arena's levels are told apart by their pack's id |

## Gaps

- The nav and the bots' world built from a 38 map: Quake's move run on one (M18v2c).
- The 46 family's modern look (quality 1 to 10) draws one still picture a surface
  (`material_face.hpp`) and plays over its frame what a picture cannot show
  (`app/material_over.hpp`: light, decals, fog, the map's own sky, portals and mirrors). Not
  there yet: a stage that moves on a pictured face, deforms on one, and a view through a
  portal's view (M65d). The game's window draws both looks (M65d1,
  `client/world/world_materials.hpp`). What stands in the map (figures, items, shots, the lights they
  carry) is the game module's own in either look: its row of the effects table makes a
  `WorldThings` at the world's read (`client/world/world_things.hpp`; Quake III's is
  `games/q3/client/q3_things.hpp`), and each frame it turns the game logic's scene into meshes and
  moving lights; the scene's effects (bursts, blood, rails, bolts, teleport flashes, smoke) are
  meshes of the same frame (`games/q3/client/q3_effect_meshes.hpp`), and so are the marks shots leave
  on walls and the shadows under figures (`games/q3/client/q3_marks.hpp`), each a square cut out of
  the map's surfaces (`kits/bsp/mark_cut.hpp`, any family); a body burst apart is ten
  pieces stepped through the map's brushes each frame (`games/q3/client/q3_gibs.hpp`). In the modern
  look the same meshes are played over the modern frame and the lights join its moving lights
  (`begin_materials_over`). Not there yet: the modern frame's shadows of them.
- A material's video stage: the book says which video; no video is played on a surface yet.
- Quake's hull rules on a 46 map: the kit builds hulls from brushes alone, so a curved patch is not
  in them yet.
- The brush rules on a 29 or BSP2 map: the family keeps no brushes, so only a hull move runs there.
- A capsule swept through a 46 map (the family's own games can ask for one; nothing of ours does).
- A map's versions named by release (original, rerelease) where a list shows both: no list shows
  them yet, and the rerelease's checksums are not measured.

## Labs and tests

`bsp`, `gpu-bsp`, `map-build`, `content-scan`, `se-q2`, `se-nav`, `map-intent`, `map-moves`;
`tests/bsp_*_test.cpp`, `tests/shooter_world_test.cpp`.

## Lessons

- A file is read by its kind, never by the game that holds it.
- The classic rules run on Quake II's maps by tracing its models as brush solids: lift collision
  to one trace before writing any rules that use it.
- Labs use real maps from the player's packs, never test maps.
