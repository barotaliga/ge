---
title: A file read that is fast here can be 4 KB at a time on the Mac
date: 2026-12-22
scope: games/shooters_edge/classic/enhance/stored_png.cpp
concepts: [ifstream, filebuf, pubsetbuf, libcxx, libstdcxx, mac, load, read-ahead]
---

The Mac's standard library (libc++) fills `ifstream::read` of any size through its own 4 KB buffer;
the container's (libstdc++) reads straight into the caller's. A load zone that the Mac runs no
faster than the 4-core container may be this. See it here: `apt-get install libc++-18-dev
libc++abi-18-dev`, build the reader alone with `clang++ -stdlib=libc++`, and count with
`strace -c -e trace=read`. The cure is `filebuf::pubsetbuf` with a large buffer BEFORE `open`.
