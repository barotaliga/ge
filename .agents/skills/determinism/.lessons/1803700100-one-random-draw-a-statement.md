---
title: Two random draws in one call's arguments run in the compiler's order
date: 2026-12-23
scope: engine/, kits/, genres/, games/
concepts: [rng, argument-order, evaluation-order, clang, gcc, digest, macos]
---

`burst(range(rng, -3, 3), range(rng, 1, 5))` draws right to left under GCC and left to right under Clang, so a
lab's digest held on Linux and failed only on macOS, with no libm or contraction in sight. When a digest differs
on Apple Clang alone, look for this before the maths. Give each draw its own statement; written in GCC's order
(the last argument first), the digests recorded on Linux stay as they are.
