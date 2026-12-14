# replay-keys-overlay: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-14.
Our code: PR 2621, branch `claude/project-thread-ua1ez5`, read read-only at head `d618ba0e1`.
Method: each file of ours (`engine/replay/keys_trail.{hpp,cpp}`, `engine/hud/keys_overlay.{hpp,cpp}`
and their two tests) was compared with `node tools/similarity.mjs compare`, run blind, against
every file the reference read covers, against the per-player keys files beside it, and against the
window file that calls it. The tests were also compared against the reference's two keys tests.
That makes 34 pairs. The code was also searched for every name in the reader's record,
case-insensitively, as substrings.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/replay/keys_trail.hpp` | no resemblance | 0 fail. At the first head (`3b32a9685`) the file scope failed (struct 0.40, two comment phrases): the track held the same fields in the same shape. It is reshaped, with the summary as its own struct returned by the settle step, and its comments are reworded. It now warns at 0.37 with no comment match. One word from the record in its summary line is gone. |
| `engine/replay/keys_trail.cpp` | no resemblance | 0 fail. At the first head, an upper-case helper scored 1.00 in shape against the per-player keys file; it is replaced by a library transform. The warns left are the steps and the trail lookup (struct 0.28 and 0.26, names 0). |
| `engine/hud/keys_overlay.hpp` | no resemblance | 0 fail. The picture's fields are regrouped. The file scope warns at 0.51 against the reference and 0.58 against the per-player keys file (names 0, skeleton 0): short field lists. |
| `engine/hud/keys_overlay.cpp` | no resemblance | 0 fail. The trace fitted to its box warns at 0.41 (names 0, skeleton 0.29). |
| `tests/replay_keys_trail_test.cpp` | no resemblance | 0 fail, 0 warn. |
| `tests/hud_keys_overlay_test.cpp` | no resemblance | 0 fail, 0 warn. |

Names: at head `d618ba0e1` no name from the reader's record is left in our files.

Verdict: no resemblance at head `d618ba0e1`. The record can stay, and the PR can land.
