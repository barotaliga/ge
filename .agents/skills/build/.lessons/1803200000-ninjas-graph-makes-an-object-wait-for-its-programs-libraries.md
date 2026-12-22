---
title: Ask ninja for an object's command, not for the object, when spreading a build
date: 2026-12-22
scope: tools/queue-build.sh, .github/workflows/ci.yml
concepts: [ninja, shard, order-only, custom-command, ccache, merge-queue, linux-compile]
---

A target with a custom command makes each of its objects wait for everything the target links:
`ninja <a quarter of the objects>` compiled 3,100 of 5,000 files, not 1,245. The compiler needs only
the generated sources, which are `cmake -P` scripts that need no program, so a share runs those and
then each object's own command (`ninja -t commands -s <object>`). The compiler cache does not mind:
the command is the one ninja runs. `ninja -n` is no list either: it stops at "Re-running CMake".

`full-ci` on one pull request takes 19 of the 20 runners and holds the merge queue up; run the suite
in the container when the queue is busy.
