# shooter-flame-stream: audit

Round 1. Read: the nine files as pushed at 62da78ef8, beside the reference and beside the older source
the reference was itself written from. First pass by the similarity gate, source shown in the auditor's
own container only (measured): against the reference 0 failures and 6 warnings in 88 units; against the
older source 0 failures and 0 warnings. Each warning was then read by eye.

Result: 0 of 9 files resemble.

## 1

genres/shooter/flame_stream.hpp: no resemblance (read).

- The warning on the flying of one flame is the loop any swept mover has: go, stop, turn, go on with
  what is left. Ours works a step out exactly, has a fixed count of turns and puts a flame out in
  solid and in the sky, which the reference does not (read).
- The warning on the file's head is the shape of plain records. The fields, their order and their
  grouping are ours (read).
- The weak nozzle's formula and the fourth power of the push are the ones the answers give in
  words (4 and 6). They are facts of the numbers, each a line long (read).
- Lighting by a due time, a jet closed by one missed step, and size worked out from age with nothing
  stored are our own design (read).

## 2

genres/shooter/flame_reach.hpp: no resemblance (read). The warning is on common words in the head
comment. A wait that gives back a late touch and a heat kept as a fraction are not in the reference (read).

## 3

games/shooters_edge/games/q1/server/rules_common_flame.cpp: no resemblance (read). Flames and scorches as a
program's entities have no counterpart in the reference.

## 4

games/shooters_edge/client/effects/thrown_fire.hpp: no resemblance (read). The warning is on common words in the
head comment.

## 5

games/shooters_edge/client/effects/thrown_fire.cpp: no resemblance (read). The warning is on finding a nozzle in a
list or adding one, which is a common shape. What it looks for and what it does then differ.

## 6

games/shooters_edge/client/effects/world_fx_fire.cpp: no resemblance (read). The fire is drawn another way
altogether, from other numbers.

## 7

genres/shooter/labs/flame_stream_lab.cpp: no resemblance (read).

## 8

tests/shooter_flame_stream_test.cpp: no resemblance (read). Its tables are the measured ones of the
answers (21); its checks and their order are its own.

## 9

tests/shooters_edge_q1_flamethrower_test.cpp: no resemblance (read). The warning is on common words in
the head comment.
