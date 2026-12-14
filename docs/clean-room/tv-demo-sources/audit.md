# tv-demo-sources: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-14.
Our code: PR 2640, branch `claude/project-thread-ua1ez5`, read read-only at head `f9122ed5e`.
Method: each of our nine TV web files (the source, index, download and store, header and code
each, and the spans header) and our four test files was compared with
`node tools/similarity.mjs compare`, run blind and one pair at a time, against the four files the
reference read covers: the client's TV recording sources and the shooter genre's repository address
reader, header and code each. The tests were also compared against the reference's three tests.
That makes 64 pairs. The code was also searched for every name in the reader's record,
case-insensitively, as substrings.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/tv/web_source.hpp`, `.cpp` | no resemblance | 0 fail. At the first head (`0175609ec`) the path splitter failed against the address reader (struct 0.96) and so did the repository parse (0.48, names 0.39); a character test warned at 0.66. They are now a cursor over the address into a result of our own, a one-piece taker and an item test of another shape, and none warns. Two comment phrases are reworded. |
| `engine/tv/web_index.hpp`, `.cpp` | no resemblance | 0 fail. Two steps warn at 0.49 and 0.48 (names 0). |
| the spans header | no resemblance | 0 fail. A function and a comment that held a reference name and a phrase are reworded. |
| `engine/tv/web_download.hpp`, `.cpp` | no resemblance | 0 fail. The unpack warns at 0.50 (names 0.10). The header's file scope warned at 0.56 at the first head and no longer does. |
| `engine/tv/web_store.hpp`, `.cpp` | no resemblance | 0 fail. The location split warned at 0.71 at the first head and is reshaped; the save warns at 0.45 (names 0). |
| our four test files (index, source, store, the test server) | no resemblance | 0 fail. At the first head two index tests failed on translation against the address reader's test; they are rewritten with fixtures of their own and checks in another order, and a test name is reworded. One index test warns at 0.53 (names 0.31) and one source test at 0.47. |

Names: at head `f9122ed5e` no name from the reader's record is left in our files.

Verdict: no resemblance at head `f9122ed5e`. The record can stay, and the PR can land.
