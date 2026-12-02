---
title: In a cloud thread, build one target; a whole debug build can fill the session's disk
date: 2026-12-02
scope: tests
concepts: [disk, no-space-left, make-test, target, labs, asan, session-start]
---

The whole debug tree with every test executable (ASan, static) is about 57 GB, and a thread whose
session-start build runs beside other work hits "No space left on device". What works: delete
`build/debug/tests/*_test` (they relink in seconds from the kept objects), then build only what the
task reaches: `make test T=<regex>` for tests, `cmake --build build/debug --target labs` for the one
labs executable (`make lab` depends on the whole build). `make precheck` builds only what the change
reaches, so it stays small too.
