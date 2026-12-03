---
title: Clearing many units of one shape can make another unit flag; an interface's call order is traced through a long table of bodies
date: 2026-12-03
scope: games/shooters_edge
concepts: [gpl-trace, idiom, whole-audit, switch, table, named-answers, interface, file-scope]
---

Two things the changed-files run (`make gpl-trace ARGS=--ours=<files>`) did not show while a
row of small units was rewritten:

- **A shape counts as an idiom by how common it is in our own tree.** Turning a dozen
  `switch`-to-member mappings into tables of members made one untouched `switch` of the same shape
  warn, in a file the change never opened. Run the WHOLE audit (`make gpl-trace`, with
  `--top=400` to see past the open entries) before the push whenever a change rewrites several
  units of one shape, and give the newly flagged unit the same table.
- **One long unit that answers an interface call by call is traced by the interface's own order
  and arities**, whatever form it takes: a `switch` of ninety cases flagged, and so did ninety
  lambdas in one table at file scope (each third of the table passed alone). What passed is one
  small named function per call beside a plain table of name and function: every answer is a unit
  of its own, and the table holds no bodies.

Data a file's scope holds beside code (a table of colours, a run of frame numbers, an
interface's numbers) is listed as reviewed only once the code that reads it is a unit apart and
passes on its own.
