---
title: A rewrite that lifts numbers into a table can move the trace to file scope; a big function is narrowed by blanking its lines
date: 2026-12-03
scope: genres, games/shooters_edge
concepts: [gpl-trace, file-scope, data-table, numbers, bisect, blank-lines, clang, unused-constant]
---

Three things the last trace row taught:

- **A table lifted out of a traced function is a unit too.** Moving a routine's constants into a
  `constexpr` table clears the function and can flag `(file scope)` instead, by the same run of
  numbers. Where the values follow a rule, make them by the rule and keep no table (a UTF-8
  sequence's length is the first byte's run of set bits, `std::countl_one`; the eight neighbours of
  a grid point are one step function read at two phases; a face's texture axes follow from the axis
  it faces). Where they are data something outside the tree fixes, the table is reviewed with that
  reason and its origin's copyright line. Run the whole audit after a batch: only it shows these.
- **Halving a file cannot narrow one large function** (half a function is no unit). Blank ranges of
  lines INSIDE its body instead, keeping each line's braces, from the line after the signature, and
  look for the smallest range whose blanking clears the flag. Same rules as halving: in place, no
  build running, restore before anything else.
- **Removing the last use of a constant breaks Clang's build, not GCC's.** A rewrite that stops
  reading a file-scope `constexpr` leaves it unused: GCC says nothing, Clang's
  `-Wunused-const-variable` is an error on the macOS row, which runs on main only. After a batch of
  rewrites, compile the changed files with `clang++ -fsyntax-only` off `compile_commands.json`
  (drop `-fexcess-precision` and the sanitizer flags) before the push.
