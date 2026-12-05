---
title: A bus error in the linker is a full disk first
date: 2026-12-05
scope: tools/precheck.sh
concepts: [precheck, linker, bus-error, disk, not-run]
---

When precheck's test batches show tests "Not Run" and `ld terminated with signal 7 [Bus error]`,
look at `df -h /` before anything else: a full disk ends the linker this way, and every test
linked after it is missing. Delete the built tests (`find build/debug/tests -maxdepth 1 -name
'*_test' -type f -delete`), then link the missing ones with `ninja -j2` and run them by hand.
