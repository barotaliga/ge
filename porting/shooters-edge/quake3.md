# Quake III Arena: the working notes

**A WORKING AREA**, like the rest of `porting/`: deleted when the port ends. Here we keep what
the Quake III Arena port (M65, phase 1.3) needs while it is being built: which programs we take
as references, what we take from them, the rules for taking it, and the notes behind each child
row as it lands. The design stays in `docs/` (`docs/porting-games.md`, `docs/porting/`), written
without these names.

Asked for by the maintainer on 2026-11-29: Quake III's modern community programs are its
references, as Q2PRO is Quake II's and ezQuake and MVDSV are QuakeWorld's.

## The references

| Program | What it is | Licence | What we take |
| --- | --- | --- | --- |
| The original release (1999, source released 2005) | The game, its engine and its game code | GPL-2.0, its files "or (at your option) any later version" (to be confirmed file by file) | The behaviour every compatible program keeps: the protocol, the movement, the game module's interface, the formats |
| CNQ3 | The competitive community's Quake III engine (client and server) | GPL-2.0, carrying the original's "or later" (to be confirmed file by file) | Its features, not its visuals: multi-view demos, its protocol extensions, its teamplay and competitive tools, its console and config additions |
| fpsclasico | A Quake III community project the maintainer named beside CNQ3 | GPL (version to be confirmed by the reader) | The same: its features, not its visuals |

**Who may read them (the licence tiers of 2026-11-30, AGENTS.md § THREE LICENCE TIERS).** Quake III's
module is GPL-2.0-or-later, like Quake's and Quake II's. So:

- **Code that lands in a GPL directory** (Quake III's module, `games/shooters_edge/q3/`, and the
  GPL plugins: `genres/brush`, `morph`, `progs`, `shooter`, `shooterbots`, `classic`,
  `classicenhance`) may be written by reading these sources directly, when the file read is
  "GPL v2 or any later version" or more permissive. Our own structure and names; code copied
  closely keeps its origin's copyright line beside ours. `node tools/clean-room.mjs licence
  <path>` says which side of the line a destination is on. A session that reads them writes
  only GPL-2.0-or-later code afterwards (`node tools/lift.mjs read GPL-2.0-or-later
  --source=<project>` records it; precheck holds it): never the engine, never Doom 3's module.
- **Code that lands in an MPL directory** (`engine/`, Fall Line, the other genre plugins) is
  clean room (`clean-room` skill): a reader in a separate session writes facts in its own words,
  and the builder reads only those and what it measures by running the programs. "Lift what we
  lack" (below) puts a feature in the lowest layer every game shares; when that layer is the
  engine, its facts come through the clean room.
- **A file that is GPL-2.0 only** (no "or later" line), and fpsclasico until its licence is
  confirmed, is read only through the clean room, whatever the destination.

The reader's first job is the inventory below, and with it a licence line for each source tree
it reads.

## What we take, and how

The maintainer's rule for this port, which `docs/porting-games.md` § Extend, lift, alias states
for every game:

1. **Their features, not their visuals.** Multi-view demos, protocol extensions, teamplay,
   competitive play (rulesets, match tools, stats). A new look is not taken from them
   (`docs/porting-games.md`, the visual ports rule).
2. **Extend, don't duplicate.** A feature close to one we already have (our multi-view
   recordings and TV, QuakeWorld's and Quake II's protocol extensions, teamplay macros and place
   names, rulesets, the match server) is not ported a second time: ours is extended until it
   also covers what the Quake III program adds.
3. **Lift what we lack.** A good, useful feature none of our games has is built in the lowest
   layer every game shares and offered to every game, on by default in Quake III and off in a
   game that never had it (`docs/porting-games.md` § Improvements one game had).
4. **Their configs work.** A player's Quake III config (a CNQ3 config) runs in Shooter's Edge:
   each of its settings and commands is one of ours with the Quake III spelling a synonym,
   mapped by value where the values differ, or counted as not taken with the reason, the way
   M18k4 did for the first game's modern client (`docs/porting/settings.md`).

5. **The quality setting, as every ported game** (`docs/porting/picture.md` § The quality
   setting): `r_quality 0` to `10`, quality 0 Quake III's own look pixel-matched against its
   renderer by an `se-original` lab of its own, `r_look` set by it, classic enhance's QUALITY and
   RENDERER (`vid_ref`) rows, and the build without classic enhance equal to quality 0 by pixels.
   Quake III shipped one 3D-card renderer, so `vid_ref` has no `soft` side to match there; `r_quality auto`
   waits on the maintainer's decision.

## The inventory the reader writes first

- Every setting and command CNQ3 and fpsclasico add or change against the original release, by
  subject (console and configs, demos, network, teamplay, competitive, HUD and menus, sound),
  with defaults and what each prints.
- Their demo formats, multi-view recording among them, and what playback offers (seeking, views).
- Their protocol extensions: what each changes on the wire and how a server and client agree.
- Their competitive and teamplay tools: rulesets and what they lock, match commands, stats,
  macros, place names.

Each row of that inventory then becomes a line of Quake III's ledger (`port-from-ledger`
skill): taken as an extension of ours, lifted for every game, mapped as a synonym, or not taken
with the reason.

## Where each piece lives (the module split, M60l)

Quake III starts after the module split lands (`docs/goals/M60.md` § M60l): each classic game a
folder, a library and a `LICENSE.md` of its own, picked at build time (`SE_GAMES`), behind one game
module table the shared code calls instead of asking which game runs
(`/mnt/project-files/m60/b2-map.md` lists the table's entries as Quake II fills them). Quake III
is the third row of that table and touches neither other game's module.

| Layer | Quake III's pieces | Today |
| --- | --- | --- |
| Engine (MPL) | Whatever "lift what we lack" adds for every game: written from the clean room's facts | the server core, TV, the hub, accounts, replay file v2, the console's layers |
| `genres/brush` (GPL) | The 46 family: brushes read (counted today), patches in collision, its shaders' surface flags into the map view's surface kinds | read with patches tessellated; collision on patches and shaders: none |
| `genres/morph` (GPL) | The third model family (`.md3`): surfaces, tags joining head, torso and legs, the animation config | read (`read.hpp`, the third model family); tags joined: none |
| `genres/progs` (GPL) | The compiled-module VM runs its game, client game and UI modules | the VM and the server's form run mods (`qvm.hpp`, `games/shooters_edge/server/qvm_server.hpp`) |
| `games/shooters_edge/classic` (GPL) | Its content row (`content/profile.hpp`: `baseq3`, its packs in name order), its items' roles (`item_roles`: its `Reads` and `Spawns`), its protocol where it shares the family's channel (sequences, qport, fragments), the classic look's rows for it | protocol family and content layer shared by Quake and Quake II |
| `genres/shooter`, `genres/shooterbots` (GPL) | Its move on the kit (a reader's facts first), bots on its maps | the kit and the bots read any brush map through `map_spec` and the bot view |
| `games/shooters_edge/classicenhance` (GPL) | A content row; its textures (JPEG and TGA, not palette indices) through the upscaler | the stages read a palette game's pack |
| Game module (`games/shooters_edge/q3/`, `shooters_edge_q3`, `SE_GAMES=q3`, GPL-2.0-or-later) | Its row of the module table: rules (its game module on the VM, our C++ rules for the arena), its net game (its own protocol for its clients; the native protocol, M18x, for ours), its demo reader (`.dm_68`, read only, as the demo names rule says), its HUD and menus, its settings in its own layer with the community configs' names as synonyms, its bots' arsenal | nothing |

The rules for a module hold here: it includes plugins only, never `q1/` or `q2/`; a piece two
games share moves down to a plugin before the second game uses it; and the license check
(`tools/check-plugins.mjs`) holds that nothing it depends on is GPL-3.0 (Doom 3's tier, M66).

## Checked against the engine (2026-11-30)

| Piece | What the notes assumed | The engine now |
| --- | --- | --- |
| Reading the references | Clean room for all of them | Direct reading for GPL directories when a file is "or later" (above); clean room for the engine and for v2-only files |
| Maps | 46 read | Read with patches tessellated; its brushes counted, not read; collision on patches and shaders missing (`docs/porting/maps.md` § Gaps) |
| Models | Not named | The third model family read by `genres/morph`; tags not joined |
| Game code | The compiled-module VM | Runs mods' server modules today (`qvm_server`); the client game and UI modules have no host yet |
| Homes | Not named | One module row in the M60l layout (above), its own `LICENSE.md` |
| Network | Its protocol | Ours is one native protocol for every shooter (M18x, `sv_protocol classic|native|hybrid`), so a Quake III client gets its own wire and ours the native one |
| Demos | Multi-view demos taken as features | `.dm_68` is read only (the project's demo names rule); our own recordings are `.ged`/`.geds` with TV and replay file v2 already, which the multi-view features extend |

## Notes by child row

M65 was split on 2026-12-02 into rows by system, three threads working side by side:

| Rows | Subject | Homes |
| --- | --- | --- |
| M65a, M65c to M65f | The 46 family's collision behind the one trace, shader scripts, the maps drawn, models, the content row | `genres/brush`, `genres/shooter`, `genres/morph`, `games/shooters_edge/classic/content` |
| M65b | The wire (bit stream, Huffman code, channel, the delta field tables), the `.dm_68` reader | `games/shooters_edge/q3/net/` |
| M65g to M65j | The module's skeleton, the move, the weapons and items, the rules in C++ | `games/shooters_edge/q3/`, `games/shooters_edge/q3/defs/q3_*.hpp` |

### M65a: maps in collision (`genres/brush`, `genres/shooter/world`)

**What was carried.** The original's collision (`code/qcommon/cm_load.c`, `cm_trace.c`,
`cm_patch.c`, `cm_test.c`, read directly: GPL-2.0-or-later into a GPL-2.0-or-later plugin) as
behaviour in the brush plugin's one tracer: the reader's brushes, sides, leaf runs and model runs
(`read_v46.cpp`), a curved patch as a solid of facets (`patch_solid.hpp/.cpp`), the box and line
against a facet (`patch_clip.hpp`), the sweep, the position test and point contents
(`trace_q3.cpp`). Not carried: capsules (`CM_TraceThroughSphere` and the capsule paths; nothing of
ours asks for one), the temporary box model (the kit has its own boxes), areas and portals
(`cm_load.c`'s flood; a later row when a door needs it), `cm_noCurves` and the debug surfaces.

**The interface the game side uses** (agreed with the game logic thread, M65h and M65k):

- `brush::TraceRules { q2, q3 }` in `genres/brush/trace.hpp`: how a move is clipped, apart from
  the file's format. `BrushTracer(map)` takes the map's own game's rules (`map_rules(family)`);
  `BrushTracer(map, rules)` and `set_rules(rules)` pick them. `set_rules` is one assignment: set
  once a match from the physics it plays (`sv_physics`, and the remix's `cr_physics`), never per
  trace. Either rules run on a 38 or a 46 map.
- `Trace`: `fraction`, `end`, `plane` (facing the box), `start_solid`, `all_solid`, `texture` (the
  side's or the patch's shader), `flags` (the surface flags: slick, ladder, no damage, the step
  sounds), `value` (38 only), `contents` (the brush's or the patch's).
- `BrushTracer::contents(point, model)`: 38 answers the leaf's contents, 46 the OR of the brushes
  holding the point (and never a patch, as the original).
- The kit: `shooter::MoveWorld`'s `brushes` solids trace through the tracer the world was given, so
  its rules are the tracer's; `HullTrace::surface_flags` carries `Trace::flags` up to a move.
- A brush model (`*N`) of a 46 map is traced by its model index: no tree, its own run of brushes
  and patches. The kit's turned and moved models go through the same call.

**What the rules change, measured.** On the same map the two rules stand a player's box in the
same cells; a landing differs by the stop (1/8 against 1/32: 3/32 on a flat floor, more on a
slope or a curve; the furthest on q3dm1, q3dm6, q3dm17 and q3tourney2 is 1.07 units, on
q3dm17). The `bsp` lab's collision view prints both for any map.

**Parity.** `porting/parity/q3-collision/run.sh <quake3 checkout> <cases> <maps...>` builds the
original's collision files with `original.c`'s stubs, asks both the same questions (chains of
moves from entity origins, random moves in the bounds, moves aimed at round patches, moves
against brush models; a player's box, a point, a large box) and compares every answer by its
bits, and every patch's planes and facets. 35 stock maps (pak0 and pak6), 300,000 sweeps each:
16,460,480 answers and 164,149 patch lines, none different; 383,270 of the sweeps were decided
by a curved patch. Run it again after any change to `trace_q3.cpp`, `crossing.hpp`,
`patch_solid.cpp` or `patch_clip.hpp`.

**Ours, not a translation.** The behaviour is the original's; the structure is not. One rule
says what a plane makes of a move (`crossing.hpp`: clear, behind, enters, leaves), used for brush
sides under both games' rules and for a patch facet's planes, where the original writes the test
out four times; the tree is walked as pieces on a stack with one `cut`, for both rules; a patch's
grid is thinned as lists of lines (no in-place transpose), its cells are cut from tables of edges
and neighbours, and one `outline` serves the facet's validation and its bevels. The proof it is
far enough: `node tools/similarity.mjs compare --source=<the original's cm_*.c and Quake II's
cmodel.c> --ours=genres/brush/<file>` passes on every file (0 fail; one warning, a vector length
in the fixture writer). The first version of this row, written closer to the source's order,
failed it in nine functions; the parity run above was repeated on the rewrite.

**One difference kept on purpose.** A box whose low half is zero is swept as a point. The original
then still pushes planes out by the box's high half, which can only be non-zero for a box one
rounding step wide; ours sweeps a true point (no reach anywhere). No box a game uses differs.

**Gaps written down** (`docs/porting/maps.md` § Gaps): Quake's hull rules on a 46 map lack its
patches (hulls are built from brushes); the brush rules cannot run on a 29 map; no capsule.
A brush side's `value` is not kept by the 46 fixture writer (the family has none).

### M65f: the content row (`games/shooters_edge/classic/content`, `genres/brush/jpeg`)

**Read for it** (GPL-2.0-or-later, for GPL-2.0-or-later code): `qcommon/files.c` (how a game
folder is mounted), `qcommon/common.c` (the startup configs), `renderer/tr_image.c` (pictures by
kind), the bundled JPEG decoder `jpeg-6/` as the loader configures it, and `game/g_misc.c` (what
becomes of a `misc_model`).

**Facts taken.**
- A game folder is searched folder first, then its `.pk3` files in name order with letter case
  folded, each later one over the earlier, so the last name wins and every zip is over the loose
  files. Nothing but `.pk3` is an archive.
- Startup: `default.cfg`, then the player's `q3config.cfg` (not in safe mode), then
  `autoexec.cfg`, then the command line's settings and, later, its commands.
- A picture is read by the ending of its name: `.tga` first as a TGA and, when that file is not
  there, the same name `.jpg`; `.jpg`, `.pcx` and `.bmp` each by its own reader. Maps and scripts
  name almost every picture `.tga` whichever the pack keeps (1132 of the stock packs' 1918
  pictures are JPEGs).
- The JPEG decoder is built with the float transform and the plain (not merged) chroma upsampler,
  four bytes a texel. Its results depend on that choice to the last bit, so a texture's bytes are
  part of the game's look at quality 0: `genres/brush/jpeg.hpp` reproduces them (the transform in
  32-bit floats down the columns then along the rows, the range limit's wrap at 1024, the triangle
  chroma filter with its two rounding terms, 16-bit fixed-point colour).
- `misc_model` is freed when the level spawns: the map's compiler drew the model into the map.
  Most of those models (66 of the 72 the stock maps name) are not in the packs at all.

**How the JPEG reader was proved** (`porting/parity/q3-pictures/`): `run.sh <quake3 checkout>
<folders of .jpg>` builds the bundled decoder as the game does (`original.c` stands in for the
renderer's memory and error calls), decodes every picture by both, and compares sizes and RGBA
hashes. On every JPEG of pak0 to pak6 (1132) and 510 written by a script over sizes, chroma
layouts, qualities, restart intervals and optimised tables: none different. A grey picture is left
out: the game's loader writes four bytes a texel into a buffer sized for one component's rows and
runs past it; ours reads it as grey. `golden.sh` writes `tests/golden/brush_jpeg.txt`.

**A structure of its own.** The reader is one file of small steps (segments, tables, a bit
reader, a block, the transform, the row assembly) with none of the decoder's object layers; it
keeps the origin's copyright line for the arithmetic it must share. `tools/similarity.mjs compare`
against `jpeg-6/*.c`, `tr_image.c`, `files.c` and `common.c`: 0 fail on `jpeg.cpp`, `open.cpp`,
`files.cpp`, `load_order.cpp`, `profile.cpp`, `content.cpp` and both labs. (`import.cpp`'s
`import_game` trips the skeleton rule against a memory allocator in `common.c`; it did so on main
before this row and shares nothing with it.)

**Found before it is played.** The row landed before the game's row (`kGameProfiles`), which the
game-logic rows own. Without a guard a Quake III folder would open under Quake's rules
(`game_or_quake`), be offered in remix and be fed to classic enhance. `plays(content)`
(`games/shooters_edge/client/game_folder.hpp`) is true only for a game with a game row; classic
enhance reads only rows with a palette. Adding the q3 game row lifts the first by itself.

**On the stock packs** (2026-12-02, `labs content-open --basedir=<install> --game=q3` and `labs
content-scan --content=<baseq3>`): search path pak6 to pak0, then the folder; 36/36 maps, 1918/1918
pictures, 598/598 sounds, 30/30 scripts, 362/372 models read. The ten refused are
`models/weapons2/*/*_hand.md3`: one tag, no surface (M65e). Of the models' surface pictures, 96
are files and read; 43 name a script's material (M65c) and 223 surfaces name nothing (players'
parts: a `.skin` file names them, M65e). The scan: 79 sounds and 6 models named by the maps, all
shipped (before the scan knew the family: 8 music files named with a backslash and 66 compiled-in
models read as missing).

**Not done here**: the mission pack's row (its first zip's size and hash are not at hand); a
`.pak` in the folder is still mounted and `*.pk3dir` is not read (the engine's layout has no
switch; an MPL change for another session); one JPEG reader for the engine (a lift row).

### M65c: shader scripts into materials (`genres/brush/material*`, `games/shooters_edge/classic/content/materials`)

**What was carried.** The original's script reader (`code/renderer/tr_shader.c`: `ScanAndLoadShaderFiles`,
`FindShaderInShaderText`, `ParseShader`, `ParseStage` and its helpers, `FinishShader`,
`CollapseMultitexture`, `R_FindShader`'s implicit forms) and the text reader under it
(`code/game/q_shared.c`: `COM_Compress`, `COM_ParseExt`, `SkipRestOfLine`, `SkipBracedSection`), read
directly (GPL-2.0-or-later into a GPL-2.0-or-later plugin), as behaviour in a reader of another
shape: words looked up in two tables of small functions (`kGeneralWords`, `kStageWords`), named
value tables, one `Reader` carrying the cursor and the material, the finish as separate steps.
Not carried: the hash tables and the sorted shader list (a book sorted by name), `tess` and the
stage iterator's choice (a renderer's, M65d), remaps (`R_RemapShader`, the game side's), the
`r_vertexLight` collapse (`VertexLightingCollapse`; nothing of ours draws without lightmaps),
`r_detailTextures` (detail stages are kept and marked), the multitexture environment as GL names
(`Combine::modulate`/`add`).

**The behaviour that is easy to get wrong** (each held by `tests/brush_material_test.cpp`):

- *Cleaning* (`COM_Compress`): comments go without leaving a gap (`a/**/b` is `ab`), `/*/` is a
  whole comment opener there but not in the word reader (which looks for the end from two
  further on), a run of line ends is one, a quoted run is copied as it stands. Scripts are joined
  in REVERSE listing order, so the lookup order below is not the text's.
- *A value read from the rest of the line that meets the line's end spends that line end*: the
  next same-line read then takes the first word of the next line. `sort` with no value eats the
  next word; `tcMod` rejoins its line and reads it again, so it cannot.
- *The lookup*: first the first definition of each script but the last listed, in listing order
  (an empty script's read runs into the next script's text); then every definition of the joined
  text in text order. A name with a dot, or of 64 bytes or more, is never found.
- *A definition's words are matched by their first character where the original does* (`{` opens,
  `}` closes: `}x` closes too), by prefix (`qer`, `q3map`, `text` of `deformVertexes`) or whole.
- *Settling a stage*: no colour source said means `identity_lighting` when the stage is opaque
  or its source factor is one or source alpha, else `identity`; `blendFunc GL_ONE GL_ZERO` is no
  blend; `alphaGen entity` with colour identity or the diffuse light becomes "alpha as the colour
  generator makes it" (the original's `AGEN_SKIP`).
- *The finish*: a stage with no picture is inactive but still counted, and drawing stops at the
  first inactive stage; a sky sorts 2 but a material left with no pass sorts 7 even when it is a
  sky; the join compares colour waves only when the colour is a wave and alpha waves only for
  `portal`, never the constants.
- *Leftovers of the original we do not reproduce*: an unreadable `tcMod` keeps whatever the
  material read before left in that slot (the static `texMods` is never cleared); ours leaves a
  move of no kind and the harness clears the slot. `rgbGen const` with a broken vector takes
  stack bytes; ours takes zeros.

**Parity.** `porting/parity/q3-materials/run.sh <quake3 checkout> <scripts list> [<pictures
list>] [<rounds>]` builds the original's reader whole inside `original.c` (the renderer stood in
for: a picture is a record of what was asked), looks up every name ours defines, and prints both
as `material_text`'s lines; ours' `[file:line]`, refusal reasons and sun numbers are cut first
(the original keeps none). Each set is compared four ways (two texture units or one, the add
combine or none). Then `mutate.mjs` damages one script a round (a word dropped, doubled, swapped,
replaced, a line joined or broken; seeded by the round).

**Result (2026-12-02, the stock packs pak0 to pak6).** 30 scripts, 1439 definitions, 1434
materials (5 hidden by an earlier definition of the same name); each compared four ways: 5736
texts, 0 different. 530 of the 1434 are refused by both readers: 449 name a picture the packs do
not hold, 40 use a word the reader does not know (`sky` 27, `cloudparms` 5, `light1` 4, `fogonly`
3, `backsided` 1), 32 have no stage and are neither a sky nor a fog, 9 write a fog colour without
its parentheses. Damaged copies: 600 rounds, 3,029,868 texts, 0 different. (A first run of 200
rounds found 8 texts that differed, all the `texMods` leftover above, which the harness now
clears.)

**In the content layer.** `files_as_listed` is the original's `FS_ListFiles` order (search path
from the top, a zip's entries in directory order, each folded name once; a zip also gives one
folder further down, a loose folder does not; loose files by name where the original takes the
directory's own order). `open_materials` reads those; a picture is there by `R_FindImageFile`'s
rule (`.tga` falls back to `.jpg`; a name with another ending is no picture), a video by
`CIN_PlayCinematic`'s (the file opens and starts with the RoQ mark).

**The lab on the full game's packs** (`labs q3-shaders --basedir=<install>`, 2026-12-02): 30
scripts in the order `porting/parity/q3-materials`' list has them, 1439 definitions, 1434
materials, 904 kept and 530 refused (the counts the original's reader gives), at most 6 stages
once a lightmapped wall's two layers are one pass (224 joined by modulate, 20 by add). Sorts:
555 opaque, 245 blend, 39 sky, 24 fog, 18 additive, 6 portal, 6 decal, 3 see-through, 3
underwater, 3 nearest, 2 banner. 390 use a lightmap layer, 316 moving coordinates, 235 no
culling, 180 a wave on colour or alpha, 149 environment coordinates, 78 a deform, 66 an alpha
test, 41 an animated layer, none a video. The 36 maps name 3147 materials: 1206 answered by a
script, 1608 by a plain picture, 259 by a refused script (drawn as the default) and 74 by nothing
(tool names such as the map compiler's own, drawn by no one).

### M65d: maps drawn at quality 0 (`genres/brush`, `genres/brush/app`; open)

**The picture to match.** The original's agent shot (`tools/agentshot.py`, the look harness in
`porting/parity/q3-look/`) is a hidden window with `r_fullscreen 1`, so the renderer runs as the
fullscreen game does: `r_overBrightBits 1` and `r_mapOverBrightBits 2` (`tr_image.c:R_SetColorMappings`),
which makes `tr.identityLight` 0.5 and shifts every stored light (lightmap texels, vertex
colours, the light grid) left by 2 − 1 = 1 bit, a colour past 255 scaled back by its largest
part (`tr_bsp.c:R_ColorShiftLightingBytes`); the capture then goes through the gamma table
(`r_gamma 1`: each byte doubled and clamped, `tr_init.c:RB_TakeScreenshot`). The defaults that
shape pixels: `r_picmip 1` (pictures at half size unless `nopicmip`), `r_roundImagesDown 1`,
`r_simpleMipMaps 1` (a 2 × 2 box), `r_texturebits 0`, `GL_LINEAR_MIPMAP_NEAREST`, `r_subdivisions 4`,
`r_lodCurveError 250`, `r_flares 0`, `r_fastsky 0`, `r_vertexLight 0`, `r_dynamiclight 1`,
`r_znear 4`, 640 × 480 at fov 90 × 73.74. The original runs here headless with bots off (its bot
library stops on Linux x86-64 in `l_precomp.c:PC_Directive_define`; `bot_enable 0` in the agent
home's `autoexec.cfg`).

**Step 1, the reader (done).** `patch_mesh.cpp` cuts a patch into the original's grid
(`tr_curve.c:R_SubdividePatchToGrid` with `LerpDrawVert`, `PutPointsOnCurve`, the flip and
`MakeMeshNormals`), as behaviour in another shape: the grid as lists of lines, a mark a line in
place of the error table indexed by column (the original writes a split's error at `j + 2` and
never moves it, so a piece split twice leaves its first middle with error 0, always drawn: here
a split clears the far end's mark, which is the same rule), `turned` in place of the in-place
transpose. `porting/parity/q3-patches/run.sh` builds the original's file around a small driver
and holds `brush grid` to it by text: all 36 stock maps, 6,806 patches, 168,298 vertices, every
float's bits (place, coordinates, normal, both error tables) and every colour equal.
`tools/similarity.mjs compare` against `tr_curve.c`, `tr_bsp.c` and `tr_surface.c`: 0 fail, 0
warn. The triangles are `RB_SurfaceGrid`'s two a cell on the same diagonal, wound our way (the
original culls GL's front faces, so its visible triangles turn clockwise). Also read now: the
vertex colours as stored (`Map::vertex_rgba`; the original shifts them before a patch blends
them, so a look that brightens light builds a patch's colours again from brightened control
colours with `build_patch_mesh`), the fog volumes (`tr_bsp.c:R_LoadFogs`: the brush's first six
sides as its box, the visible side's plane; a billboard's fog number is 0 in maps with no fog
and is not checked), and the light grid (`R_LoadLightGrid`: origin and counts from the world's
box and `gridsize`, dropped when the lump holds another count).

**Step 2, the classic picture (done; the `q3-look` lab).** `genres/brush/app/material_scene`
is the back end's arithmetic as data a vertex shader applies, `material_draw` and
`material.wgsl` the draw. What it reproduces, each checked against the original's frame:

- Pictures (`tr_image.c:Upload32`, `ResampleTexture`, `R_MipMap`): rounded DOWN to a power of
  two through the four-tap resample (quarter and three-quarter offsets, `>> 2`), `r_picmip`
  halvings where the image allows, the 2 × 2 box (`>> 2`; a one-texel-wide strip `>> 1`), levels
  by the same box; `GL_LINEAR_MIPMAP_NEAREST` is a linear filter with the NEAREST level, a
  no-mip image one level. The default image is 16 × 16 of 32 with a white rim, mipmapped.
- The light (`R_ColorShiftLightingBytes`), `tr.identityLight` 0.5 (`identityLightByte` 127), the
  capture's gamma table (`<< 1`, clamped). The frame has no alpha: a blend reading it reads 1.
  `r_ext_texture_env_add 0` on Linux, so two stages are joined only when they multiply
  (`MaterialOptions::merge_add` off).
- Colours (`tr_shade.c:ComputeColors`, `tr_shade_calc.c`): `CGEN_IDENTITY` 255,
  `IDENTITY_LIGHTING` and unset 127, `EXACT_VERTEX` the vertex, `VERTEX` its rgb halved (bytes
  truncated), `ONE_MINUS_VERTEX`, `WAVEFORM` (`RB_CalcWaveColor`: clamped, times identity light,
  truncated; noise is its base here), the world entity's colours 0 and `ONE_MINUS_ENTITY` 255,
  `LIGHTING_DIFFUSE` black on the world; alphas likewise, `AGEN_LIGHTING_SPECULAR` (the fixed
  light at −960 1980 96, fourth power), `AGEN_PORTAL` (distance over the range).
- Coordinates (`ComputeTexCoords`): `TCGEN_ENVIRONMENT_MAPPED`, vectors, then the moves in
  order: scroll (speed × time less its floor), scale, the matrix, stretch, rotate (sine and
  cosine off the table at −degrees × time), turbulence per vertex off the sine table. The tables
  are 1024 steps; the sine's is `sin(i × 360 / 1023)` degrees, so its last step closes the
  circle; an index is the place × 1024 truncated toward zero, masked.
- Order (`tr_main.c:R_AddDrawSurf`, the radix sort): the shader's sorted index (its sort, then
  its registration order: the order `R_LoadShaders` meets texture and lightmap pairs; a
  triangle soup registers with `LIGHTMAP_BY_VERTEX`), the entity, the fog number.
- The sky (`tr_sky.c`): sort 2, at depth range 1; `ClipSkyPolygon` per triangle with its 0.1
  on-plane tolerance, `MakeSkyVec`'s box at zFar / 1.75, the sides `rt bk lf ft up dn` mapped as
  `sky_texorder`, the box's colour `tr.identityLight` unrounded, then `R_BuildCloudData`:
  `FillCloudBox` on five faces with coordinates where the sight line meets a sphere 4096 +
  `cloudHeight` in radius (`acos` of x and y). The original keeps ONE cloud height for all skies
  (the last one parsed); ours keeps each material's own.
- Fog (`R_LoadFogs`, `RB_FogPass`, `RB_CalcFogTexCoords`, `R_FogFactor`, `R_CreateFogImage`):
  the colour as `ColorBytes4` at identity light, `tcScale` 1 / (8 × depth), s the view depth
  × tcScale + 1/512, t from the fog plane and the eye's side of it, the 256 × 32 fog image
  (alpha `255 × sqrt(step / 255)`), blended source alpha with depth equal (`FP_EQUAL`: sort up
  to opaque) or not-behind (`FP_LE`: fog contents), and `adjustColorsForFog` fading a blended
  stage's vertex colours. A fog with no visible side reads `fogDepthVector` uninitialised in the
  original; ours treats the eye as inside, which is what its comment says. q3tourney5 (all fog)
  went from 0% to 100% within 4 levels with this.
- Deforms (`RB_DeformTessGeometry`): wave (phase + (x + y + z) × spread, no spread at frequency
  0), move, bulge (the s coordinate × width + time × speed, in radians over the sine table) in
  the vertex shader, before colours and coordinates; `AutospriteDeform` and `Autosprite2Deform`
  on the CPU each frame (`sprite_quad`: the latter needs the file's own corner order, so the
  reader marks a surface whose triangles it turned, `Surface::turned`). `DEFORM_NORMALS` (noise)
  is not carried.
- **Brush models** (`R_AddBrushModelSurfaces`, `R_RotateForEntity`, the entity number in
  `R_AddDrawSurf`'s sort key): a view lists the models a game has placed (`PlacedModel`), each
  drawn through its own rows (`StageRecord::place`) with the eye in its space
  (`place_record`: the original's `or.viewOrigin`), the fog's two measures written for a vertex
  of that space (`fog_on_frame` with a place: the original adds the entity's origin and turns
  the vectors by its axes in `RB_CalcFogTexCoords`), sprites built with the eye's axes turned
  into it (`GlobalVectorToLocal`). Order: the material's place, then the model's place in the
  view's list (the world last, as entity 1023 sorts), then the fog. The lab's `--models=1`
  stands each at its entity's `origin`; a game gives the moving places.

- **Portals and mirrors** (`R_MirrorViewBySurface`, `R_GetPortalOrientations`,
  `SurfIsOffscreen`, `R_MirrorPoint`, `R_MirrorVector`, `R_SetupProjection`'s portal plane;
  the game's `SP_misc_portal_surface`, `SP_misc_portal_camera` and the client's `CG_Portal`):
  `material_portal.hpp`. The scene keeps every portal-sorted surface of the world with its
  plane (`ScenePortal`: a face's stored normal, read into `Surface::normal`, through its
  lowest-numbered vertex; a mesh's first triangle in the file's own corner order, which is why
  the reader's `turned` is undone) and the material's `portalRange`. A view lists what the game
  stands at them (`PortalPlace`). `portal_view` picks the first that `portal_seen` passes (all
  corners off one clip side: no; no triangle whose first corner's normal leans to the eye: no;
  a camera's nearest first corner beyond the range: no) and has a place within 64 units (of
  several, the one nearest the surface's middle: the original takes the first entity of the
  client's snapshot, which holds only what the player's place can see, so two mirrors in one
  plane in two rooms never meet there; a caller that lists every place of the map would
  otherwise hand a mirror the other room's place, and its sight with it);
  `through` carries the eye between the two frames in doubles and gives the plane to keep
  (`keep`: the shader discards what lies behind it, where the original sets a user clip plane
  on a fixed-function GL). The draw stages the same items twice (`stage_pass`), the portal's
  view into its own frame buffer with every cull turned about when mirrored (`flipped`: the
  original flips `GL_FRONT`/`GL_BACK` for `isMirror`) and the sprites' left negated; the
  frame's own pass loads the colour and clears the depth, as the original's second
  `R_RenderView` does (`RB_BeginDrawingView` clears depth only). One view a frame: the original
  stops at the first too, and refuses a portal inside a portal's view. The lab's `portals_of`
  does the game's half: no target is a mirror; a camera's look is its target's direction (or
  its `angle`, −1 up and −2 down) sent as one of the protocol's 162 directions
  (`classic::protocol::direction_index`, the original's `DirToByte`), its roll through 256ths
  of a turn (`clientNum`, then `skinNum` back in whole degrees), spawnflags 1 and 2 a spin of
  25 or 75 degrees a second (`frame`), 4 a still camera (`powerups` 0), else the sway
  (`sin(time · 0.003) · 4` on milliseconds). The sway reads the frame's clock, so a comparison
  shot needs the original's own time (`state.time`), which the lab already takes.

  Proof: 17 views on the seven stock maps with a portal surface (`q3ctf2`, `q3dm0`, `q3dm8`,
  `q3tourney6` mirrors; `q3dm0`, `q3dm7`, `q3dm11` cameras): mirrors 99.69% to 100%, cameras
  99.29% to 99.99% within 4 levels. Two cautions for comparison shots: with `r_drawentities 0`
  the original still leaves a closed door's old pixels on the frame (the area behind it is shut
  and nothing redraws them), so a view that looks at a door, directly or through a camera, is
  taken with entities drawn and scored with `--models=1`; and a spot inside a teleporter's
  trigger or outside the map moves the player (read `state.origin` back).

Scores on the 36 stock maps, two player starts each (70 views; `score.sh`), share of pixels
within 4 levels of the original's frame: least 96.74%, mean 99.90%, 67 views at 99.5% or more
(99.79% and 59 before patches were closed and thinned and sight left surfaces out). The
least is q3dm0's first view, and what parts there is the original's own leftover: the view faces
a closed door with entities off (the caution above); taken with entities drawn and scored with
`--models=1` it holds 99.78%. The least true difference is 99.06% (pro-q3tourney4's first view).

**Patches made to meet, and thinned (done).** `patch_seams.cpp` is `tr_bsp.c:R_StitchAllPatches`
and `R_FixSharedVertexLodError` as behaviour in another shape: a grid's four borders are one
record (a walk over its vertices and the level list its points number into), so each of the
original's four-by-four unrolled loops is one loop over pairs of borders; groups are found once
by the bits of the ball (`lodOrigin`, `lodRadius`), and two grids whose boxes stand apart are
never walked (no two of their points can lie within .1). What the original does that is easy to
miss: a grid stitches to itself (a border whose middle lies within .1 of an end); the backward
walk from a border's last point reads the level one past the table (whatever lies after the
allocation; ours takes 0, which the parity driver gets by zeroing its allocations); the inserted
line is the mean of its neighbours (`LerpDrawVert`, colours `(a + b) >> 1`) with the one point
moved onto the other grid's, and every normal of the grid is made again; `MAX_GRID_SIZE` 65
stops a grid growing. `R_MovePatchSurfacesToHunk` then moves every grid to permanent memory, and for the height
levels it copies the old table onto itself: the new table stays as allocated, all zero, so
`RB_SurfaceGrid` never leaves a row out. Ours keeps the row levels as cut in the map view
(`Map::patch_fine`, the `rows` values after a grid's `cols`) and the renderer thins columns only. At draw time `RB_SurfaceGrid` asks `LodErrorForVolume`:
`r_lodCurveError` (250) over the distance of the group's ball ahead of the eye along the view's
forward axis, less its radius, at least 1; a column stays when its level is at most that
(`patch_columns`; a brush model's patch is measured in the model's own space, as the original's
`backEnd.or` is). The frame draws a thinned run from the scene's vertices with indices of its
own (`run_drawn`, `Call::from` 2). `porting/parity/q3-patches/run.sh` now runs the original's
two passes too (cut out of the checkout's `tr_bsp.c`): 36 maps, 6,806 patches, 169,108 vertices
and every level equal (810 vertices came with the seams).

**Visibility (done).** The original walks the tree front to back (`tr_world.c:R_RecursiveWorldNode`)
through the nodes `R_MarkLeaves` marked from the cluster of `tr.viewParms.pvsOrigin` and the
refdef's area mask, culling nodes and then surfaces by the frustum. Ours asks the map view the
same question in one call (`potentially_visible` from the eye's leaf, with the open areas) and
tests each surface's box against the picture's edges (`run_drawn`); the order drawn is the
scene's runs', not the walk's, as before. A portal's view takes its sight from the camera
(`e.oldorigin`), a mirror's from the portal entity's origin (for a mirror the two are equal:
`tr_main.c:R_GetPortalOrientations`), and only a portal surface on the eye's draw list is ever
looked through, so one behind a wall no longer costs a view. An eye in solid or outside the map
sees every surface in both. Scored over the 70 views with sight on: three rose (q3dm7's first
from 99.95% to 100.00%: a fogged patch seen through a gap that the original's visibility
leaves out), none fell, mean 99.895%. Triangles a frame, two views a map, everything drawn
against sight: q3dm1 17,003 to 4,789; q3dm6 22,506 to 2,840; q3dm7 28,718 to 4,169; q3dm12
49,825 to 6,563; q3dm17 7,738 to 4,756; q3tourney2 16,305 to 4,051; q3ctf4 7,242 to 4,613.

**Not carried yet.** A portal on a brush model that has moved, and a portal's view inside
another's (the original refuses that too); `SURF_NODRAW` patches are still cut (a renderer skips them by the flag);
the
light grid on models (M65e); `GL_CLAMP`'s border on a clamped picture's edge; noise waves; video
maps; flares (`r_flares` is 0 by default).

### M65g: the module and the shared records

The original's three programs (`code/game`, `code/cgame`, `code/q3_ui`, built as QVMs) become
native libraries of the module (`q3/server`, `q3/client` and `q3/hud`, `q3/menu`); what `bg_*`
shared between them becomes plain data and pure functions in `games/shooters_edge/classic` (`q3_state.hpp`,
`q3_move.hpp`, `q3_arms.hpp`, `q3_body.hpp`), so remix and the other games' rules can read them
without linking the module. The QVM (`genres/progs/qvm.hpp`) only hosts community mods.

**The shared records** (`games/shooters_edge/q3/defs/q3_state.hpp`, asked for by the wire's thread): `Q3Command`
(`usercmd_t`, 24 bytes), `Q3Trajectory` (`trajectory_t`, 36), `Q3EntityState` (`entityState_t`,
208) and `Q3PlayerState` (`playerState_t`, 468), field for field in the original's order, so:

- the wire's `netField_t` tables address a field by `offsetof` in ours;
- the QVM host copies a record into a module's memory whole (the VM's `int` and `float` are
  32-bit and little-endian, as ours);
- the move steps a `Q3PlayerState` by a `Q3Command` directly, with no second "packed" form.

Names are ours (`move_type` for `pm_type`, `entity_flags` for `eFlags`, `type` for `eType`,
`model` for `modelindex`, `client` for `clientNum`); the meaning of values (the `PM_`, `PMF_`,
`EF_`, `EV_`, `STAT_`, `PERS_`, `PW_`, `WP_` sets) is declared by the piece that sets them:
the move's header for what the move reads and raises, `q3_arms.hpp` and `q3_body.hpp` for
weapons, powers and stats.

**The build.** A game module is a child of `games/shooters_edge/` with its own `LICENSE.md`; its
`<id>/<layer>/*.cpp` (layers `server`, `net`, `client`, `bots`, `hud`, `menu`) join that layer's
library. A table row is `<id>/<layer>/<id>_module.cpp` defining `<id>_<table>` as before. Tests
are `tests/shooters_edge_q3_*_test.cpp` and leave with the module when `SE_GAMES` omits it.

### M65h: the move (done)

`games/shooters_edge/q3/defs/q3_move.hpp`: `bg_pmove.c` and `bg_slidemove.c` as one pure function stepping a
`Q3PlayerState` by a `Q3Command` over a world callback (a box trace with a contents mask, the
contents at a point), raising the move's events into the state. `q3_move.cpp` is the body
(`PmoveSingle` and everything it calls but the slide and the ground), `q3_collide.cpp` the
collision (`PM_SlideMove`, `PM_StepSlideMove`, `PM_GroundTrace`, `PM_CorrectAllSolid`,
`PM_GroundTraceMissed`, `PM_AddTouchEnt`), meeting at `q3_move_step.hpp` (`pml_t` and `pmove_t`
as one `Q3Step`). `q3_defs.hpp` holds `bg_public.h`'s enumerations in our names, `q3_items.hpp`
`bg_itemlist`.

Held bit for bit by `porting/parity/q3-move/` (its README says how): the original's files compiled
unchanged by `q3lcc` and `q3asm` with a small `vmMain`, run on our QVM, the traps answered from
our world and libm. First run: 0 lines differ. What had to match and how:

- `VectorNormalize`, `VectorLength`: `sqrt` in double of float products summed in float, rounded
  to float (`sh::root_of`).
- `AngleVectors`: `sin`/`cos` of `angle * (M_PI*2/360)` with the factor a FLOAT (0x3C8EFA35), the
  call in double, the result rounded to float; products in float in the written order.
- `trap_SnapVector`: round half to even to a whole number; a zero result is +0 (`q3_snap`).
- `trace.entityNum` of a world hit: `ENTITYNUM_WORLD` when `fraction != 1`, else `ENTITYNUM_NONE`
  (the server's `SV_Trace`).
- `PMF_TIME_LAND` is set and never read by the move.

From `bg_misc.c`: `BG_TouchJumpPad` is `q3_touch_jump_pad` (harness command 7; in the module
`vectoangles`' pitch is float arithmetic throughout, so ours is too).

### M65i: weapons and items as data (done)

`g_weapon.c`, `g_missile.c`, `g_combat.c`, `g_items.c` and the item half of `bg_misc.c` as plain
steps with no entities and no world in them, so the rules (M65j), prediction and remix call the
same code:

| Ours | The original's |
| --- | --- |
| `q3_arms.hpp`: `kQ3Arms`, `q3_missile`, `q3_refire_ms` | the constants spread through `g_weapon.c`, `g_missile.c` and `PM_Weapon`'s `addTime` switch (which now reads the rows) |
| `q3_muzzle`, `q3_bullet_end`, `q3_shot_event_aim`, `q3_pellet_ends`, `q3_snap_towards` | `CalcMuzzlePoint`, `Bullet_Fire`'s end, `weapon_supershotgun_fire`'s `origin2`, `ShotgunPattern`, `SnapVectorTowards` |
| `Q3Rand`, `q3_seeded_spread` | `rand`/`random`/`crandom` (bg_lib), `Q_crandom` |
| `q3_launch`, `q3_bounce`, `q3_hit_ms` | `fire_*`'s trajectories, `G_BounceMissile` |
| `q3_trajectory.hpp`: `q3_at`, `q3_rate_at` | `BG_EvaluateTrajectory`, `BG_EvaluateTrajectoryDelta` |
| `q3_body.hpp`: `q3_hurt` | `G_Damage` on a client with `CheckArmor` (no team rules, no death: the caller's) |
| `q3_blast_distance`, `q3_blast_points`, `q3_blast_dir` | `G_RadiusDamage`'s loop body |
| `q3_can_grab`, `q3_touches_item`, `q3_pick_up` | `BG_CanItemBeGrabbed`, `BG_PlayerTouchesItem`, `Pickup_*` |
| `q3_second`, `q3_spawn_loadout` | `ClientTimerActions`, `ClientSpawn`'s loadout |
| `q3_item_roles.hpp` | ours: `bg_itemlist`'s classnames onto remix's roles |

Held by `porting/parity/q3-arms/` (its README says how and what it found). The shared code is
called as it is; the server-only routines cannot be compiled without the whole game, so their
arithmetic is copied into the harness statement for statement. First run: 0 of 6,131 lines differ.
What had to match:

- `SnapVector` in game code is the MACRO (`(int)v`, toward zero), not the move's trap (halves to
  even).
- `ceil( take * ARMOR_PROTECTION )`: float product, the host's `ceil` on a float. 100 gives 66.
- `damage *= 0.5` on an int: to float, times, back toward zero.
- `fire_grenade` normalizes twice; `G_BounceMissile`'s `hitTime` is `int + int * float` summed in
  float.
- `random()` divides by `(float)0x7fff`; `Q_random` by `(float)0x10000` of the low 16 bits.

Left for M65j: `G_Damage`'s team and death half, the traces (`Bullet_Fire`'s loop,
`weapon_railgun_fire`'s unlinking walk, `Weapon_LightningFire`, `CheckGauntletAttack`,
`G_RunMissile`, `CanDamage`), `RespawnItem`, `Drop_Item`, the holdables' use, and wiring
`kQ3GameItems` into `profiles/remix.hpp`'s `kGameItems`. The whole `qagame` module run on our QVM
is that row's oracle.
