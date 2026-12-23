---
title: `auto*` from a find on a std::array compiles with GCC and fails in the queue's other builds
date: 2026-12-23
scope: games, kits, genres, engine
concepts: [auto-pointer, missing-include, web-build, ranges-find, std-array, libcxx, merge-queue, clang-syntax]
---

`const auto* p = std::ranges::find(kArray, x)` works where an array's iterator is a plain pointer,
which is this container's library. Other standard libraries give a class, so the merge queue's
`web` job and Windows refuse the line after every gate here passed. Walk the array by index, or
write `const auto it`. A header another one happens to bring in here (`<iterator>` for
`std::back_inserter`) is refused there too. An older library of the same kind on this machine does
not catch both, so when a change adds code of either sort to what the web player links, run the real
build before the PR is armed: `make build:web` (about 10 minutes from nothing, the changed files
only after that), and give its `cmake --build` `-- -k 0` to see every fault at once.
