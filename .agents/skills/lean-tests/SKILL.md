---
name: lean-tests
description: "Use when a feature or a milestone row is done and the labs and tests written to prove it are still in the tree, and whenever asked to prune (\"prune the tests\", \"slim the labs\", \"make CI faster\", M97b and M97d): retire the proof labs and tests, keep a few targeted, long-standing regression tests in their place, and measure the CI time and the coverage before and after. Says what always stays (goldens, digests that guard a golden, the classic pixel match, a fixed bug's case), what goes, how a lab is retired (smoke \"off\" or deleted), how proof tests are folded into regression tests, and what the PR shows."
---

# Lean tests

The maintainer's rule (2026-12-11): **the labs and tests that proved a feature "done" are removed
afterwards, and rewritten into a few targeted, long-standing regression tests**, the kind mature
projects keep: not many, each one there to catch a regression someone would otherwise ship. The
suite stays lean so CI stays fast and an agent can read what a module's tests hold.

Load it in two moments:

- **At the end of a feature** (the row's last PR, before `commit`): the proof labs and tests that
  row added are folded down in that PR or the next.
- **Invoked to prune** a part of the tree (a module, a plugin, a game, or everything): § The prune
  below, one area a PR.

## What always stays

Never cut these, whatever the numbers say:

- **Golden tables** (`tests/golden/`) and the tests that read them: the determinism contract.
- **A lab digest that guards a golden** or the classic pixel match (`r_quality 0` against the
  originals): its smoke run stays, slimmed if it is slow, never `off`.
- **A fixed bug's failing case**: the shortest input that showed the bug, as a TEST block.
- **A public contract**: what a consumer of the engine relies on (a file format's refusals, the
  `ge` answer's shape, the C ABI of mods), one check a promise.
- **A platform guard**: a test that exists because one OS or compiler differed.

## What goes

- **A proof lab** of a finished feature: it answered "does it work, does it look right" once, the
  row is done, and nobody reads its pictures any more. Its digest only says "nothing moved", which
  a test says faster.
- **A lab and a test of one subject that check the same thing** (97 subjects had both on 12-10):
  keep the test; the lab keeps its pictures for a person to look at, with no smoke run.
- **Step-by-step tests** written while building: one TEST block per small step of the work, each
  re-checking the steps before it. Fold them into the few checks of the finished behaviour.
- **A test whose lines other tests cover too** (M97d's coverage run lists them), holding no
  golden, no pixel match, no bug case.
- **A copy of another test** across games or modules: one table-driven test over the cases.

## Retiring a lab

| The lab is | Do |
| --- | --- |
| Still useful to look at by hand (a look, a tuning sweep) | Keep it; set `smoke` to `"off"` (`kNoSmoke`, `engine/lab/lab.hpp`): CI skips it, `labs --write-digests` drops its digest file, it still runs by name |
| Only a proof that something worked once | Delete it, its digest file (`tests/digests/<id>.txt`) and its row in the docs that list labs |
| Slow but guarding a golden or the pixel match | Keep the smoke run; cut its smoke flags (fewer shots, smaller frames, fewer seeds) until it takes a few seconds |
| One of a family that differ only in a parameter | Fold into one lab with a flag; one smoke run over the cases that matter |

A lab named in a milestone row's `Labs:` line that is cut: say so in that row's file (the row is
done; the line records what proved it, and the PR that retired it).

## Writing the regression tests

- **One test executable a module** (M97c); in it, **a few TEST blocks a behaviour**, each named for
  the promise it holds (`refuses_a_truncated_pack`, `step_is_bit_exact`), not for the work's steps.
- **Table-driven**: the cases a proof lab walked become rows of one table and one loop, each
  failure naming its row.
- **Fast**: each TEST block well under a second in debug with ASan; the module's executable under
  about 30 s. No pictures unless the picture is the promise (the pixel match); assert on numbers,
  counts and bytes instead.
- **Deterministic and isolated**: no wall clock, no network, a temporary directory of its own
  (`tests/temp_dir.hpp`); a test that leaks state into the next is fixed, not split off.
- **The failure says what to do** (`docs/architecture.md` § Diagnostics): what broke and where to
  look.

## The prune (when invoked)

1. **Name the area** (one module, plugin, game or folder of labs) and its licence tier: a GPL area is
   pruned in a GPL session, an MPL area in one that reads no GPL code (`lift` skill).
2. **Measure before.** The labs' wall times from CI's `lab-times-*` artifact (or
   `labs --all --smoke --timing=t.tsv` on the release build), the area's test times
   (`ctest --preset release -R <area>` prints each), and the counts: labs, test files, TEST blocks.
   The coverage run: `make test-coverage ARGS=--groups=<group>` (a Clang build in
   `build/coverage`, about 3 GB a dozen groups; needs `libclang-rt-<n>-dev`) writes a TSV per test
   file: the lines it reaches, the lines no other file reaches (`own_lines`), whether it guards
   bits (golden, digest, pixel) and a verdict. A `candidate` (no own lines, no guard) is a
   question, not a cut: read its TEST names, and keep a file that holds a published value, a
   refusal or a fixed bug's case even when other tests reach the same lines.
3. **Sort** every lab and test of the area into stays / goes / folds by the lists above. Write the
   list into the PR description first: a reviewer reads the list, not the diff.
4. **Fold**: write the regression tests, then delete what they replace. Run them against a broken
   build of the behaviour (flip one sign) to see each one fail once.
5. **Measure after** the same way; the PR carries before and after (seconds, counts) and the list.
6. **Gates**: `make precheck`; every kept golden and kept digest unchanged.

## Lessons

`make lessons ARGS="lean-tests"`; record new ones with the `skill-reflection` skill.
