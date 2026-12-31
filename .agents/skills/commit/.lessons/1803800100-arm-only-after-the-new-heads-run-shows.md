---
title: Arming auto-merge seconds after a push can queue the head before it
date: 2026-12-31
scope: .github/workflows/ci.yml
concepts: [merge-queue, auto-merge, arm, stale-head, dequeue, push, required, merge-group]
---

On a pull request whose last head was green, auto-merge armed in the same command as the push went by the old
head: the PR entered the queue at once and its group was built from the tree without the new commit.
After a push, wait until `gh api repos/<o>/<r>/commits/<new sha>/check-runs --jq .total_count` is above 0, then arm.
To see which tree a group builds, compare `git rev-parse <group sha>^{tree}` with your own.
`gh api -X DELETE repos/<o>/<r>/pulls/<n>/ccr/auto_merge` takes the PR out of the queue
(`removed_from_merge_queue: true`); then push and arm again.
