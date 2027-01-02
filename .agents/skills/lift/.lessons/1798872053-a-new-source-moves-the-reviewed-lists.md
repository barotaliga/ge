---
title: A source added to the GPL list moves verdicts on files nobody touched
date: 2027-01-02
scope: .agents/skills/lift/gpl-sources.json
concepts: [gpl-audit, gpl-trace, reviewed-list, stale, warn]
---

Adding Doom's source made both audits red with no code changed: its big number tables (sines, states)
sit near any table or run of plain numbers of ours, so nine units warned and three reviewed entries
went stale. Run `make gpl-audit` and `make gpl-trace` right after the list changes, and read WARN lines as
well as FAIL: an unlisted WARN alone turns the run red. Run the two side by side only once
`.cache/gpl-sources/` is filled (`node tools/similarity.mjs fetch`): two first fetches at once clash.
