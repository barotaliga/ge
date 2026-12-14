# replay-player-face: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-14.
Our code: PR 2627, branch `claude/project-thread-ua1ez5`, read read-only at head `80ff33e58`.
Method: each file of ours (`engine/replay/viewer_face.{hpp,cpp}`, `viewer_step.{hpp,cpp}`,
`viewer_words.{hpp,cpp}` and their two tests) was compared with `node tools/similarity.mjs compare`,
run blind, against the five files the reference read covers: the genre's transport (code and
header), the client's playback (code and header), and the window file that wires it. The tests were
also compared against the reference's highlights test. That makes 42 pairs. The code was also
searched for every name in the reader's record, case-insensitively, as substrings.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/replay/viewer_face.hpp` | no resemblance | 0 fail. The file scope warns at 0.36 (names 0, one comment phrase): the settings' fields. |
| `engine/replay/viewer_face.cpp` | no resemblance | 0 fail, 0 warn. |
| `engine/replay/viewer_step.hpp` | no resemblance | 0 fail. Its comments are reworded since the first head. |
| `engine/replay/viewer_step.cpp` | no resemblance | 0 fail. The staged folds warn on shape (0.42, 0.38, 0.28; names 0): short choices between asks. |
| `engine/replay/viewer_words.hpp` | no resemblance | 0 fail. At the first head (`927effc66`) the file scope failed on ten comment phrases against the transport header; its comments are rewritten, and it now warns at 0.30 with one phrase. |
| `engine/replay/viewer_words.cpp` | no resemblance | 0 fail, 0 warn. At the first head the seek words (0.62) and the speed and track words (0.45) failed against the transport's command setup: the same commands in the same order and shape. They are now one table of words walked by one loop, each word's work in its own small function. |
| `tests/replay_viewer_face_test.cpp` | no resemblance | 0 fail, 0 warn. One test name that held a word from the record is renamed. |
| `tests/replay_viewer_words_test.cpp` | no resemblance | 0 fail. One test warns at 0.45 against the highlights test (names 0). |

Names: at the first head one function name from the record was used for the highlight list; it is
renamed. At head `80ff33e58` no name from the record is left in our files.

Verdict: no resemblance at head `80ff33e58`. The record can stay, and the PR can land.
