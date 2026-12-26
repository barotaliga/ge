# work-beside-a-game: questions

`engine/core` (MPL-2.0) gets the pieces a game needs to do seconds of work while it is being played: a loop
split over threads of its own, a rule for how many of them, and a way to follow the work and give it up
(row M77ee). The reference is the part of this tree the row names, under another licence, so only facts
cross. The engine already has a loop in contiguous bands on one shared pool (at most 8
threads, a second caller runs on its own thread alone); it is NOT asked about. Give every number with its
unit. "The caller" is the thread that starts the work.

## The loop on its own threads

1. What does a caller hand in, and what is a piece: an index, a range, of what size? In which order are
   pieces taken, and what is promised about which thread runs one?
2. Does the caller's thread do pieces too? When are the threads started and ended, and what does one use
   cost as measured?
3. Why does this work not go on the engine's shared pool? What went wrong, or would, when it did?
4. What happens with no pieces, with one, with one thread asked for, when a thread cannot be started, and
   when a piece fails?
5. How is the outcome the same bytes for any number of threads? What must a piece's writer keep to?
6. Do the threads run at a lower priority, or give way to the game in any other manner?

## How many threads

7. How is the number beside a game worked out from the machine's? What is it on 2, 4, 8 and 16 threads, and
   when the machine will not say? Is it different when no game is running?
8. Which measurements led to that rule (the game's frame rate with and without the work beside it)?

## Following it and giving it up

9. What can the watcher tell the work, and the work the watcher? From which thread is each called, and how
   often?
10. How is the share done worked out over stages of very unlike length, and how is it kept from going back?
    Who sets the stages' weights?
11. How soon after a stop is asked for does the work end, as a promise and as measured? What is left behind
    (a half result, a file, threads), and how does a caller tell a stopped result from a failed one?
12. The row says a piece asks for the stop on the caller's thread only. What was the fault that led to it, and
    how do the other threads learn of the stop?
13. How do long loops inside one piece ask, and how often is that worth it? What did the asking cost?

## Its users

14. Which works use it today, how long does each take alone and beside a game, and what does each need that
    the others do not? (The map reads, the bot map's build, anything else.)
15. Which long works of the other games do not use it and would gain (the bots' navigation, a baked light),
    how long do they take, and do they run on the game's own thread today?
16. What would you do differently, and which faults are known?
