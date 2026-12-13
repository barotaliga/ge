# menu-settings-rows: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-13.
Our code: PR 2561, branch `claude/project-thread-ua1ez5`, read read-only at head `cc07b89c9`.
Method: each file of ours was read side by side with every file the reference read covers, and
`node tools/similarity.mjs compare` was run blind for every pair of ours against each of them.

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/ui/menu_settings.hpp` | no resemblance | 0 fail. The one warn is the file's leading comment block (comment and translation scores), which states the behaviour the answers fix in its own words. Its types (the route, the slider span, the after-line and field looks, the row, the outcome, the console seam and the settings menu class) are its own split, with no shared names and no shared numbers. |
| `engine/ui/menu_settings.cpp` | no resemblance | 0 fail at this head. An earlier head failed one function, the value text for a row, at a struct score of 0.44. It was rewritten by shape into separate helpers for the slider, the mode and the bit share, and the line sent to the console is built in a function of its own. The warns left are struct scores of 0.30 to 0.45 on sync, refresh and line expansion, with names 0 to 0.06 and numbers 0. They walk the rows in the order the answers give, and their split, names and data are their own. |

Verdict: no resemblance at head `cc07b89c9`. The record can be kept, and the PR can land.
