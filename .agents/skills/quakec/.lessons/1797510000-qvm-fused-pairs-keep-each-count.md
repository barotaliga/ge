---
title: A fused pair in the compiled-module VM still counts and faults as two instructions
date: 2026-12-11
scope: kits/quakec/qvm.cpp, tests/quakec_qvm_test.cpp
concepts: [qvm, threaded-dispatch, fused-pairs, vmprofile, perf, m98b]
---

The VM's speed is in its dispatch, not its handlers: threading the handlers (each ends with a
jump through a table of label addresses, the switch kept for MSVC) gave 10%, and fusing four
neighbours (LOCAL LOAD4, CONST LOAD4, CONST ADD, CONST JUMP) gave the rest of 28% on the game's
own modules. Count pairs statically first (`load_qvm` then walk `vm.code`): LOCAL LOAD4 alone is
14% of the neighbours. A fused handler keeps the contract by running the same step macro between
its halves (the index, `ran`, the profile's function count), so `vm.instructions`, `vmprofile`
rows and a fault's instruction index are unchanged; the handler sits in `QvmInstr::run`, the
opcode stays in `op`, so a jump or a return that lands on a pair's second instruction runs it
alone. Only pairs whose second half never starts a pair are fused, and a check is dropped only
where `verify` already proved it (a constant load inside the image, a constant jump's target).
Measure with a standalone -O2 driver over the paks' modules and a stub host, old and new
interleaved, best of several: the debug build's ASan and a busy precheck swamp the difference.
