---
title: Precheck's test batches must fit the free disk, and a file near the cap can pass it in the queue
date: 2026-12-02
scope: tools/precheck.sh, tools/check-agents.sh
concepts: [precheck, disk-full, test-batch, line-cap, merge-queue, ejected]
---

With under about 30 GB free, precheck's default batch of test executables fills the disk while
linking (`ld terminated with signal 7`, `No space left on device`) and every test batch reads red
though nothing is wrong: delete `build/debug/tests/*_test` and run
`PRECHECK_TEST_BATCH=20 make precheck`. And the line cap is checked on the tree that lands: a file
at 1990 lines that this branch and another both grow passes each pull request and fails
`agents-check` in the merge queue. When a change adds to a file within 50 lines of the cap, split
it in the same change.

Gates finished by hand after a precheck that ran out of disk need its whole list, not `ge test
--affected`: precheck adds `cli_diagnostics_test` itself (it reads every source file, so no object
reaches it), and the queue runs no tests, so a player line saying `next:` then turns main red.
