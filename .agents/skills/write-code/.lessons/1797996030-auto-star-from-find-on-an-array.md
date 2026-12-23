---
title: `auto*` from a find on a std::array compiles with GCC and fails in the queue's other builds
date: 2026-12-23
scope: games, kits, genres, engine
concepts: [auto-pointer, ranges-find, std-array, libcxx, merge-queue, clang-syntax]
---

`const auto* p = std::ranges::find(kArray, x)` works where an array's iterator is a plain pointer,
which is this container's library. Other standard libraries give a class, so the merge queue's
`web` job and Windows refuse the line after every gate here passed. Walk the array by index, or
write `const auto it`. To check a change against that library first:
`apt-get install libc++-18-dev libc++abi-18-dev`, then `clang++ -stdlib=libc++ -std=c++20
-fsyntax-only -Iengine -Igames -Igenres -Ikits <file>` over the changed files, a few seconds each.
