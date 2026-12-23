# campaign-player: questions

`kits/shooterbots` (GPL-2.0-or-later) gets a player that takes any single-player level from its start to
its exit: the level's steps as a table, and a body that walks, heals, reloads, fights, works switches and
waits (rows M77dg and M77dm). A game hands in its answers (who is an enemy, what heals, what a hand or a
shot opens, whether a scene holds him) and its commands. The reference is the part of this tree the rows
name, under another licence, so only facts cross. The way search and the feet on it are shared already
(rows M77df, M77dl, M77gd) and are NOT asked about, except where he leans on them. The reference's own
game must be able to move onto the shared part later with every recorded run still reaching its exit.

What the rows and the kept notes already say, no need to repeat: shut off from a step he tries every
switch he can get to and then hunts the enemies left; a switch may be off or resting and he waits by it,
and one he used counts only by his own press; a bar, a grate or a locked door's beam is shot, crouched
too; an enemy his fire does nothing to is let be for a while; a scene nothing can cut short is waited
out; no save under 30 health, the first save is kept, he goes back by two saves at most; a save from
before the step is loaded after 4 minutes stuck, twice at most; two far men shot at in turn share one
clock; a sidestep must not set his patience back; a choice is kept rather than made anew each moment.

Give every number with its unit. "He" is the bot.

## The level as steps

1. Which kinds of step are there, what does each hold, and what makes each done? (Reach a trigger, reach
   a place, use a thing, ride, break, kill, lie in wait, anything else.)
2. How is a thing in the level named by a step (by its name, its kind, the nearest to a spot), and what
   happens when several, or none, answer to it, or when it is gone by the time he gets there?
3. Can steps be skipped, repeated, done out of order, or be optional? What happens when a step is done
   already, by him or by the level itself?
4. What may a step ask for beyond its goal (a weapon, health, a longest time, silence, patience, not
   fighting, a stance)? Which of these were really needed to finish levels, and how many of the 22
   levels need any steps between the start and the exit at all?
5. How is the level's end recognised, and what counts as failure?

## What he does each moment

6. In what order of importance do his wants stand (being held by a scene, a fight, a danger underfoot,
   healing, reloading, the step, looting), and which may interrupt which? How is swaying between two
   wants kept from happening?
7. How does he know that a scene holds him, and what does he press or not press during it?
8. What does he do for things picked up: when does he leave his way for health, armour, ammunition or a
   weapon, how far, below which levels, and when is one given up?
9. When does he reload, and when does he change weapon and to which?

## Switches, doors, breakable things

10. How is a thing worked by hand: from how near, looking where, how long is the key held, how often is
    it tried again, and how does he tell that it worked?
11. When the step's goal is shut off: what exactly is tried, in which order, how long each, and what is
    remembered of what was tried? When does he start over?
12. How are doors met on the way: opened by coming near, by hand, locked, shut by somebody standing in
    them, two leaves, a door that closes on him?
13. How is a thing that must be broken dealt with: which weapon, from where, aimed at what, how long,
    and what if it does not break?
14. Lifts, moving floors and rides: who waits, where does he stand, how is the ride known to be over?

## Fighting, as far as a level needs it (the finer skills are other rows)

15. Whom does he fight: who counts as an enemy, from how far off, only when seen or also when heard or
    hit by, and whom does he leave alone?
16. How is the one to shoot chosen and how long is the choice kept? When is one given up, and for how
    long is he let be?
17. Does he stand, sidestep, back off or go on along his way while he shoots? When does he go after
    one out of sight, and when not?
18. How does he aim (how quickly does the view turn, how near to the mark before he fires, which part
    of the body) and how does he keep from hitting friends or himself?
19. When a step is held up by the living, how are those to hunt found, and in what order?

## Being stuck

20. How is it noticed that he gets nowhere, on which clocks, and what is tried in turn (with times)?
21. What was tried and did NOT help, or made it worse?

## The run and its saves

22. When is a save made (how often, in what state of his and of the level's), how many are kept, and
    which one is gone back to after a death, after a second death in the same place, and when stuck?
    When is a save judged bad?
23. When a run goes on from a save, what of the bot's own state is set back with it and what is kept?
24. What makes a run repeat to the last bit, and what goes into the recorded trail (how often, which
    values, how rounded)?
25. What is the longest a run may take, and the most deaths, before it is called stopped? What does a
    stopped run report, so that the next person knows what to mend?
26. How is "what can be got to from the start and what shuts the rest off" listed, and which use did it
    prove to have? How is a run begun part way into a level?

## The seam

27. List every question the player asks of the game and every order it gives, in words, with what it
    does with the answer. Mark which belong to that one game alone.
28. Which behaviours do the reference's own tests hold (each in words, with what is built for it and the
    numbers asserted)?
29. List the numbers that were tuned so that levels could be finished, and what went wrong without each.
30. What in it would you call a fault or a limit, so that ours need not repeat it? Which parts only suit
    that game?
31. For the 22 levels together: which kinds of step are used how often, and which three levels ask for
    the most unusual things (described as behaviour)?
