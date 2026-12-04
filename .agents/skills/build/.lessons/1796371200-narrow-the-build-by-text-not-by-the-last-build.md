---
title: Narrow a build by the sources' text, not by the last build's records
date: 2026-12-04
scope: tools/change-scope.mjs, tools/precheck.sh, .github/workflows/ci.yml
concepts: [change-scope, narrow, wide, include-closure, cold-cache, merge-queue]
---

Ninja's header dependencies exist only for objects already built, so a new container and CI's
fresh checkout cannot ask them what a change reaches. `tools/change-scope.mjs` reads the
`#include "..."` lines instead and matches each name against every file whose path ends with it,
which errs wide and needs no build.

- Narrow by DIRECTORY (a game module, a game, a plugin, an engine module), not by file: a test
  that calls a function declared in an unchanged header of the changed directory is then still
  linked, so a removed definition cannot slip through.
- A file the build generates from (a `.in`, a shader, a CMake file) makes the change wide; so
  does an untracked file at the root, such as a scratch list written beside the checkout in CI
  (write those to `$RUNNER_TEMP`).
- Runs that answer for more than their own diff (a push to main, the daily run) stay wide.
