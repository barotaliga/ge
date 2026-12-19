---
title: A lookup table written in the answer's listing order resembled the reference's constants
date: 2026-12-19
scope: engine/console/markup.cpp
concepts: [audit, order-of-constants, similarity, table, answers, implementer]
---

The answers listed the one-character escapes grouped as the reader saw them, and the first build
kept that grouping for the table, its header comment and the docs: the audit called two files
`resembles (order of constants)` and the similarity gate failed the file on numbers. Listed by cell
value (a data order of our own), the next round was clear on every file. Before writing a table
from an answer, choose its order from the data (by value, by name) rather than the order the
answer lists it in.
