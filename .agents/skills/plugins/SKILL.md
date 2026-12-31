---
name: plugins
description: "Use before writing or moving code in gameengine2 to decide where it lives (engine/, genres/<name>/, kits/<name>/ or games/<game>/), and to add a plugin, move code between the three, or change a plugin's dependencies. The classification test, the plugin layout, ge_add_genre, the checks, and what moving code owes."
---

# Engine, plugin or game

The engine is not a ski engine. Generic code lives in `engine/`, reusable code of a genre or a
world (racing, a map format, a player's move) lives in a **plugin** that any game of
that kind can link, and only what makes Fall Line Fall Line lives in `games/fall_line/`. The
contract is stated once in [`docs/architecture.md`](../../../docs/architecture.md) § Plugins;
this skill is the procedure.

## Classify before the first edit

The rung a piece belongs on (engine, genre, kit, the classic layer, the shell, a game module) is
the `layering` skill's checklist: run it first. This skill then builds the home it picks.
When in doubt between plugin and game, choose the game: moving code down into a plugin later is
a small PR, and G4 (only what the demo game needs) still holds inside a plugin; the `layering`
skill's baseline is the exception, which starts in the engine.

For a piece of a classic game, read its system's page first (`docs/porting/<system>.md`): it lists
the shared files already there, each game's file beside them and the hook points a new game fills,
so most "new" pieces turn out to be a row, a field or an adapter call. A PR that lifts a benefit or
leaves a drawback adds its line to that page and to `docs/porting/ledger.md`.

Words: a plugin may use its world's words (a ski plugin says skier, piste, gate). It never uses
one game's: no game's name, mode, string or pinned seed. An engine module uses neither, only the
mechanism's (vehicle, checkpoint, track).

## Add a plugin

1. Pick the name: one lower-case word (`racing`, `mountain`, `skier`). It is the directory, the
   namespace `ge::<name>`, the target `ge_<name>`, the skill and the test prefix at once. It must
   not equal an `engine/` or `games/` directory.
   Pick the root: `genres/` for a genre, `kits/` for a kit, `games/<game>/kits/` for a kit only one game links (Fall Line's
   ski kits) (§ Classify before the first edit).
   Below, `<root>` is that directory.
2. `<root>/<name>/CMakeLists.txt` is one call naming every dependency:
   `ge_add_genre(<name> ENGINE core PLUGINS racing)`. `cmake/Genres.cmake` defines it; the root
   build finds the directory by itself.
3. Sources go in `<root>/<name>/`, or in `<root>/<name>/<module>/` when the plugin has more
   than one module (`mountain/mapgen/`, `mountain/analysis/`), and include each other as
   `"<name>/<file>.hpp"` or `"<name>/<module>/<file>.hpp"`.
   The simulation half is held by `make libm-check` like the engine's core.
4. The skill: `.agents/skills/<name>/SKILL.md` and `.lessons/.gitkeep`, routed from AGENTS.md's
   Skills table and listed in `.agents/skills/README.md` under Plugins. Every file in the plugin
   names `<name>` first in its `ge:skill` line.
5. Tests: `tests/<name>_<topic>_test.cpp`, goldens `tests/golden/<name>_<topic>.txt`. A test links
   the plugins its includes reach (`cmake/TestLinks.cmake`); nothing to wire.
6. Labs: `<root>/<name>/labs/` (not compiled into `ge_<name>`), registered through the lab
   contract (`docs/labs.md`, the `labs` skill), with `owner = "plugin:<name>"`.
7. A presentation half (draw passes, sound beds) goes in `<root>/<name>/app/`, built as its own
   `ge_<name>_app` target: name the engine targets it needs in the call's `APP` list
   (`ge_add_genre(skier ENGINE core PLUGINS mountain APP audio)`). The simulation target never
   links them, and `tools/check-plugins.mjs` holds `app/` and `labs/` includes to `APP`. A game
   links `ge_<name>_app` from its own presentation library (`fall_line_sound`). A half whose
   `APP` list names a target the build does not make (`render` without `GE_GPU`) is skipped, its
   shaders sit under `if(TARGET ge_<name>_app)` and the tests that include it skip: configure once
   with `-DGE_GPU=OFF` to see it vanish cleanly.
8. Add the plugin's row to AGENTS.md § Where things live, run `make index` and `make agents-check`.

## Move code between homes

0. **The licence gate first**: `node tools/lift.mjs plan <files> --to=<dir>` (`lift` skill). Only
   a `direct` answer continues here; GPL code bound for an MPL directory is rewritten through the
   clean room, never moved.
1. `git mv` the files (so history follows), then rewrite includes and namespaces with one `sed`
   over the moved files and their tests.
2. Retag: `ge:skill` names the new owner; test and golden files take the new prefix
   (`tests/golden/<name>_*.txt`, and the `porting/parity/` script that writes them).
3. `make test`, `make agents-check`, `make libm-check`. A move changes no bits: every golden
   and every reached lab digest passes unchanged (`labs <id> --smoke --check-digests=tests/digests`).
   Move verbatim first; change behaviour in a later PR. A piece that reads a file format splits on
   what it reads: the format-free half to its rung, each reader's call beside its reader
   (`engine/overview` with `kits/bsp/app/overview_floors` and `kits/morph/overview_mesh`).
4. Update AGENTS.md's table, `porting/README.md`'s layout map when a whole directory moved,
   and any skill or lesson `scope:` that names the old path.
5. Tell every open thread that edits the moved files where they went (the old path, the new
   path, the namespace sed), because their branch will not rebase cleanly by itself.

## Change a plugin's dependencies

Add the engine target or plugin to its `ge_add_genre` call. `tools/check-plugins.mjs` fails an
`#include` the call does not declare, a cycle between plugins, and any engine file that includes
a plugin. A cycle means the shared part is its own plugin, or belongs in the engine.

## Registration is the build, not the run

There is no run-time plugin registry and no static-initializer self-registration: linkers drop
unreferenced objects from static libraries, the order across translation units is unspecified,
and both break determinism. A plugin exposes plain functions and data; the game links its target
and calls them from its own `create_game` and `step`, in one order, stated once there.
