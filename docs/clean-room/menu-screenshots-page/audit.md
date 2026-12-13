# menu-screenshots-page: audit

Auditor: the GPL-tier refactor thread for shared code and labs, 2026-12-13.
Our code: PR 2583, branch `claude/project-thread-ua1ez5`, read read-only at head `c633bb0ef`.
Method: each file of ours was read side by side with every file the reference read covers, and
`node tools/similarity.mjs compare` was run blind for every pair of ours against each of them, and
against the reference's own test of the page, which the implementer saw (below).

| File of ours | Verdict | Notes |
| --- | --- | --- |
| `engine/capture/gallery_page.hpp` | no resemblance | 0 fail, 0 warn against every file. The class is named `ScreenshotGallery`, its own name. |
| `engine/capture/gallery_page.cpp` | no resemblance | 0 fail at this head. An earlier head (`22d967be7`) failed one function, the cell boxes laid out ahead of painting, at a struct score of 0.43. It also kept the reference's class name. The rewrite steps a running cell box row by row inside the paint loop, finds the first cell from the area's centre in a helper of its own, and paints each place separately. It also renamed the class. The seven warns left are struct scores of 0.15 to 0.36 (title, keys, facts, the large view, the page's draw, the word count, and the area's sizes on numbers alone). Their names score 0 to 0.23, and their split and data are their own. |

Disclosures from the implementer, checked here:
- A text search printed a few lines of the reference's page test. Both files of ours were compared
  blind against that test: 0 fail, 0 warn.
- The same PR renames the settings rows' key text helper away from a reference name (the
  follow-up raised in the config-and-controls audit). It also reorders the console's fields. Neither
  change takes anything from the reference.

Verdict: no resemblance at head `c633bb0ef`. The record can be kept, and the PR can land.
