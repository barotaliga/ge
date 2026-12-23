# lamp-glows: questions

`engine/render` (MPL-2.0) gets the glow a lamp makes in the eye: a soft picture laid over the frame
for each lamp in view, which fades in and out as walls or bodies come between it and the eye (row
M77cw). A game hands in its own numbers. The reference is the part of this tree the row names (its
client's lamp glows and what hides them), which is under another licence, so only facts cross. The
reference's own game must later draw its glows through the shared part with its look unchanged, so
the facts have to be complete enough for the same sizes and strengths to come out.

What the row and our own code already settle: the glow is sized by distance, it fades in and out,
walls and a body's box hide it, and there is a limit on how many are weighed a frame. Our sprite
pass can already draw a picture turned to the eye, added over the frame. Which entity of a level
makes a lamp, and how a level names one, stays with the game and is not asked for.

Please give every number with its unit, and say which differ between a campaign and a match.

## What a lamp hands in

1. What describes one glow (place, colour, size, strength, a direction, a group or switch), with the
   range and the default of each? How is one recognised from one frame to the next?
2. Does a glow depend on the direction it is seen from (a lamp that shines one way)? If so, how does
   its strength change with the angle, and is there an edge past which it is gone?

## How big and how strong

3. The law of the picture's size with the distance: which formula of distance, size and any other
   number, with its least and greatest; is it the size in the world or on the screen? How does the
   field of view (a scope) change it?
4. Does the strength or the colour depend on the distance, a fog, the map's light or the look's
   settings? Is there a distance at which a glow is gone, and does it end at once or thin out?
5. How is the picture laid over the frame (added, blended), what does it look like in words (a disc,
   a soft falloff), and is it drawn over things nearer than the lamp, wholly or partly, as when a
   wall's edge cuts through it?
6. Is the picture drawn at the lamp's own place, or moved toward the eye? How is it turned?

## What hides it

7. How is it decided that a lamp is seen: which test, from where to where, how many points, and what
   stops it (world, doors, glass, water, bodies, the viewer's own body, the held weapon)?
8. A body in the way: which shape stands for it (its size, and does it follow crouching and dying),
   which bodies count, and how is the line held against it?
9. A lamp off the screen, behind the eye or in a part of the level that cannot be seen: is it
   weighed at all, and what does its strength do meanwhile?

## Fading

10. From full to none and from none to full: how long, and by which law (straight in time, a share a
    second)? Does it depend on the frame's length? Are in and out alike?
11. What happens the first time a lamp is ever seen, after a level load, after the viewer is moved
    at once to another place, and after a lamp was off the screen for some time?
12. A lamp switched off or on by the level: does it fade or change at once?

## The limit

13. How many are weighed a frame, how many can be drawn, and what is chosen when there are more
    (nearest first, in turn, the level's order)? What does a lamp that is not weighed this frame
    show?

## Settings and proof

14. Which settings a player sees change it (name, values, default)?
15. List every number a game hands in or could hand in, with its unit and value.
16. Which behaviours above do the reference's own tests hold (in words, with the numbers asserted)?
17. (measured or derived) For one lamp of the default size and strength, straight ahead, in the
    open: its width in the world at 64, 128, 256, 512, 1024 and 2048 units, and its strength there;
    and its strength at each 50 ms after it is hidden and after it is seen again, for frames of 10
    ms and of 50 ms.
18. Is there anything you would call a fault or a limit in it, which ours need not repeat, and would
    its tests notice?
