# thrown-fire-and-bolts: audit

Round 1, 2026-12-23. The twelve finished files at commit ea80f05b6 of the topic's branch, each read
whole beside the reference, its tests included. The similarity tool was run over the reference's
whole client, its laws and its tests as a first pass; its report stayed with the auditor.

Summary: 3 of 12 files resemble the reference, all three lightly: wording of comments in two
headers and the choice of one function's name. No code has to be restructured. The other 9 show no
resemblance. The places to change are under 1, 3 and 4.

## 1 the thrown fire's header (particles)

resembles (read), kind: wording of comments only. The records, the knobs and the calls are our own.
Four places in the comments share turns of phrase with the reference's own; some of them came by way
of the answers. Reword each so that it says the same in other words:
- In the head, THE PILOT: the words from "a short blue" to "nozzle". Say it by its look or its
  job, for instance the unlit gap before the jet that it fills, and its colour after that.
- In the head, THE BILLOWS: the words from "one flat" to "the eye", and the same phrase again over
  the billow's record. Say how it stands to the view instead, for instance as a sprite parallel to
  the screen.
- In the head, FEWER, WHERE FEWER DO: the last clause, from "one the eye sees" to "drawn". Say what is
  saved: a billow that would add nothing over its neighbour from this view.
- In the look's record, the comment over the crowd knobs: the bracket "as the eye sees it" and
  "right behind the last drawn". Say it as a measure: the gap across the view between two billows
  in turn, scaled by the distance over the size.

## 2 the thrown fire's code (particles)

no resemblance (read). The strips are laid by one routine each over a run of parts, the loop goes from
the newest by index, joined parts are listed for the flight and not removed, and the fade when the
nozzle stops, the near fade and the hearts are our own.
- The crowding test, which the tool flagged: it is the law of answer 7 written out, with our own
  helper types, names and early way out. What is alike is the arithmetic, which the law fixes.
  Leave it.
- The file scope: only house comments and tag lines are shared. Leave it.
- The knob that spaces a strip's points (half a size, or behind) is also only the fact.

## 3 the seeking bolts' header (particles)

resembles (read), kind: wording and order of one passage of comment. The records the tool flagged are
plain data every world query has (a share of the way, a normal, a flag), with our own fields
for marks, creep and serial; leave them.
- In the head, THE MARKS: the passage from "the nearest first" to the word "PROBES". It says the same
  three things in the same order and almost the same words as the reference's own description. Rewrite
  the bullet from another end: begin with what a bolt may end on (somebody, a face, the air), then
  how a free bolt probes, and last how the foes are shared out.
- In the head, THE LINE: the opening of its second sentence, about the dice and a bolt that keeps its
  bends, and the words "struck somebody" in the last. Say that the bends come from a number fixed for
  the mark, and speak of a bolt that holds a foe.

## 4 the seeking bolts' code (particles)

resembles (read), kind: one function's name. The function that sends the probes and fills a mark from
the first that meets something carries the same name as the one of that job in the reference. It is an
obvious name and its body is our own, but rename it for what ours does, for instance for probing or
for taking a mark. The rest shows no resemblance:
- The foes are kept in a short sorted list as they are met, the three probes are one routine that
  returns a line, holding on is a test of its own with a look along the way, and the bends turn about
  the line in its own frame instead of along the world's axes.
- The one-line helper for a random number either side of nought is as short as such a helper can be, and
  both sides have one. Leave it.
- Forks are laid after the trunk from dice of their own. The width law is the one of answer 16 with
  its knobs, which is a fact.
- The file scope: vector helpers and house comments. Leave it.

## 5 the thrown look's header (render)

no resemblance (read). A film made at load, sprites, beams and lamps are a design the reference does
not have. The tool's warning rests on plain records and house comments. Leave it.

## 6 the thrown look's code (render)

no resemblance (read). Noise, heat and the blackbody's colours, discs along a strip, the lift toward
the eye, the mix of two frames and the beam's segments have no counterpart. The warning on its file
scope rests on tag lines and the usual opening of a file. Leave it.

## 7 the thrown fire's test

no resemblance (read). The cases test our own parts one at a time (strips, let go, film, joining,
crowding, the eye, hearts, knobs) with our own stream. The reference's test flies a whole stream.

## 8 the seeking bolts' test

no resemblance (read). The room, the marks held and let go, the probes and the line's laws are our own
cases. The list of foes of which only some count, and a fading line that is whole at one end and gone
and narrower at the other, are asserted by both; they are the facts of answer 21, written in our own way.

## 9 the thrown look's test

no resemblance (read). Nothing in the reference tests a film, sprites or beams.

## 10 the thrown fire's lab

no resemblance (read). Its plain flight (drag, rise, sliding along a face) is the lab's own and does
not follow the reference's flight. The tool's warning on its knob parser is a false one.

## 11 the seeking bolts' lab

no resemblance (read).

## 12 the labs' hall

no resemblance (read). Three functions were flagged against routines with quite other jobs (a distance,
a box between two points, a camera): common shapes of vector code. The trace is the usual
slab test of a ray and a box, and it is our own.

# Round 2

2026-12-23, commit 7665d478d. Read again: the three changed files, the changed line of the thrown look's
code, and the two new sections of the rendering document. The verdicts of round 1 for 1, 3 and 4
are replaced by these. Summary: no code file resembles the reference now. One sentence of the
document is to be reworded.

## 1 the thrown fire's header, again

no resemblance (read). All four places are in our own words, and no phrase of five words is shared with the
reference any more. The first round's failure is gone.

## 3 the seeking bolts' header, again

no resemblance (read). The marks are now told from what a bolt may end on, and the foes come last. The line's
bends are told by a number fixed for the mark. No phrase is shared any more.

## 4 the seeking bolts' code, again

no resemblance (read). The function has its own name now, and nothing else changed.

## 6 the thrown look's code, again

no resemblance (read). The new line places the edge of a film picture, which the reference does not work out.

## 13 the rendering document: Thrown fire

no resemblance (read).

## 14 the rendering document: Seeking bolts

resembles (read), kind: wording of one half sentence. In the bullet on the line, the words from "so a bolt
keeps" to "one place" are almost the reference's own. Say it as the header now does: the shape lasts
as long as the mark does. The rest is our own.

## 15 the similarity tool in this round

The tool still says FAIL for the file scope of both headers (1 and 3), by its translation rule, run
against the whole client. Read by eye, this is a false alarm (read): both headers are rows of plain
records with defaults, so what it compares is braces and fields. The nearest matches it names
are records for quite other jobs (a held weapon and a level's figures, a shaking view), with no field
list, order, name or number in common with ours. The change of wording did not cause it.
But the lift rules want a pass or an explained warning from this gate, and do not let a rewrite in by the
reviewed list, and the auditor cannot waive that. So before the merge, reshape each header until it no longer
fails, for instance by parting what is handed in from what comes out into two headers, or the knobs from
the rest. Then run the gate again. If it still fails, bring it to the coordinator with this reason.
