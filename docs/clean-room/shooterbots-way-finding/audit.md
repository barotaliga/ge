# shooterbots-way-finding: audit

Round 1. Read: every file asked for, and the new Quake II step beside them, as pushed at a42be3e6f, beside
the reference and its tests. First pass by the similarity gate, against all of the reference's files
on this subject (more than the two you compared with), source shown in the auditor's own container
only: 2 failures and 9 warnings in 196 units. The gate over our whole tree, across the licence line,
gives no failure, and names none of these files. (measured)

Result: 4 of 28 files resemble, each in a comment of one line or a part of one. No file resembles in
structure, names, or the order of its numbers. Four small rewordings are asked for. (read)

## 1

kits/shooterbots/way.hpp: resembles, in one comment. (read)

- Place: lines 1 and 2, the first sentence of the head, from "FELT OUT WITH" to "to a place". Kind:
  comment. Say it another way, for one by what the search is given and what it gives back.
- The rest of the head, the goal's record, the paces and the search's class are your own. (read)

## 2

kits/shooterbots/way.cpp: no resemblance. (read)

- The search by seconds with a bound that holds, breath carried along the way, the kept answer for
  what nothing leads to and the second search for the bars are your own design.
- The warning on the box distance (off_box) is a sum any box helper has.

## 3

kits/shooterbots/way_level.hpp: resembles, in one comment. (read)

- Place: line 63, the comment beside "afloat". Kind: comment. Reword it.
- The body handed in as numbers, the callbacks, zones, carries and things have no counterpart. (read)

## 4

kits/shooterbots/way_look.hpp: resembles, in one comment. (read)

- Place: line 6, "one too steep to stand on a slide". Kind: comment. Reword it.
- The other common words there ("wider than he is", "at the top of the water") are plain speech. (read)

## 5

kits/shooterbots/way_look.cpp: no resemblance. (read)

- The order of tries follows the facts of the answers: what a body can do, the plainest first. The
  split, the names, the box of all that was swept and the search for a gap's own middle are yours.
- The warning on the constants' comments is on short common words. Nothing to change. (read)

## 6

kits/shooterbots/way_leap.cpp: no resemblance. (read) One flight reckoned for every kind of jump is
another method altogether.

## 7

kits/shooterbots/way_ladder.cpp: no resemblance. (read)

## 8

kits/shooterbots/way_water.cpp: no resemblance. (read) Water felt out in height is another method.

## 9

kits/shooterbots/way_memory.hpp: no resemblance. (read)

## 10

kits/shooterbots/way_memory.cpp: no resemblance. (read) Lists by column, legs in one store, and
forgetting by the box that was felt through are your own.

## 11

kits/shooterbots/way_feet.hpp: no resemblance. (read) The warning on the class outline is the shape of short
declarations with the names taken out. What they hold and how they are split differ.

## 12

kits/shooterbots/way_feet.cpp: resembles, in one comment. (read)

- Place: line 55, the comment over the last test of "reached". Kind: comment. The wording came to you
  through answer 29, so the fault is the reader's. Reword it.
- The failure on "step" is noise by eye: it is set beside another long function, one
  that decides what to do, not how to go. The patience, the keys by gait, the line kept beside an edge
  and the slowing before a turn are your own. (read)
- It would be better split all the same: the check for headway, the keys for each gait and the walk
  along a line are three things. That also clears the gate for good. This is advice, no condition.
- The leap in phases, the ladder and the swim have no counterpart in structure. (read)

## 13

kits/shooterbots/way_play.hpp: no resemblance. (read)

## 14

kits/shooterbots/way_play.cpp: no resemblance. (read)

## 15

kits/shooterbots/way_world.hpp: no resemblance. (read)

## 16

kits/shooterbots/way_world.cpp: no resemblance. (read)

## 17

games/shooters_edge/classic/way_map.hpp: no resemblance. (read)

## 18

games/shooters_edge/classic/way_map.cpp: no resemblance. (read) A map file read for its doors, lifts
and teleporters has no counterpart.

## 19

games/shooters_edge/labs/gpu_se_way_lab.cpp: no resemblance. (read)

- The failure on "run_level" is noise by eye. It is a long function of common shapes set
  beside another long function on another subject. (read)
- As advice: drawing the trips, timing them, playing them and writing the report are four functions.

## 20

games/shooters_edge/games/q3/labs/q3_lab_ways.hpp: no resemblance. (read)

## 21

games/shooters_edge/games/q3/labs/q3_lab_ways.cpp: no resemblance. (read)

## 22

tests/way_halls.hpp: no resemblance. (read) The warning on "build" is the kit's own order of
calls (write a world, read it, trace it), which many older tests of this tree have too.

## 23

tests/shooterbots_way_test.cpp: no resemblance. (read) The halls, their sizes, the cases and their order
are your own.

## 24

tests/shooterbots_way_feet_test.cpp: no resemblance. (read)

## 25

tests/shooters_edge_q2_way_test.cpp: no resemblance. (read)

## 26

tests/classic_way_map_test.cpp: no resemblance. (read)

## 27

The header and the code of q2_step in games/shooters_edge/games/q2/defs, two files: no resemblance. (read)

## 28

The follow-up row M77fj: every number in it is right. (read) Two facts are missing, and one path.

- Where he begins to swim: with water 8 over his origin, so "waist" is 8 and not the default. (read)
- In single player 850 ms must pass between two jumps, 500 in multiplayer. The feet know no such
  rest: a leap asked for too soon would take him off the edge without a jump. (derived)
- The row points to a folder under docs/clean-room that the branch does not hold yet. The questions,
  the answers and this audit go there with the change. (read)

## 29

Second reading, at 81dc3224a: files that resemble: none of 28. The audit passes. (read)

- The four comments named in sections 1, 3, 4 and 12 are in your own words now. (read)
- The new part of the hop in kits/shooterbots/way_look.cpp: no resemblance. Going up to the face of
  what stands in the way and coming down just over its edge has no counterpart. (read)
- The new lines of games/shooters_edge/classic/way_map.cpp and its header: no resemblance. (read)
- The split of the feet and of the lab, and the new test of narrow ledges: no resemblance. (read)
- tests/shooterbots_way_halls.hpp is the file of section 22 under another name, unchanged. (measured)
- The gate against all of the reference's files on this subject: 1 failure and 6 warnings in 242
  units. The failure is the class outline of kits/shooterbots/way_feet.hpp, a warning before, over the
  threshold by its three new declarations. It is a run of short declarations with the names taken
  out, no name is shared, and what they do is split another way. Noise, and the warnings are of the
  same kind. The gate over the whole tree gives no failure. (measured)

## 30

A fact to set right in the reading of maps, apart from the audit. In single player a hinged door and a
sliding one follow the same rule, so a hinged door does not open to a hand whatever its name. (read)

- A door whose own key says it is locked for good, or wants a key he lacks, is shut. (read)
- Else it is shut to a hand when some other entity of the map has the door's name as its target. Two
  kinds of entity do not count there: the triggers that open doors for characters
  (trigger_aidoor) and the unseen use areas (func_invisible_user). (read)
- A door with a name that nothing else targets opens to a hand, hinged or sliding. (read)
- In a team of doors the first one's lock holds for all. (read)
