---
title: The grep screen for code passed every source path and internal function name
date: 2026-11-29
scope: tools/clean-room.mjs
concepts: [screen, answers, identifier, source-path, taint, audit, subagent, crossing]
---

An audit of the answer documents and notes the clean room had produced found that the old one-line
grep (fences, braces, C operators) passed all of them, while 12 of 174 notes named the source's
files and 13 named its internal functions. Of five kept answer documents, all of which passed the
old grep, one holds six lines the new screen flags: five internal routine names (most inside
printed error text, which passes once its line is marked `(printed)`) and one statement. A screen that only looks for code shape misses the source's NAMES, which
are expression too. The screen is now `tools/clean-room.mjs` with rules for paths, line
references, identifiers, verbatim spans and the source's own name, each with a selftest case; a
leak it misses becomes a new rule. The same audit found the reader was a subagent on the
implementer's disk with its clone in the implementer's scratchpad: a rule, not a wall. Readers are
now separate sessions, and `guard` checks the disk.
