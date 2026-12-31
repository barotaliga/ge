# MVDZ: what we read and at which commit

| | |
| --- | --- |
| Project | https://github.com/galfthan/mvdz |
| Commit we implemented | `d338538f80482c4f15dbc59af342f82cc19da39d` (2026-12-31, the merge of its pull request 52) |
| Format version | 1 (the u32 after the magic; `kMvdzVersion`) |
| State there | release candidate: "the format may change before 1.0. Keep the original .mvd files." |
| Licence | MIT, Copyright (c) 2026 Sebastian von Alfthan |
| What was read | `FORMAT.md`, `README.md`, `BENCHMARKS.md`, `vectors/`. None of its Rust, Go or C code |
| Ours | `games/shooters_edge/games/q1/net/mvdz.hpp`, `mvdz_walk.hpp`, `mvdz_coder.hpp`; the hook `ClientModule::packing` |
| Copied | the test files under 6 KB, with its licence: `tests/golden/mvdz/` |

## When it gets a new version

The version number can stay 1 while the format changes before 1.0, so compare commits, not versions:

```sh
git clone https://github.com/galfthan/mvdz ../ref/mvdz && cd ../ref/mvdz
git log --oneline d338538f80482c4f15dbc59af342f82cc19da39d..HEAD -- FORMAT.md vectors
git diff d338538f80482c4f15dbc59af342f82cc19da39d..HEAD -- FORMAT.md
```

1. Nothing in that diff but words: set the commit above to the newest and stop.
2. Otherwise read the changed sections, change our files, and copy the new test files under 6 KB
   and their rows of `vectors/MANIFEST.tsv` to `tests/golden/mvdz/`. `tests/shooters_edge_q1_mvdz_test.cpp`
   holds us to them.
3. Run all of `vectors/` once too: the large ones (real matches) are not committed. On this commit
   all 72 passed: read, refused, and written byte for byte.
4. A new version number: keep reading version 1. Files of it are out there.
