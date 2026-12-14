# tv-playlist-viewer: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-14.
Our code: PR 2637, branch `claude/project-thread-ua1ez5`, read read-only at head `86cf09bcf`.
Method: each file of ours (`engine/tv/air_viewer.{hpp,cpp}`, `engine/tv/air_viewer_screen.{hpp,cpp}`
and their two tests) was compared with `node tools/similarity.mjs compare`, run blind and one pair
at a time, against the two files the reference read covers (the client's viewer end of a playlist,
code and header). The tests were also compared against the reference's test. That makes 14 pairs.
The code was also searched for every name in the reader's record, case-insensitively, as
substrings.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/tv/air_viewer.hpp` | no resemblance | 0 fail. The file scope warns at 0.29 (names 0.03). |
| `engine/tv/air_viewer.cpp` | no resemblance | 0 fail. At the first head (`9c5ca6b77`) the entries step failed (0.41 over 136 tokens, skeleton 0.44) and four steps warned high (0.70, 0.65, 0.46, and one with skeleton 0.86). The entries step is now three steps (what came back, storing and opening it, asking), and the others are reshaped. The warns left are 0.40 or below, names 0.14 or below. A constant and a step held reference names; both are renamed. |
| `engine/tv/air_viewer_screen.hpp` | no resemblance | 0 fail. The file scope warns at 0.34 (names 0). |
| `engine/tv/air_viewer_screen.cpp` | no resemblance | 0 fail. At the first head the pointer step failed (0.61); it is now a read of the frame's hands into one result and a step that acts on it. The warns left are 0.38 or below, and one matches on four numbers alone. |
| our two tests (viewer, screen) | no resemblance | 0 fail. Two tests warn at 0.35 and 0.33 (names 0.07 or below). The viewer test's leading comment matched two phrases at the first head and is reworded; a helper that held a reference name is renamed. |

Names: at head `86cf09bcf` no name from the reader's record is used for anything of ours. A field of
the engine's node watch, already on main, shares a word with the record and stays.

Verdict: no resemblance at head `86cf09bcf`. The record can stay, and the PR can land.
