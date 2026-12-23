# match-bot-tricks: audit

**Verdict: clean, at commit e431d5564 (round 3, 2026-12-23).** No open finding. The rounds follow in order; what
round 1 and round 2 found was reworked and read again.

Round 1, 2026-12-23. The three rows' finished files at commit 7db0044ca of the topic's branch, each
read whole beside the reference, the tests included; of files that were there before, the changes
against main. The similarity tool was run with the source named as a first pass; its report stayed
with the auditor. The one later change, 3b290a406 to the walls' code, was read too: see section 2.

Summary: 14 of 32 sections resemble the reference. Two are structure (section 4, four
functions, with its record in section 3, and one helper in section 2); the rest are names or wording only. Several of the words came from the rows'
own text or from the answers, which were written on the reference's side: that is no fault of yours,
but the words are still to go.

## 1 the walls' header (gen3)

resembles (read), kind: wording of one phrase. The rule, the walls with their own areas and counts, the
second set of routes and the gap by measure are our own design, unlike the reference's.
- The head's title and the summary line: "walls that come and go", with "on a bot map" beside it. The
  reference opens with the same words. Say it another way, for instance walls that are there one moment
  and not the next, or movable walls. The same phrase stands at the head of section 2 and section 24.
- The tool's warning rests on the forward declarations and plain records. Leave them.

## 2 the walls' code (gen3)

resembles (read), kind: structure of one helper, and wording.
- `keeps_place`, new in 3b290a406: two differences of corners and the least of their six parts against a
  limit is how the reference writes its own test of two boxes. The loop over the sides that stood there
  before had no likeness. Say it a third way: make the box the two have in common, by a routine of
  its own, and ask whether its shortest side is over a touch.
- The phrase of section 1, in the head and the summary.
The rest of the code shows no resemblance:
- Ground is tied to each wall by its mark or its place, held by a count, and opened by measuring the wall
  against where it rests. The reference does none of these so.
- The pass that spreads a box round the places where ways touch an area is short and follows answer 7
  word for word, so there is hardly another way to write it. Leave it.

## 3 the asked ground's header (gen3)

resembles (read), kind: one record, and wording.
- `BotMarkedArea`: three fields with the same names, in the same order, as the reference's record of the
  same job. Change it with section 4: a list of areas and a list of points beside it, say, with the state
  kept elsewhere.
- `BotBesideAsk`: the note after `tries`, from "to either" to "turns". Say it by the numbers: offsets of 0,
  then one step each way, then two.
- `BotBesideAsk`: the three numbers off, step and tries stand in the reference's order. The values are
  facts and stay; put them in another order, for instance the tries first.
- The rest, the two asks for places and the callbacks, is our own.

## 4 the asked ground's code (gen3)

resembles (read), kind: structure, in four functions. Each follows the reference statement for statement
with other names around it. The behaviour is right and stays; what is wanted is a build of our own.
- `bot_marked_ground`: the same walk, the same skip, the same choice of middle and the same record pushed
  at the end. Split it: first gather the areas, then give each its point by a routine of its own.
- `bot_ground_look`: test, go on when the same, store, count, set the route, in one loop. Part it in two:
  ask the world about all points first and list what differs, then apply the list. Better still, let
  the marked ground be one more holder in the counts that the walls keep, opened and shut by the one
  routine that holds walls, so that there is one switch with reasons counted.
- `bot_way_beside`: the same steps in the same order: size, thin side, the bot's side, the two points, the
  halved counter with a sign that turns, and the crossing tested before the approach. Work it in the
  wall's own frame (across, along), go outwards by step with both sides in an inner loop, and test the
  approach first, since it is the shorter sweep and often the one that fails.
- `bot_place_under`: the same loop with the same two early goings on and the same choice between two areas
  at the end. Make one start a routine that answers with a place or nothing, with one test at its end,
  and let the caller take the first answer.
- `bot_places_in` shows no resemblance: the points are laid evenly and sorted by distance, the
  reference orders them otherwise. Leave it.

## 5 the bot goals' changes (gen3)

no resemblance (read). The choice that was there is cut into parts, and the parts are offered. The
tool's warning on the header rests on forward declarations. Leave it.

## 6 the bot move's changes (gen3)

no resemblance (read). One short function over the state that was there; the reference shuts areas and
has nothing like it.

## 7 the bot map build's changes and its settings (gen3)

no resemblance (read). A rule handed to the build and its name in the kept file's key are our own; the
reference rewrites its input instead. The tool's warnings rest on code that was there before.

## 8 the throw's header (shooter bots)

no resemblance (read). The reasons for a refusal, the finer looks, the foretold hold and the target's
motion have no counterpart. The list of heights has as many entries as the reference's, with other
values in the other direction; that is no likeness to act on. The numbers for letting go are facts.

## 9 the throw's code (shooter bots)

no resemblance (read). Every try is judged, the best few are kept sorted and looked round again. The
order of the tests is our own too.

## 10 the dangerous ground's header (shooter bots)

resembles (read), kind: names. The rules, the step and the refuge are our own design; the family of names
is not.
- The word for such ground, in the file's name, the records' names, the functions and the keywords, is
  the reference's own word for it. It reached you by the row's title. Rename the family by what it is
  about, for instance blast: a blast spot, blast rules, a blast step, a blast refuge.
- The function that answers which spot reaches a place carries exactly the name of the one of that job in
  the reference. It goes with the family; do not keep its second half either.
- `RefugeAsk`: its count of directions is named as the reference names it, and so is the constant for
  directions in section 11. Call both directions; it also tells them from the way beside it.
- The head's "about to blow" is the reference's phrase as well, by way of the row and the answers. Say
  due to burst, or the like.
- The tool's warning on the records is about plain data. Leave their fields.

## 11 the dangerous ground's code (shooter bots)

resembles (read), kind: names, those of section 10. The code shows no resemblance: heat, the time to run
out, the steps looked along and the check of a route are our own. The refuge's two loops, rings outside
and directions inside, are what answer 17 fixes, with a choice of our own by whether it is there in
time. Leave them.

## 12 the goals' header (shooter bots)

resembles (read), kind: wording of one phrase. The title and the summary line say how goals are weighed
in the words of the reference's own summary, by way of the row's text: "weighed by worth and way". Say
it another way, for instance what a goal gives against how long it takes. Offers, openers, bars, the
share and the two forms are our own design.

## 13 the goals' code (shooter bots)

resembles (read), kind: wording, the phrase of section 12 in the head and the summary. No resemblance in
the code: a list of offers weighed after the fact, with openers tied to their bars.

## 14 the watch's header (shooter bots)

no resemblance (read). The words about going in rounds are plain English and stand in the row's title;
leave them.

## 15 the watch's code (shooter bots)

no resemblance (read). Tries counted by kind with clocks that stand while it waits, against a ladder of
times in the reference.

## 16 the bad ways' header (shooter bots)

no resemblance (read). A shared list of places by number, and a watch for a missed leap as a small class.
The watch's four fields are the four facts of answer 27.

## 17 the bad ways' code (shooter bots)

no resemblance (read).
- The leap's test holds the conditions of answer 27 and can hardly hold others. The order of its cases
  and how it is reset are our own. Leave it.
- What takes due places off the list is three lines of a library call, fixed by the rule. Leave it.

## 18 the tricks' header (the older game)

resembles (read), kind: names, only those that follow from section 10: the list of spots, whose each is and
the time it was read at. The last bears the very name spoken of in section 10. They change with the
family. The tool's other warning rests on house comments and plain fields. Leave it.

## 19 the tricks' doors (the older game)

no resemblance (read).

## 20 the tricks' grenades (the older game)

resembles (read), kind: names, only those that follow from section 10. The lob, the wobble and the ground
kept off are our own.

## 21 the tricks' getting unstuck (the older game)

no resemblance (read).

## 22 the missile flown ahead, header (the older game)

resembles (read), kind: names. `Q3MissileEnd` is the name the reference gives its record of the same job,
but for the game's prefix, and three of its fields (where, when, whether it bursts) are named alike.
Rename the record by what it holds, for instance a foreseen burst, and at least the field for the time.
The note that the sky swallows it uses the reference's verb; say that it is lost in the sky.

## 23 the missile flown ahead, code (the older game)

resembles (read), kind: names, those of section 22. The flight goes by the match's own frame and that game's
own bounces, lands and hits told apart; no resemblance in it.

## 24 the walls' test (gen3)

resembles (read), kind: wording, the phrase of section 1 in its head. The two rooms, the gate's shifts and
what is asked of them are our own.

## 25 the asked ground's test (gen3)

resembles (read), kind: wording. The head and the last test's name say how far a point lies in the floor in
the reference's words ("a hair"), by way of the answers. Say two units under the floor, which is what the
test does. The rest is our own.

## 26 the throw's test (shooter bots)

no resemblance (read). A flight of the test's own over a yard with a wall.

## 27 the dangerous ground's test (shooter bots)

no resemblance (read) but for the names of section 10, which change with the family.

## 28 the goals' test (shooter bots)

no resemblance (read) but for the phrase of section 12 in its head. Reword it with that one.

## 29 the watch's test (shooter bots)

no resemblance (read).

## 30 the bad ways' test (shooter bots)

no resemblance (read).

## 31 the tricks' test (the older game)

no resemblance (read) but for the names of section 10. The tool flagged the rooms: a list of boxes for two
rooms and a doorway, with other sizes, another build and another story than the reference's. Leave it.

## 32 the older game's brain: fight, mind, moods, doors, settings

no resemblance (read) in the changes. The three likenesses at file scope that the blind gate gives stand
in main's versions as well (measured), at the same score or higher; they are house comments and tag
lines, and one long record of plain fields. Leave them.

# Round 2

2026-12-23, commit 516cf244b of the topic's branch. Read: every change since 3b290a406, whole, beside the
reference, the tests, skills and rows' files included. What did not change keeps its verdict of round 1.
The similarity tool was run again with the source named: 206 units, 1 fail, 10 warnings, each looked at.

Summary: all structure and all names of round 1 are settled. Three sections (1 with its test 24, 4 and 18)
still hold one phrase each to reword; nothing in the code itself is to change. One of the three phrases
I should have named in round 1.

## R2.1 the walls' header (gen3), and its test

resembles (read), kind: wording of one phrase. The title and summary are settled. Left: a wall "half out of
its place", in the header's list and in the test's head. The reference says just that of the same wall. It
reached you by the row's text and I passed over it in round 1. Say, for instance, a wall moved only part of
the way.

## R2.2 the walls' code (gen3)

no resemblance (read). `out_of_place` compares how far the wall has moved with the two sizes, one direction at a
time: another reckoning than the reference's, with the same answer (worked through by hand). The one
switch with counted reasons has no counterpart. The pass that spreads a box round the ways still draws a
warning. As in round 1: answer 7 fixes it, leave it.

## R2.3 the asked ground's header (gen3)

no resemblance (read). Lists beside each other, the look in two parts, the numbers in another order.

## R2.4 the asked ground's code (gen3)

resembles (read), kind: wording of one comment, new in this round. The four functions show no resemblance
any more: gathered first and given probes after; asked everywhere, then applied through the walls'
counts; the wall's own frame with the steps outward and the approach first; one start that answers
with a place or nothing.
- The comment over `let_down`: its first six words stand in the reference's own comment on its routine of
  that job, and the sentence goes on alike. Say it from the other end, for instance the ground under a
  start, when a bot can walk out of it.

## R2.10 blasts to come, header and code (shooter bots), and their test

no resemblance (read). The family, the count of directions and the head are settled. The loops that now
count in whole steps change nothing here.

## R2.12 the goals' header and code (shooter bots), and their test

no resemblance (read).

## R2.18 the tricks' header (the older game)

resembles (read), kind: wording of one phrase. On the question asked:
- The records: no resemblance, and no order has to go. Measured: the gate's structure score is the same (0.56)
  with the counts taken out, and the same with one bot's record taken out, and the header as it was in round 1
  scores 0.59 by the same run. What it matches is any row of plain fields with a number for a start value.
  None of the meanings, groups or names agree. Leave the split as it is.
- The comments: the gate counts four shared phrases. All but one are house tag lines, or two plain words
  that run into one. The one new in this round is over `q3_brain_keep_off`: "out of the reach of" and then
  what is due. The reference has a note of that very shape on the same act. Say away from a grenade that is
  due to burst. That takes the count back to three, below the limit (measured). The gate still says fail by the
  structure score alone, as it did in round 1: plain fields, not a finding.

## R2.20 the tricks' grenades, doors, walls and getting unstuck (the older game)

no resemblance (read).

## R2.22 the missile flown ahead, header and code (the older game)

no resemblance (read). The record has its own name, fields and order. The tool's warning is about four plain
fields. Leave it.

## R2.25 the tests, the lab and the skills

no resemblance (read), but for the phrase of R2.1 in the walls' test.

## What is left

Three comments: the walls' header with its test, the one over `let_down`, the one over `q3_brain_keep_off`. No
code. With those reworded the topic is clean; a look at the three lines is enough for round 3.

# Round 3

2026-12-23, commit e431d5564 of the topic's branch. Read: the whole commit since round 2, which holds comments
and row and skill text only, no code.

## R3.1 the three comments of round 2

no resemblance (read). The walls' header with its test, the comment over `let_down` and the one over
`q3_brain_keep_off` are each said anew, and so is the same phrase in the row's file and the gen3 skill.

## R3.2 the result

no resemblance (read), in all 32 sections. The similarity tool, run once more on the four files touched, finds
no phrase shared but one of two plain words that run into a house tag line. It still says fail for the
tricks' header by the structure score alone, 0.55: rows of plain fields with start values, looked at in
round 2 and not a finding.
