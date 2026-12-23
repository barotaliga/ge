# shooterbots-way-finding: questions

`kits/shooterbots` (GPL-2.0-or-later) gets a search for a way through any level with nothing made
ready beforehand: from where a player stands, over the level as it stands now, with his own body and
the ways he can move (rows M77df and M77dl). A game hands in its level (a sweep, what is in a point,
what may open or break) and its own numbers. The reference is the part of this tree the rows name,
which is under another licence, so only facts cross. The reference's own game must later play on the
shared search with every recorded run still reaching its exit, so please say what its callers rely on.

What the rows and the kept notes already say, so no need to repeat it: places are kept on a grid of 12
units and a step's height; what may move makes a place doubtful and it is felt again every few seconds;
doors that open and boards that break are left out of the sweeps; a hurting fall is taken by the weak
only when nothing else leads there; a leap off an edge onto a floor far below is a leg of its own; under
water places are felt out in height too; the same search answers "nearest place nobody sees" and
"nearest place that sees this"; a trigger's true shape is tested, not its box.

Below, "place" is one spot the search keeps, "leg" is one move between two places. Give every number
with its unit. Following the way with keys (the feet) is asked about only where it says so.

## What is asked and what comes back

1. What does a caller hand in for one search (start, body sizes, the goal and which kinds of goal there
   are, health, what is allowed or forbidden, limits on time or places)?
2. What comes back: which facts about each leg and each place on the way, and what when there is no way?
   When no way exists, how is "what shuts it off" worked out, and how sure is it?
3. What does a caller do with a found way over time: how often is it asked again, when is an old way
   kept, and what makes it be thrown away?
4. Which questions other than "a way to here" are answered by the same search, and how do they differ in
   goal, cost or limits?

## Places

5. How is a place found from a point: how far down is floor looked for, how steep may it be, what makes a
   place no place (too tight, harmful liquid, a brink), and which body is tried first (standing, stooped)?
6. What makes two spots the same place (the grid across, the height), and is the place kept at the grid's
   middle or where the body really came to? What does that do in a gap hardly wider than the body?
7. What is remembered about a place, and from one search to the next? What makes it doubtful, how long is
   a doubtful one believed, and how is it told that something near it moved?
8. Is there a limit to the places or to the work done in one frame, and is a long search spread over
   frames? How long does a search of a whole level take and how many places does it hold (measured, if it
   can be run; name three levels)?

## Legs: for each, when it is tried, how it is proved, what it costs, and what makes it refused

9. Is a leg proved by playing the player's real move command by command, or by sweeping the body along the
   straight parts, or by a formula for the arc? If it differs by kind, say for each.
10. Walk: how long is one stride, how many directions, how are stairs, slopes and small drops taken?
    How is he kept off a brink?
11. Stooped walk: when is it tried, how does he get into and out of the stoop?
12. Jump up onto something: the greatest height, how far across, the room needed overhead, standing or
    on the run?
13. Leap over a gap: how the furthest reach is known, the run-up, how the arc is felt, which directions
    and distances are tried from which places?
14. Drop and long fall: the furthest, when it hurts and how much, who may take it, and the leap off an
    edge onto a floor far below.
15. Ladder: how a ladder is recognised, getting on from below, getting on from above, climbing, leaving
    at the top and at the bottom, and jumping off.
16. Slope too steep to stand on: is sliding down it a leg, and how is it felt?
17. Water: getting in, swimming at the surface and under it, the grid in height, air (how long, how is
    the way up guaranteed), climbing out at a bank, currents, and harmful liquids.
18. Are lifts, moving floors, teleporters and pushes part of the search, or the caller's business?
19. Is there any other kind of leg (squeezing through, a corner leapt out of, tilting boards)?

## Cost and order

20. The cost of each kind of leg (in seconds, units, or anything else), and every extra charge (a brink,
    a doubtful place, a door, a hurting fall, being seen, crouching). Which numbers were tuned so that
    levels could be finished, and what went wrong without them?
21. Which kind of search is it (cheapest first, with or without a guess of what is left), and how are
    ties settled so that a run repeats?

## The level as handed in

22. Which facts about the level does it need (sweeps, what is in a point, which things are left out of the
    sweep, bodies of others, triggers), and which of them belong to that one game?
23. Doors, breakable things, gratings, glass: how are they told apart, what is assumed of each on a way
    (opens by itself, wants a key, wants a switch, wants a shot), and how does the way say what must be
    done and where?
24. Other bodies: do they shut a place, and for how long?
25. How is the goal judged reached: for a point, a box, a trigger's shape, a thing to be used from a
    distance or seen from one side?

## Sight

26. For "nobody sees" and "sees this": from which height to which points is sight tested, against whom,
    how many places are tried, how far away at most, and what is chosen among those found?

## Numbers and proof

27. List every number a game hands in or could hand in (body, step, speeds, jump, gravity, falls, air),
    with its unit and value there.
28. Which behaviours do the reference's own tests hold (name each in words, with the level built for it and
    the numbers asserted)? These must still pass when its game moves over.
29. Which part of the following with keys belongs together with the search, because the way can not be
    used without knowing it (how near is a place reached, when is the next leg taken, how is a leap's
    take-off lined up, how is a ladder left)?
30. What in it would you call a fault or a limit (slow, order of trying, a fixed number that only suits
    that game), so ours need not repeat it?
