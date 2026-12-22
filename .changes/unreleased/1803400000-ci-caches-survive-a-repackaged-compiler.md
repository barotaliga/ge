---
type: Fixed
title: CI's compiler caches survive an update of the same compiler version
---

A build whose launcher is set to plain `ccache`, as CI's jobs do, now names GCC and Clang on Linux by
make, version, distribution and CPU too. CI keeps its caches when GitHub's runner image takes a
repackaged compiler.
