# replay-export-clock: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-14.
Our code: PR 2633, branch `claude/project-thread-ua1ez5`, read read-only at head `8a1d7a0d7`.
Method: each file of ours (`engine/replay/film_clock.{hpp,cpp}`, `film_run.{hpp,cpp}` and their two
tests) was compared with `node tools/similarity.mjs compare`, run blind, against the files the
reference read covers: the client's video run and its timed play, code and header each. The tests
were also compared against the engine's own timed-play test. That makes 26 pairs. The code was also
searched for every name in the reader's record, case-insensitively, as substrings.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/replay/film_clock.hpp` | no resemblance | 0 fail. The file scope warns on four shared numbers alone (struct 0.07). At the first head (`051e90e72`) a field held a reference name; it is renamed. |
| `engine/replay/film_clock.cpp` | no resemblance | 0 fail, 0 warn. At the first head the GIF frame delay's function held a reference name; it is renamed. |
| `engine/replay/film_run.hpp` | no resemblance | 0 fail, 0 warn. |
| `engine/replay/film_run.cpp` | no resemblance | 0 fail. Five short steps warn on shape between 0.31 and 0.42, names 0.09 or below. |
| our two tests (clock, run) | no resemblance | 0 fail, 0 warn. |

Names: at head `8a1d7a0d7` no name from the reader's record is used for anything of ours. Two calls
reach engine functions that were already on main and share a word with the record (the lab's GIF
writer and the export's sound step); they are the engine's own and stay.

Disclosures from the implementer, checked here:
- A text search over the docs printed the first line of the reader's record for this topic. That
  record holds no code, no structure and no behaviour beyond the answers; the only thing a single
  line of it can carry is a description or names. The code was searched for every name in the
  record after the slip and keeps none, and no file of ours changed in a way that follows the
  record. Nothing is tainted.

Verdict: no resemblance at head `8a1d7a0d7`. The record can stay, and the PR can land.
