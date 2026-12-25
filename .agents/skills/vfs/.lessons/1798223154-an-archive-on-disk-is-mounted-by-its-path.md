---
title: An archive on disk is mounted by its path, never read and handed over, or every search path holds its own copy
date: 2026-12-25
scope: engine/vfs/search.hpp, engine/core/shared_file.hpp
concepts: [add-archive, mount, memory, mmap, shared-file, windows]
---

A remix opens the other games' installs several times over (their things, one picture, a map looked
for), and each search path used to hold the archives' bytes itself: gigabytes with four games
installed. `add_archive_file` (and `add_game`, which uses it) shares one read-only copy a file, so
opening an install again costs its directory. `add_archive` is for bytes that were never a file.

On Windows the file is read whole instead of mapped, on purpose: Windows refuses to rename over a
mapped file, which is how a finished partial pack takes its name. Elsewhere a mapped archive must
never be cut short in place; growing it at its end, as a partial does, is safe.
