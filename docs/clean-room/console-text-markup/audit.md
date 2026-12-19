# console-text-markup: audit

Auditor: thread "Audit console markup for resemblance". Date: 2026-12-19.
Branch audited: claude/project-thread-eth9os at fda1904.
Every file below was read in full (new files) or as its diff against main (changed files), beside
the reference. The similarity gate (`node tools/similarity.mjs compare --show-source`) was run from
the reference files read against each file of ours; its report stayed in the auditor's container.

Count: 2 of 9 files resemble, both for the same reason (the order of the one-character dollar
escapes). Nothing else resembles: no names, no structure, no comments.

## 1 engine/console/markup.hpp

resembles (read). Place: the leading comment's list of the one-character dollar escapes (the lines
from the round lamps down to the dollar sign and caret typed as themselves). Kind: order of
constants. Apart from the gold digits and brackets placed first and the arrow mark and line break
moved near the end, the escapes are listed in the reference's own order. The facts are player-seen
and may stay; the order should be our own (for example by cell value, or grouped by key in
character order). Everything else in the header (the two passes, `Escapes`, `Tint`, `CodeRules`,
`MarkupScan`, `carry_code`, the settings) has no counterpart in the reference's shape.
Similarity: PASS (0 fail, 0 warn).

## 2 engine/console/markup.cpp

resembles (read). Place: the file-scope table `kDollarCells` (its initialiser, the rows from the
lamps to the as-typed pair). Kind: order of constants. The same sequence as in the header: the
key/cell pairs from the lamps on run in the reference's order. The similarity gate agrees: FAIL on
the file scope by numbers (8 numbers in a matching run), struct and names 0.00. Fix: reorder the
table's rows in an order of our own (by cell value is natural: 10, 13, 16 to 27, 28 to 31, 128 to
131, 132, 134 to 137, 139, 141, 156), keep the cells (the answers fix them), then run the gate again.
The rest of the file does not resemble: the escape reader (a table lookup in a helper returning a
length, the code-point handling of the caret so a cell already in the second set stays, the UTF-8
crossing helpers), the colour-code reader (levels as 17 times the digit, the ten fixed colours of
the engine's older codes), the run scanner and the carry code are our own structure and names.
Similarity: FAIL 1 (the table above), 16 units pass.

## 3 engine/ui/marked_text.hpp

no resemblance (read). Measuring, fitting and drawing by runs from the scanner is our own split.
Similarity: PASS.

## 4 engine/ui/marked_text.cpp

no resemblance (read). Similarity: PASS (4 units).

## 5 engine/hud/face.cpp (draw_marked_shadowed)

no resemblance (read). Shadow first under the shown letters, then the runs over it, built on our
own face and draw list. Similarity: PASS (12 units).

## 6 engine/ui/console.cpp

no resemblance (read). The change replaces the old digit-only colour helpers with calls into
marked_text; wrapping, selection and centring stay our own. Similarity: PASS (12 units).

## 7 engine/console/view.cpp (add_line)

no resemblance (read). Carrying a colour into each following line of one print by prefixing the
code that sets it is our own approach. Similarity: WARN 1 on the line-kind-to-name switch, a unit
this branch does not change; it is an enum-to-string switch over our own line kinds, an idiom that
matches only by shape, not a resemblance. 28 units pass.

## 8 engine/console/view_chat.cpp (say)

no resemblance (read). Similarity: PASS (7 units).

## 9 engine/console/console_builtins.cpp (echo)

no resemblance (read). Similarity: PASS (10 units).

# Round 2

Date: 2026-12-19. Branch audited: claude/project-thread-eth9os at ddbfa90 (the escapes reordered).
The same files were read again beside the reference, plus docs/console.md, and the similarity gate
was run again from the same reference files.

Count: 0 of 10 files resemble.

## 1 engine/console/markup.hpp

no resemblance (read). The comment now lists the dollar escapes by the cell each gives, an order
of our own. Similarity: PASS.

## 2 engine/console/markup.cpp

no resemblance (read). The table is now a list of (typed, cell) records sorted by cell, with the
digits as a range of their own in a small lookup function; neither the order nor the shape follows
the reference. Similarity: PASS (18 units, 0 fail, 0 warn).

## 3 to 9

engine/ui/marked_text.hpp, engine/ui/marked_text.cpp, engine/hud/face.cpp, engine/ui/console.cpp,
engine/console/view.cpp, engine/console/view_chat.cpp, engine/console/console_builtins.cpp:
unchanged since round 1, no resemblance (read). Similarity as in round 1: all PASS, except the one
WARN on the line-kind-to-name switch in engine/console/view.cpp, a unit this branch does not change and an idiom
that matches only by shape.

## 10 docs/console.md (the text markup section)

no resemblance (read). Prose and tables in our own words; the escape table runs by cell, an order
of our own. Similarity: PASS (no code units).
