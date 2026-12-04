---
title: Build the labs target alone when the disk is short
date: 2026-12-04
scope: Makefile, engine/lab
concepts: [labs, disk, ninja, build, tests]
---

`make lab LAB=<id>` builds everything first, every test executable with it, and a debug tree
with sanitizers runs a small disk out half way (the linker's error names no cause). When only
a lab changed: `ninja -C build/debug labs`, then `build/debug/labs <id> ...`; free space by
deleting `build/debug/tests/*_test`, which the next `make test T=<name>` rebuilds one at a time.
