# replay-between-frames: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-14.
Our code: PR 2631, branch `claude/project-thread-ua1ez5`, read read-only at head `5a2c1dc7f`.
Method: each file of ours (`engine/replay/blend_curve.{hpp,cpp}`, `blend_frames.{hpp,cpp}`,
`blend_picture.{hpp,cpp}` and their three tests) was compared with
`node tools/similarity.mjs compare`, run blind, against the files the reference read covers: the
client's frame drawing and its model drawing, code and header each. The tests were also compared
against the reference's two tests. That makes 42 pairs. The code was also searched for every name
in the reader's record, case-insensitively, as substrings.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/replay/blend_curve.hpp`, `.cpp` | no resemblance | 0 fail, 0 warn. |
| `engine/replay/blend_frames.hpp` | no resemblance | 0 fail, 0 warn. At the first head (`f63597330`) a class and a function held reference names; both are renamed. |
| `engine/replay/blend_frames.cpp` | no resemblance | 0 fail. The player offsets warn at 0.43 (names 0.12, skeleton 0); at the first head their loop warned with skeleton 0.87, and it is now split into helpers. Who carries a player warns at 0.44 and a thing's stride pose at 0.38 (names 0 and 0.15). |
| `engine/replay/blend_picture.hpp`, `.cpp` | no resemblance | 0 fail. Five short steps warn on shape between 0.26 and 0.35, names 0.04 or below. |
| our three tests (curve, frames, picture) | no resemblance | 0 fail, 0 warn. One test name that held a reference name is renamed. |

Names: at head `5a2c1dc7f` no name from the reader's record is left in our files.

Verdict: no resemblance at head `5a2c1dc7f`. The record can stay, and the PR can land.
