---
title: Arming auto-merge in the same breath as ready puts a draft in the queue with no checks of its own
date: 2026-12-27
scope: .github/workflows/ci.yml
concepts: [auto-merge, draft, required, full-ci, queue]
---

A draft's run ends at once with `required` green, since every job is skipped. Mark it ready and arm
auto-merge in one command and GitHub still sees that green: PR 3750 went straight into the queue,
its `full-ci` run cancelled. Mark it ready, wait until the new run's jobs are listed for the head,
then arm. Converting back to draft takes it out of the queue again.
