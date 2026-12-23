# match-bot-tricks: questions

Three things a game's match bots do are to be shared by every game: a bot map whose walls open and
shut in the match (row M77do, into `kits/gen3`), throws foreseen and dangerous ground kept off (row
M77dp, into `kits/shooterbots`), and opening the way and not going in rounds (row M77dq, into
`kits/shooterbots`). Both kits are GPL-2.0-or-later. The reference is the part of this tree the rows
name, which is under another licence, so only facts cross. The reference's own game must later play
on the shared parts with its matches unchanged, so please say what its callers rely on.

What the rows and the kept notes already say, so no need to repeat it: walls that may go are ground
built as ground that can be shut; a bot takes the ground beside a wall that stands half out of its
place; an area whose ways start and end further apart than it can be is false ground and is shut; a
throw is picked by flying each of a few heights through the game's own flight; a lit grenade is held
until its fuse suits; a bot with no way to its goal remembers the best such goal; one held up tries
its feet, then another way, then another goal.

Give every number with its unit, and say of each whether it was tuned (and what went wrong without
it) or simply chosen. Say which facts belong to that one game only.

## A. Walls that open and shut on the bot map

1. Which things on a map may go or come, as the game sorts them (doors, breakable walls, built and
   blown things, gates a script moves), and which facts about each does the bot map need before the
   build: is a wall taken out of the solids, marked, or built twice?
2. How is the ground inside or on top of such a wall told from the ground round it once the map is
   built, and how is an area tied to its wall? What of an area that lies partly in the wall and
   partly outside it, one that two walls share, and one that is on top of a wall (stood on only while
   the wall stands)?
3. During the match, what is watched about each wall (is it there, is it solid, where does it stand,
   how far has it moved), how often, and what makes its ground open or shut?
4. What happens to a wall that starts absent and is built later, and one that moves away in part? How
   far out of its place must it be before its ground opens?
5. The gap beside a wall that stands half out of its place: how is that found, and what does a bot
   do with it?
6. How is the ground under a point found when the plain lookup of an area fails (how far down or
   round is looked, with which body, what is preferred among several)?
7. False ground: what is measured exactly, against what limit, on which areas, and when is it done
   (once at the start or again)? Which maps or shapes needed it?
8. Does anything else have to be told when ground opens or shuts (kept routes, bots under way,
   goals), and what does a match cost for it (time a frame, number of areas watched, measured on
   one or two maps when it can be run)?
9. Does a bot map kept from an earlier match stay valid when the set of walls that may go changes?
   What is in the name or the check of the kept file for it?

## B. Throws foreseen and dangerous ground

10. When does a bot consider a throw: which facts about the target (seen now, seen lately, standing
    still, behind cover, a place and not a person), distance, how many it holds, how long since its
    last, and what chance?
11. How are the tries laid out: how many heights or angles, which ones, does the way across change
    too, is the force of the throw fixed or part of the try, and is the thrower's own motion counted?
12. How is one try flown: step length, bounces, what it meets (bodies, walls, liquid), and when does
    it end (the fuse, a touch, coming to rest)? Is the target's motion foreseen?
13. How is a try judged: how near must it burst, how is "walled off from its target" tested, what
    makes one try better than another, and at which distance from the thrower or a teammate is it
    refused? Do teammates' motions count?
14. The lit grenade: when is it lit, what decides how long it is held, what is the longest, what if
    the target or the thrower dies, the target is lost from sight, or the view is not yet on the
    aim? How near the aim must the view be before it is let go?
15. Which weapons besides hand grenades use the same foresight (rockets, mounted guns, called
    artillery, smoke, placed charges), and what differs for each?
16. Dangerous ground: what counts (a lit grenade, a placed charge, called artillery, fire, gas), the
    radius and the time for each, and which of these does a bot know of (its own team's, only what it
    sees or hears)?
17. What does a bot standing on dangerous ground do: how is the place to go chosen, how far, how is
    it checked that it gets there in time, and what is dropped meanwhile (its goal, its fight)? What
    if no place is safe?
18. How is a bot under way kept from walking onto it: is ground shut to its routes, is it stopped at
    the edge, or is another goal taken? How long, and how is it kept from standing at the edge for
    ever?
19. Is anything thrown back, kicked away or shot, and is anyone warned?

## C. Opening the way, and not going in rounds

20. How is a goal weighed: what is a goal's worth (range of the numbers), how does the way's time
    enter, what else is added or taken away (the goal it already has, teammates on the same goal,
    distance, its class or gear)? How often is it weighed anew?
21. A goal with no way: how is that known, how is the best of them remembered and for how long, and
    what is then asked of the game to find what stands in the way?
22. How is the thing that opens a way (a wall to clear, a lever, a mounted gun, a gate somebody else
    opens) tied to the goal behind it, how is its worth worked out from that goal's, and how is it
    proved that opening it really gives a way? How deep does it go (a lever behind a wall)?
23. What if the bot itself can not open it: does it wait, go along with one who can, or leave it?
24. Being held up: how is it noticed (which distance in which time, or progress along the way), and
    which things are not being held up (waiting for a lift or a door, a fight, aiming, using
    something)?
25. The steps taken when held up, in the order they are seen, each with its time or count: what the
    feet try, how another way is chosen (what is shut to it and for how long), and when another goal
    is taken?
26. A goal pursued too long: how long is that, does it depend on the way's time, how long is it left
    alone, and is it left alone by that bot only or the team? What resets the count?
27. Rounds: how is going round between two goals or climbing and falling for ever noticed (the kept
    notes say a leap at a gun it could not reach did this), as something of its own or by the same
    clock as question 26? What was changed for it?
28. Which outside events clear what it holds against goals and ways (a wall gone, a respawn, a new
    round, the goal taken by another)?

## Numbers and proof

29. List every number a game hands in or could hand in for A, B and C, with its unit and value there.
30. Which behaviours do the reference's own tests hold (each in words, with the level built for it and
    the numbers asserted)? These must still pass when its game moves over.
31. What in it would you call a fault or a limit (slow, an order that matters by accident, a number
    that only suits that game), so ours need not repeat it?
