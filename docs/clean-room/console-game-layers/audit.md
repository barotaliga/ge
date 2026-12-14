# console-game-layers: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-14.
Our code: PR 2634, branch `claude/project-thread-ua1ez5`, read read-only at head `e54f08943`.
Method: each file of ours (`engine/console/game_switch.{hpp,cpp}` and its test) was compared with
`node tools/similarity.mjs compare`, run blind, against the two files the reference read covers
(the client's settings layers, code and header). The test was also compared against the
reference's two tests. That makes 8 pairs. The code was also searched for every name in the
reader's record, case-insensitively, as substrings.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/console/game_switch.hpp` | no resemblance | 0 fail. The file scope warns at 0.33 (names 0): short declarations. At the first head (`eadc9233a`) an accessor held a reference name; it is renamed. |
| `engine/console/game_switch.cpp` | no resemblance | 0 fail, 0 warn. |
| our test | no resemblance | 0 fail. One test warns at 0.35 and 0.36 against the reference's two tests (names 0.23). A test name that held a reference name is renamed. |

Names: at head `e54f08943` no name from the reader's record is left in our files.

Verdict: no resemblance at head `e54f08943`. The record can stay, and the PR can land.
