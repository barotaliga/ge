# thrown-fire-and-bolts: questions

`engine/particles` (MPL-2.0) gets the look of two weapons any game can use: a stream of thrown fire,
and lightning that looks for something to strike (row M77cx). A game hands in its own numbers and
draws the pieces that come out. The reference is the part of this tree the row names, which is
under another licence, so only facts cross. The reference's own game must later draw both through
the shared part with its look unchanged, so the facts must be complete enough for the same places,
sizes, colours and strengths to come out.

What is settled: the FLIGHT of the fire (feeding, slowing, growing, turning at walls, ending, whom
it burns) is done, see docs/clean-room/shooter-flame-stream/answers.md; please do not repeat it.
Question 9 there gives when two neighbours are joined. Below, "piece" is one travelling part of the
stream and "picture" is one flat image drawn. Give every number with its unit, and say which differ
between a campaign, a match, an idling flame, a fire trap and a creature's breath.

## Fire: from pieces to pictures

1. For one piece, which pictures are drawn at once (kinds, how many of each), and at which ages or
   sizes does each kind begin and end? Say in words what each looks like (from the game's data).
2. The picture's size on the screen or in the world from the piece's size: the law, its least and
   greatest, and whether it is stretched along the way it flies.
3. Which frame of an animation shows, from what (age share, clock)? How many frames are there?
4. How are colour and opacity worked out from age, size, distance and the number of neighbours?
   Is a picture added over the frame or blended? What happens to them near the end of life?
5. How is a picture turned: to the eye, by the piece's roll, does the roll change with time? In what
   order are the pieces drawn, and are they cut or softened where they meet a wall?
6. The start of the jet at the nozzle: what is drawn there and how does it differ (a blue part, a
   thin cone), over what length, and what does the holder see differently from others?
7. Joining, beyond question 9 of the earlier answers: does it depend on the eye's distance or the
   look's settings; is it done before or after the frame's moving; are pictures dropped or thinned
   for any other reason (too near the eye, too many, too small, off the screen)? With what limits?
8. Is the picture near the eye faded or left out, for the holder's own stream and for others'?
9. The light the stream throws on the world: how many lights, where, how far, which colour, how
   they flicker. Marks, smoke, sparks or drips it leaves: which, how often, for how long.
10. Which settings a player sees change the fire (name, values, default)?

## Lightning

11. What starts a bolt and what does it hand in (place, direction, reach, kind, holder)? How many
    bolts leave at once, and how do they differ?
12. How does it look for something to strike: how many tries, in which spread and order, out to what
    distance; what counts as found (a wall, a living body, which bodies first); where on a body does
    it end? What does one that finds nothing look like?
13. How long does a bolt hold to what it found? When does it let go or look again (time, distance,
    angle, a blocked line), and does the end follow a body that moves?
14. The bolt's shape between its ends: how many bends, by which law are they placed, how far to the
    side, and how does it leave the nozzle (straight along the gun first)? What random part is there,
    how often is it drawn anew, and which part of the shape stays the same from frame to frame?
15. Forks: how many, from where on the bolt, how long, how wide, and where do they end? Do they
    fork again?
16. Widths, colours, brightness along the bolt and over its life; how the picture runs along it (its
    length in the world, does it scroll); how many layers are laid over each other.
17. Where it lands: what is drawn on a wall and on a body (glow, spark, mark, a crawl over the body),
    how large, how often, how long.
18. The lights it throws, as in question 9, and the settings a player sees, as in question 10.
19. Do server and client agree on what is struck, or is the picture its own?

## Numbers and proof

20. List every number a game hands in or could hand in for each half, with its unit and value.
21. Which behaviours above do the reference's own tests hold (in words, with the numbers asserted)?
22. (measured) Fire, campaign numbers, 10 ms frames, nozzle at the origin along +x, held for 1 s, eye
    at the nozzle and then 400 units to the side: for each kind of picture, how many are drawn at 1 s;
    and for a piece of age share 0.1, 0.25, 0.5, 0.75 and 0.95: each picture's size, opacity, colour
    and frame.
23. (measured) Lightning: an empty room 512 wide, nozzle in the middle along +x: how many bolts find
    a wall and how far off; then a body at 200 straight ahead, and one at 200 and 30 degrees to the
    side: how many of the bolts end on it. For one bolt of 200 units: its number of bends, its
    largest distance off the straight line over ten redraws, its widths.
24. Is there anything you would call a fault or a limit in either, which ours need not repeat, and
    would its tests notice?
