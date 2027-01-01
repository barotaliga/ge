---
title: When the merge queue crawls, count the runners by workflow and read the cache misses before blaming drafts
date: 2027-01-01
scope: .github/workflows/ci.yml, tools/queue-build.sh
concepts: [merge-queue, runner-wait, ccache, misses, stacked-groups, artifacts, rate-limit, skip-ci]
---

Ten entries waited and the guess was that drafts held the runners. The jobs' start and end times said
otherwise: all 20 runners were on the queue's own five groups. Each job's `ccache --show-stats` gave
the cause: half of every group's compiles were misses, the same files in all five, because a group
contains the changes ahead of it and main's cache is saved only after a merge. `skip-ci` saves about
14 of a group's 95 machine-minutes, since the compile always runs.

Entries read across runs go through the REST API on the workflow's token, 1,000 requests an hour for
the repository: keep it to a handful of calls a job. A pull request's run can name an artifact as it
likes, a fork's too, so filter by the run's head repository and branch before unpacking one.
