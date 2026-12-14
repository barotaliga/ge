# menu-recordings-page: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-13.
Our code: PR 2597, branch `claude/project-thread-ua1ez5`, read read-only at head `0f106fcbd`.
Method: each file of ours (the page's header and source, and its test) was read side by side with
every file the reference read covers. `node tools/similarity.mjs compare` was run blind for every
pair, and also against the reference's two menu tests, which the implementer had seen some of
(below).

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/ui/recordings_page.hpp` | no resemblance | 0 fail. The one warn is its file scope (struct 0.37 over 113 tokens, names 0.07): the page's own types in its own split. |
| `engine/ui/recordings_page.cpp` | no resemblance | 0 fail. The two warns are the tail cut (struct 0.43, names 0, binary search over the letter starts) and the open step (struct 0.30). At an earlier head (`f74b5e154`), the list of place labels kept a reference name and warned at struct 0.53. It was renamed and rebuilt as two halves copied around the packs' label, and it no longer warns. |
| `tests/ui_recordings_page_test.cpp` | no resemblance | 0 fail at this head. At the earlier head, one test (the places' order with packs) failed against both of the reference's menu tests (struct 0.51 and 0.55), and another warned at 0.49. These were split into small tests, one fact each, with their own setup order, data and key helper. The two warns left are struct 0.31, with names 0. |

Disclosures from the implementer, checked here:
- An earlier text search printed a few lines of the reference's page test. At the first head, the
  test of ours did resemble that test and the other menu test. The rewrite was compared against
  both by path, and it passes.

Verdict: no resemblance at head `0f106fcbd`. The record can be kept, and the PR can land.
