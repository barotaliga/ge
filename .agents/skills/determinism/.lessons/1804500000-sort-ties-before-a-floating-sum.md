---
title: Break a sort's ties before summing floats over the sorted list
date: 2027-01-02
scope: engine/replay/sync.cpp
concepts: [sort, ties, floating-sum, macos, libcxx, digest]
---

`std::sort` leaves equal keys in an order of its own, and libc++'s is not libstdc++'s. A sum of doubles over
that list then differs in its last bit, so a digest passes on Linux and fails on macOS alone. Compare every
field that the sum reads. To prove it here, reverse the ties' order: the same one value moves.
