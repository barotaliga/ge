---
name: write-code
description: "Use on every code change in gameengine2. How C++ is written here so the next agent can find and change it: the clean-slate rule (no legacy references), file shape and naming, the ge: discovery tags and docs/index.md, data-first design, comments, the edit loop, the line cap (a file over 1000 lines is split into files of 500 to 800; 2000 is the hard cap), and the structure check."
---

# Write code

The reader is always an agent with no context. Write so that a grep finds the answer
and the file explains itself.

## A clean slate: no legacy references

The engine and its games stand on their own. Code that was carried over from a reference
source is written, commented and tagged as if it had been written here first:

- **Never** name, outside `porting/`, the reference repositories or kit, the reference
  language or its files and identifiers, the reference as an authority, or a file's
  provenance; never justify a choice by what a reference runtime does. This holds for
  comments, `ge:` tags, docs, skills, lessons, the Makefile, CMake, CI, commit messages and
  PR titles. `make agents-check` fails on the words (`tools/agents-index.mjs`, `LEGACY`).
- **The games Shooter's Edge plays are not references: name them.** Quake, QuakeWorld, Quake II,
  Quake III Arena and Doom in prose and player text; `q1`, `qw`, `q2`, `q3`, `doom` in code,
  files and labs; never "the sequel" or "the first game" (`docs/shooters-edge.md` § The games'
  names). Only the build files, which name our product, may not carry them (`BRANDING`).
- **Say what the code does and why, in the engine's terms.** Not "rounds like the
  reference's rounding" but "rounds halves toward +inf (round(-2.5) == -2)". Not "the
  reference's message text" but "the finding's text is part of the golden". Not "matches
  the reference bit for bit" but "held bit-exact by `tests/golden/<name>.txt`".
- **The link to the reference goes in `porting/map.md`**: one row per engine file, sorted
  by path, with the reference module and the reference identifiers it covers. `make find`
  searches it, so a reference name still finds the engine file while porting lasts. Add the
  row in the PR that adds the file; move it when the file moves.
- **A porting note goes in `porting/`**: a semantics trap of the reference language, why a statement order is kept,
  a difference measured against the reference. If the code needs the reason to be safe to
  change, state the reason as a fact about the engine (an invariant, a golden that holds it).

## The language

The engine and every game on it are C++20. Nothing else enters the tree except:

- **platform glue a store demands**, as little as possible: Swift or Objective-C for Apple's shell, Java or
  Kotlin for Android's, and the few lines of script a hub's page needs to start the web viewer (`docs/hub.md`);
- **the repository's own checks**, small Node and shell scripts under `tools/`, which ship in no game;
- **Python that never runs in a game and that CI never runs**, each with its output committed and read in C++:
  the Blender builders of models (`assets` skill), the map SDK (`tools/mapsdk`, `map-design` skill, standard
  library only), the bots' trainer (`kits/shooterbots/train`, `docs/goals/M82.md`) and the texture reader's
  (`engine/blueprint/train`, `docs/goals/M127.md`);
- **mods' bytecode**, run by `kits/quakec` for compatibility only (a `.dat` or a `.qvm`). No QC of our own: our rules are
  C++ (`docs/mods.md`), and the only QC left is the VM's test fixtures, built inside their tests.

Nothing about a reference's architecture carries over (its layers, files, state, names, data formats): each design is
decided here and recorded in `docs/architecture.md`. A golden that pins a carried-over module's bits pins the result, not
the structure round it.

## File shape

- **One subject per file.** The first comment says what the file owns and where its test
  is, then ends with the file's `ge:` tag block (§ Discovery tags).
- **Files of 500 to 800 lines; over 1000 is split; 2000 is the hard cap.** A file past 1000
  lines is split by subject into files of 500 to 800 lines (the maintainer's rule, 2026-12-10):
  the 2000 cap is the backstop that fails the build, never the size to aim for.
  `tools/check-agents.sh` warns about a file past 1000 lines and fails one past 2000, unless it
  carries `agents:allow-large-file: <reason>` (generated data, a vendored library). Split along
  the file's own subjects (a page of the menu, a family of monsters, a pass of the draw), each
  new file with its own `ge:` tags and test line, and in a PR of its own: a split changes no
  behaviour and moves no golden or digest. How to split one is the `split-big-files` skill, which the check and the size hook
  (`tools/size-guard.mjs`, after every Edit or Write) name.
  A game repo's cap is `ge doctor`'s (`kLineAdvice`, `kLineCap` in `engine/cli/ge/doctor.cpp`): the
  numbers change in both places at once.
- **Headers declare the whole API with comments.** Small hot math is `inline` in the
  header. Everything else is declared in `.hpp` and defined in `.cpp`.
- **Names**: `snake_case` for files, functions and variables; `PascalCase` for types;
  `kConstant`. Units go in names or comments (`speed_mps`, `cell_m`, `dt_s`).
- **Namespaces**: `ge::<dir>` for the engine (`ge::core`), `ge::<plugin>::<dir>` for a
  plugin (`ge::mountain::mapgen`), `fall_line::<dir>` for the demo game.
- **One name, four places.** A module `engine/<dir>/<name>.hpp` (or
  `genres/<plugin>/<dir>/<name>.hpp`, `kits/<plugin>/<dir>/<name>.hpp`, `games/fall_line/sim/<dir>/<name>.hpp`, by the
  `plugins` skill's test) has its test `tests/<dir>_<name>_test.cpp` and its golden table
  `tests/golden/<dir>_<name>.txt` (a plugin's: `tests/<plugin>_<name>…`). Knowing one name
  gives the others.

## Discovery tags

Agents find code by grep. Every source file (`engine/`, `genres/`, `kits/`, `games/`, `tests/`, `tools/`) ends its
leading comment with a block of `ge:` lines, which `make index` turns into
`docs/index.md` (generated in each checkout, never committed) and `make agents-check` holds:

```cpp
// THE SEEDED STREAM. Every random draw in a simulation ... (the prose header)
//
// ge:summary The seeded stream (mulberry32): every random draw in a simulation
// ge:keywords prng rng random seed mulberry32 next range chance pick pick_index create_rng
// ge:skill determinism
// ge:test tests/core_prng_test.cpp
#pragma once
```

| Tag | Required | What |
| --- | --- | --- |
| `ge:summary` | yes | One line, under about 100 characters: what the file owns. It is the file's row in the index. |
| `ge:keywords` | yes | Space-separated, lower case: CONCEPTS in kebab case (`value-noise`, `fixed-step`) and the file's own identifiers (`sample_field`). Include the synonyms an agent would type (`rng random prng`). A capital fails the check: a reference identifier goes in `porting/map.md`. |
| `ge:skill` | yes | The skill(s) that own the subject, space-separated; each must exist. A file in `genres/<name>/` or `kits/<name>/` names `<name>` first (`tools/check-plugins.mjs`). |
| `ge:test` | when one exists | The test file(s) that hold it; each must exist. |

- Use `#` instead of `//` in shell scripts. Tags must sit in the first 60 lines
  (`SCAN_LINES` in `tools/agents-index.mjs`): a header comment that grows past them loses its
  last tags ("missing ge:skill"), so shorten a paragraph above the block, never reorder the tags.
- A tag line stays within 100 columns. Wrap by repeating the tag: repeated tags' values are
  joined. `.clang-format`'s `CommentPragmas` keeps `make fmt` from reflowing a `ge:` line (it used
  to wrap an over-long `ge:keywords` line into an untagged comment, pull the next tag up into it,
  and agents-check then failed with "missing ge:skill"), so a long line stays long: wrap it by hand.
- Keywords name what the file HAS, not what it skipped.
- `docs/index.md` is gitignored: `make index` (or `make agents-check`) rewrites it in your
  checkout after a tag changes, and nothing commits it.
- A `.cpp` beside its `.hpp` carries its own block; its summary says what the definitions add
  (the module state, the codec) rather than repeating the header's.

To search: `make find Q="word word"` lists every file, skill, lesson and porting-map row matching any word
(case-insensitive, substring). `grep -rn "ge:keywords.*<word>" engine games` does the same for
files alone. When a search misses, add the word you tried to the right file's `ge:keywords`
(the `skill-reflection` skill, question 6).

## Design

- **The right rung first.** Before a new file or function, run the `layering` skill's checklist:
  the lowest rung whose every user takes it unchanged; mechanism, meaning and look split.
- **Data first.** POD structs, explicit arrays, free functions. No inheritance, no
  virtuals on hot paths, no singletons and no hidden globals. Module state, when
  there must be some, sits in one `.cpp` and its header says so.
- **No allocation in a step or a frame.** Reserve at create time.
- **State each answer once.** Before you write a helper, grep for one. If the same
  rule would live in two places, it belongs in one function that both call.
  `docs/tree.md` § Stated once lists the big ones.
- **Only what the game needs.** No speculative parameters, options or abstractions.
- **Nothing defined that nothing calls.** A `*_name` helper for an enum, a getter "for later": write
  it when its caller lands. `make dead-code` (`tools/dead-code.mjs`, printed by precheck) lists
  what the build defines and nothing calls; delete what it names in your files, or keep it in its
  `KEEP` list with the open row that will call it.
- **A float gets float literals.** `w.forward = flip ? 0.0f : 1.0f`, never `flip ? 0 : 1`, and
  the same for an argument (`arc(p, seen ? 9.0f : 7.0f, ...)`) and a braced pair (`{0.0f, v}`):
  MSVC's `/W4 /WX` reads an int ternary into a float as C4244 and fails the Windows row, while
  GCC and Clang pass it (both arms fit a float exactly), so precheck never sees it. It has
  ejected bot PRs from the queue twice.
- **Errors are prompts.** A message names what failed, where, and the next action
  (`docs/architecture.md` § Diagnostics).

## What the other compilers refuse

Precheck is GCC on Linux; the macOS (Apple Clang), Windows (MSVC `/W4 /WX`) and web (Emscripten)
rows run on main only, so what they refuse lands green and stops main a merge later. Write it
their way from the start:

- **Include every standard header a file uses.** GCC's headers and Apple's libc++ pull in
  `<cstdlib>`, `<algorithm>` and `<cmath>` through others; Emscripten's libc++, Linux Clang and
  MSVC do not. A library newly linked into a web target: `cmake --build build/web --target <lib>
  -- -k 0` lists every such file at once.
- **No `std::from_chars` into a `double`** (deleted in Apple's libc++): check the characters, then
  `strtod`. **No helper named like a standard algorithm** (`distance`): MSVC's ADL picks `std::`'s.
- **No `"\u200b"` in a plain string**: MSVC writes it in the machine's code page and refuses one that is
  not in it (C4566). Write its UTF-8 bytes, `"\xe2\x80\x8b"`, and name the character in a comment.
- **A float is no condition**: `scale == 0`, never `!scale` (Apple Clang's `-Wfloat-conversion`).
- **GCC's `-Wconversion` is the strict one the other way**: `0.004f * float(i)` for an `int` `i`,
  `static_cast<double>(n)` for a 64-bit count into a double; Apple Clang passes both, the queue's
  GCC row ejects them. GCC 13's `-Wdangling-reference` fails a `const T&` bound to a call given a
  temporary.
- **MSVC's C4244 and C4611**: give a value its type (`std::exchange(b, uint8_t{0})`, float
  literals, above); `setjmp` needs `#pragma warning(disable : 4611)` round its one function.
- **An aggregate member skipped in a designated initializer has a default** (`Filter filter{};`):
  GCC's `-Wmissing-field-initializers` fails it, Clang says nothing.
- **A lambda's locals are named apart from the enclosing ones**: GCC's `-Wshadow` fails what Apple
  Clang passes without `-Wshadow-all`.
- Before marking ready a PR that adds whole files, pass them through the container's clang with
  the tree's flags (`make clang-syntax BASE=origin/main`); a PR that fears Windows takes the
  `full-ci` label.

## Comments

They explain WHY and the contract, not what the next line does, in the engine's own terms
(§ A clean slate). When a carried-over module had a reasoning comment that explains a
non-obvious choice, restate the reason as a fact about this code. Delete any comment the
code now makes obvious.

## The edit loop

1. Write the test first when the behaviour is defined by a golden table (`testing` skill).
2. Make the change.
3. Build and run only the affected test executables:
   `make test T=<topic>_test` (it builds the module's `tests_<module>` executable and runs that
   file's cases, `--file=<topic>_test`).
4. Before committing: `make fmt`, `make test`, `make agents-check` (the
   `commit` skill).

`make lint` (clang-tidy's bug-finding checks, in parallel) runs in CI. `make lint
BASE=origin/main` checks only what your change reaches, in seconds; run it before a push.
