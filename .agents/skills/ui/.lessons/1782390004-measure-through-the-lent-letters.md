---
title: A page two games share measures through the letters each lends, and its checks run at both kinds
date: 2026-12-27
scope: engine/ui/list_page.cpp, engine/serverlist/browser_draw.cpp, engine/replay/recordings_page_look.cpp
concepts: [list-page, page-letters, one-width-letters, columns, narrow-window, compiler-differences]
---

A layout that fits the engine's font overran at once in letters of one width: words are half as
long again there. Every width comes from `PageLetters::width`, never from a count of letters or a
share of the window, and the tests draw both pages in both kinds of letters from 300 to 1920 wide.

`const auto*` from `std::find` over an array or a vector compiles with GCC's library and fails with
Clang's, whose iterators are classes: write `const auto`. The Linux build never shows it.
