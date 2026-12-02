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
| `genres/classic` (GPL) | Its content row (`content/profile.hpp`: `baseq3`, its packs in name order), its items' roles (`item_roles`: its `Reads` and `Spawns`), its protocol where it shares the family's channel (sequences, qport, fragments), the classic look's rows for it | protocol family and content layer shared by Quake and Quake II |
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
