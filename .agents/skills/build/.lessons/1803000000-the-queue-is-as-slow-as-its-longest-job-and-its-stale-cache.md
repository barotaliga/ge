---
title: Find what the merge queue waits on by job and by step before speeding anything up
date: 2026-12-21
scope: .github/workflows/ci.yml, .github/workflows/cache.yml, tools/similarity.mjs
concepts: [ci, merge-queue, critical-path, step-times, ccache-cleanups, stale-cache, runner-wait, gpl-audit]
---

Queue runs took 26 minutes and pull requests 18, and neither was the build. `gh api
repos/<owner>/<repo>/actions/runs/<id>/jobs` gives every step's start and end: over 60 runs the pull
request waited on one single-threaded Node audit, and the queue on three one-game builds run one
after another in the job that had already compiled. The runners' own wait was near zero, so more
jobs side by side cost nothing. Two caches hid the rest: `ccache --show-stats` showed the size limit
full with dozens of cleanups (raise the limit), and the key restored was several merges old because
main's runs, which saved it, queue behind one another (save it from a job that only compiles).

The audit was slow in its data, not its language: objects and string sets per function. Typed
arrays, posting lists and a bit-parallel common subsequence took the same verdicts from minutes to
one, and memory from 5 GB to under 2, which is what let the three run side by side.

A workflow file GitHub refuses runs no job and says only `failure` at once under the file's path:
`actionlint` (`pip install --target <scratch> actionlint-py`) names the line. The one met here:
`runner` is not readable in a job's `env:`, where `matrix` is.
