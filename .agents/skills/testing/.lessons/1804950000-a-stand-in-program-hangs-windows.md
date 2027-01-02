---
title: A text file named .exe, started by a test, puts up a box on Windows and waits for a click
date: 2027-01-02
scope: tests/, games/shooters_edge/cli/, engine/server/process.cpp
concepts: [windows, hang, stand-in, spawn, timeout, case-insensitive, permissions]
---

- A test that timed out after 900 s on main's Windows run, just past starting a stand-in `se.exe`, had met Windows'
  box for a file that is no program. `no_program_boxes()` (`games/shooters_edge/cli/no_boxes.hpp`) makes the start fail at once.
- **Compare a file found by any case with `fs::equivalent`**, never by its path: Windows and macOS open
  `track06.mp3` for `Track06.MP3` and give back the letters asked for.
- **Windows has no run permission**: check `owner_exec` under `#ifndef _WIN32`.
