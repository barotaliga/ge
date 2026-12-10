---
name: split-big-files
description: "Use when a source file in gameengine2 is past 1000 lines: when `make agents-check`, precheck or the size hook names it, before adding lines to one, and for the M97e rows. Splits the file by subject into files of 500 to 800 lines, with no change of behaviour, so the offender ends below 1000 (a file past the 2000 hard cap must, in the same PR). The subject map, the shapes a split takes (functions by subject, one long function cut into steps, tables apart, tests and labs by group), helpers made shareable without ODR clashes, the tags and the build, the proof that nothing moved, and what never counts as a split."
---

# Split a big file

The maintainer's rule (2026-12-10): **a file past 1000 lines is split into files of 500 to 800
lines.** 2000 is the hard cap that fails `make agents-check`; it is the backstop, never the size to
aim for. Agents find code by file name and `ge:` tags, and a file of one subject is one an agent can
read whole and change safely.

Who sends you here: `tools/check-agents.sh` (a warning past 1000, an error past 2000, in
`make agents-check` and precheck), the size hook (`tools/size-guard.mjs`, run after every Edit or
Write in a Claude Code session: it names the file and this skill), or a row of M97
(`docs/goals/M97.md` lists the files). The hook runs only in a session started in this checkout
(its `.claude/settings.json`); a session started above it asks by hand:
`node tools/size-guard.mjs check <file>`.

## 0. Before the first edit

- **The licence tier.** A file in a GPL directory is GPL code, so a split of it is GPL work: a
  session that splits it reads that code and then writes only to directories of that licence
  (`lift` skill § One licence per session). Split MPL files and GPL files in different sessions.
- **The offender first, in its own PR.** Do not split mid-feature: finish or park the feature,
  split on a fresh branch from main, land it, then go on. A split PR changes no behaviour, so a
  reviewer reads it as moves.
- **Nothing to aim at but subjects.** Read the whole file once. Note the bit you came to change;
  you will put it in the right new file after the split lands.

## 1. Map the subjects

List the file's top-level pieces with their line ranges (`grep -n '^[A-Za-z].*(' file.cpp`, the
`namespace` and `struct` lines, the section comments). Then group them by what they are about, not
by where they sit:

| What you find | Its new home |
| --- | --- |
| Functions about one thing (a page of a menu, a family of monsters, a pass of a draw, a message of a protocol) | `<file>_<subject>.cpp`, the public header unchanged |
| One very long function (a `run_main`, a frame, a big `switch`) | Its stages as named functions over one state struct, each stage group in its own file; the long function becomes the short list of calls |
| Tables and constant data (item lists, frames, names, shader text) | `<file>_tables.cpp` / `<file>_data.cpp` behind a function that returns a span |
| Helpers several groups use (`static` functions, an anonymous namespace) | `<file>_internal.hpp` (not part of the public API), declared in a `detail` namespace named for the file |
| A header with several APIs | One header per API; the old header includes them for one PR only if callers need time, else callers are updated in the same PR |
| A test file | `<topic>_<group>_test.cpp`, one per group of TEST blocks; a shared fixture in `tests/<topic>_fixture.hpp` |
| A lab | The lab's registration, flags and run stay in `<lab>_lab.cpp`; its scenes, shots and measurements move to `<lab>_<part>.cpp` beside it (`*/labs/`) |

Aim each piece at 500 to 800 lines. Three pieces of 650 beat one of 900 and one of 1000. A piece
under 300 lines is fine only when its subject really is that small; do not make crumbs.

## 2. Move, do not rewrite

- Cut and paste whole functions, in order, with their comments. Do not reformat, rename, reorder
  arithmetic or "tidy while you are there": a split that also changes code hides the change. The
  determinism contract holds the order of every floating-point operation (`determinism` skill), and
  a moved function compiles to the same code only if it is the same text.
- A `static` function or one in an anonymous namespace that two new files need goes into the
  internal header as an `inline` function or a declaration in `detail::<file>`. Grep the
  namespace for the name first: two structs or functions of one name in one namespace, in two
  headers no file includes together, link into the `labs` executable and break it at run time
  (`write-code` lesson "two structs of one name in one namespace").
- A file-level `static` variable that both halves touch becomes one definition in one `.cpp` and an
  `extern` in the internal header; never two copies.
- Keep the public header's API as it is. A caller outside the file changes only when a header
  splits.

## 3. Every new file is a whole file

- The leading comment says what this piece owns (one sentence), then the `ge:` block:
  `ge:summary`, `ge:keywords` (the old file's words that belong to this piece, plus the words you
  would search for), `ge:skill` (the old file's), `ge:test` (the old file's test, or the split
  test). Trim the old file's summary and keywords to what stayed (`write-code` § Discovery tags).
- The build finds new files by glob in nearly every directory (`file(GLOB ... CONFIGURE_DEPENDS)`);
  where a `CMakeLists.txt` or `module.cmake` lists sources by name, add them there. A new test file
  under `tests/` is picked up by name.
- `porting/map.md`: a row that names the old file names the new file that holds the piece.

## 4. Prove nothing moved

1. `node tools/change-scope.mjs` says what the change reaches; build that (`make build` or the
   game's `make build:<game>`), with no new warning.
2. The file's tests (`make test T=<name>`) and, for code a lab runs, its digests
   (`ge digest --affected`): every golden and digest unchanged. A changed digest means the split
   changed code: find it and put it back.
3. `make precheck` (fmt, agents-check: the new files' tags and sizes, lint, gpl-trace for a GPL
   file: a split moves code between files, so the trace is held for each new file).
4. `wc -l` the old file and every new one: none over 1000, the old file below 1000, most pieces
   500 to 800. Say the numbers in the PR.

## 5. What never counts as a split

- `agents:allow-large-file` to silence the check. It is for generated data and vendored
  libraries only (the moon's tables, a vendored parser), with the reason in the comment.
- Shrinking by deleting comments, joining lines, long lines, or macros that hide code.
- A piece named `_part2.cpp` / `_more.cpp` / `_misc.cpp`: a piece is named for its subject. If you
  cannot name it, the map in § 1 is not done.
- Moving the bulk into a header to get it out of the `.cpp`.

## 6. The PR

`refactor(<scope>): split <file> by subject` (conventional commit, scoped by directory), the
`no-changelog` label, the line counts before and after, and the M97e row it serves. One offender
a PR, or one family of small ones in one directory. A thread with many offenders lands them one
after another, merging `origin/main` between, since other threads edit the same big files.
