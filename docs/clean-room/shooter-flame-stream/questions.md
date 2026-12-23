# shooter-flame-stream: questions

`genres/shooter` (GPL-2.0-or-later) gets a stream of thrown fire any shooter can use: fed from a
nozzle, its pieces slow, swell, pile up at walls and heat whom they reach, the same for the server
that judges it and the client that draws it (row M77ej). A game hands in its own numbers. The
reference is the part of this tree the row names, which is under another licence, so only facts
cross. The reference's own game must later play on the shared stream with its tests unchanged, so
the facts have to be complete enough for the same places, sizes and harm to come out.

What the row and the kept notes already say: nozzles go in and pieces of fire come out; the world is
asked by a sweep handed in; there is no picture and no game state in it. How the fire LOOKS (which
pictures, how they are thinned far away) is another row and is not asked for here.

Below, "piece" is one travelling part of the stream. Please give every number with its unit, and say
which numbers differ between the campaign, a match, a fire trap and a burning creature's breath, so
that we know which ones a game has to be able to hand in.

## Feeding the stream

1. What does a nozzle tell the stream each frame (place, direction, the holder's velocity, whether it
   burns or only idles, its kind)? What identifies a nozzle from one frame to the next?
2. How many pieces leave a nozzle a second, and what sets it (a time step, a distance)? When a frame
   is longer than that step, where and with what age do the pieces in between start, and how is the
   nozzle's own movement and turning between two frames spread over them?
3. What happens on the first frame of a burst, after a pause, and when the trigger is let go: is
   there a wind-up, and do pieces already in flight change in any way?
4. A piece's start: its place relative to the nozzle, its speed and direction, how much of the holder's
   velocity it takes, any random part (what is random, its size, and where the random number
   comes from, so that server and client agree), its size and its life.

## In flight

5. How does a piece's speed fall with its age: the law (constant loss, a share a second, a floor),
   its numbers, and any delay before it begins? Is it worked out from the age alone or step by
   step, and how does the length of the frame change the result?
6. Does a piece rise, fall or drift otherwise? Is an older piece pushed along by newer ones behind
   it? If so, when and by how much?
7. How does its size grow (from, to, over what time or by what speed), and does the size depend on
   anything besides age (walls met, holding the trigger, joining)?
8. When does a piece end? Name every cause (life, size, speed, water, a sky, leaving the world), and
   whether it ends at once or fades.
9. Are pieces ever joined into one? When (distance, age, count), and what do the place, size, speed,
   age and heat of the joined piece become?
10. Is there a limit to how many pieces are kept, for a nozzle or for all, and what gives way?
11. In what order do the visible events of one frame happen (feeding, slowing, moving, turning at
    walls, growing, joining, ending), as far as it changes the outcome?

## At walls

12. What is swept through the world (a point or a box, of which size) and what stops it (which kinds
    of thing: world, movers, bodies, the holder)?
13. When a piece meets a wall: where does it end up, what direction and speed does it take, does it
    slide along the wall, bounce, or stop, and does it lose speed, life or size, or grow faster? Say
    what happens head on, at a shallow angle, in a corner, on a floor and under a ceiling.
14. How many walls can one piece meet in one frame? What if it starts inside something solid?

## Whom it reaches

15. How is it decided that a piece reaches a body: which shape of the piece is held against which
    shape of the body, must there be a clear line and from where to where, and how is the holder
    himself spared (always, or only at first)?
16. What does one reach do: how much harm or heat, how often for the same body, does it depend on the
    piece's age, size or speed, on the distance, or on how many pieces touch at once? How is it
    rounded, and does the frame's length change the harm per second?
17. "Heat": is there a store on the body that fills and drains? If so its units, how it fills and
    drains, what happens at each threshold (alight, burning on, how long, how much harm, how it is
    put out), and which of it belongs to the stream and which to the game's own rules.
18. Does the fire push a body, or hurt through a thin wall, a door, a grate, water or glass?
19. Which bodies are passed over (own side, no harm, dead, not solid, spectators), and is that decided
    in the stream's part or by the game?

## Numbers and proof

20. List every number a game hands in or could hand in, with its unit and its value for each of the
    four users named above.
21. (measured) With the campaign's numbers, no random part if it can be left out (otherwise say the
    seed's effect), frames of 10 ms, the nozzle still at the origin and pointing along +x, the
    trigger held for 1 s: the age, place, speed and size of the FIRST piece at 50, 100, 200, 400, 800
    ms and at its end, to 4 decimals, and the number of pieces in flight at 0.5 s, 1 s and 1.5 s.
    First in the open, then with a wall square across the way at x = 200, then with a wall at
    x = 200 leaning 45 degrees.
22. (measured) The same open case at frames of 50 ms: the same table.
23. (measured) A still body, 32 wide and 56 tall, its middle straight ahead at 64, 200, 400 and at the
    furthest distance still harmed: the harm in one second of held trigger for the campaign and for
    a match, and when the first harm falls.
24. Which behaviours above do the reference's own tests hold (name each in words, with the numbers it
    asserts)? These must still pass when its game moves over.
25. Is there anything in it you would call a fault or a limit (a dependence on the frame's length, a
    leak through a corner), so that ours need not repeat it, and would its tests notice if we did not?
