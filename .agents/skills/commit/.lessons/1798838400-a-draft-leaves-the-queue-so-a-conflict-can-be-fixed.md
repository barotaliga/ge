---
title: A queued pull request that conflicts is freed by making it a draft; then wait before marking it ready
date: 2027-01-01
scope: .github/workflows/ci.yml, .github/workflows/queue.yml
concepts: [merge-queue, conflict, draft, dequeue, ready-for-review]
---

GitHub refuses a push to a branch whose pull request is in the merge queue, and a queued one that
comes to conflict waits there until its turn only to be ejected. `gh api -X POST
repos/<owner>/<repo>/pulls/<n>/ccr/convert_to_draft` takes it out (`removed_from_merge_queue`),
the push goes through, and it is marked ready again. Mark it ready only after the push's own `ci`
run has finished as skipped: the two run in one group, and the draft's run, started later, cancels
the real one and leaves `required` green with nothing checked.
