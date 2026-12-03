---
title: A merge-queue head whose group never got a run stalls every PR behind it, and no push or re-arm moves it
date: 2026-12-02
scope: .github/workflows/ci.yml
concepts: [merge-queue, stalled, outage, merge-group, no-checks, queued-branch-locked, dequeue, gh-readonly-queue]
---

When the hosting service drops events (an outage), a merge group can be created with no CI run
ever started for it. The queue then waits on that head forever, and every PR queued behind it
waits with it. From a PR further back it looks like the PR was lost: "0 checks" on its head,
`mergeable` unknown, auto-merge reading as off right after arming it.

Read the queue before touching the PR:

- `gh api repos/<o>/<r>/git/matching-refs/heads/gh-readonly-queue` names the group being built
  (`pr-<n>-<base>`): that PR is the head.
- `gh api repos/<o>/<r>/commits/<group sha>/check-runs --jq .total_count` is 0 for a group
  nothing is running, and `gh api "repos/<o>/<r>/actions/runs?event=merge_group&per_page=3"`
  shows when the queue last ran anything.
- Each PR's place: `added_to_merge_queue` in `gh api repos/<o>/<r>/issues/<n>/timeline`. The
  queue is first in, first out.

What does not help: pushing (a queued PR's branch refuses updates, "Branches that are queued for
merging cannot be updated"), converting to draft and back, disarming and arming auto-merge. None
of them takes a PR out of the queue, and no REST route does. Someone with the repository open
in a browser removes the stalled HEAD entry on the queue's page (`/<o>/<r>/queue/<base>`); the
next entry's group is built afresh and gets its run, and the removed PR's thread arms auto-merge
again to rejoin at the back. Say so to whoever directs the work as soon as the three reads above
agree, naming the head PR: every thread is waiting on the same click.
