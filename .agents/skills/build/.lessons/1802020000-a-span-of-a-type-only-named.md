---
title: A span of a type only named compiles here and fails in the web build
date: 2026-12-24
scope: games/shooters_edge/client/world/world_things.hpp
concepts: [libcxx, span, incomplete-type, forward-declaration, web-build, things-frame]
---

`ThingsFrame` holds a `std::span` of a type its header only names. GCC's library takes a copy of it; libc++
asks for the whole type at the copy, so a class that keeps a `ThingsFrame` by value includes the header that
defines the span's type. `clang++ -stdlib=libc++ -fsyntax-only` with the file's own flags shows it in seconds
(libc++-dev), without the web build.
