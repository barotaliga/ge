# thinning-shades-ripples: questions

`engine/detail` (MPL-2.0) gets three small things any game can use (row M77cy): broken pieces that
thin out instead of vanishing, a soft shade on the ground under what moves, and the rings a wader
leaves on the water. A game hands in its own numbers and draws what comes out. The reference is the
part of this tree the row names (its client's fading of debris and body parts, its shades under
bodies, its wader's ripple), which is under another licence, so only facts cross. The reference's
own game must later draw all three through the shared part with its look unchanged, so the facts
must be complete enough for the same places, sizes and strengths to come out.

What our own code already settles: how thrown pieces fly, bounce, rest and are let go; how a square
mark is clipped to the triangles under it; how a level is asked for the nearest surface along a
line. Which pieces a break throws and how fast is not asked for. The stencil shadows a setting
turns on are another row's and not asked for either.

Give every number with its unit, and say which differ between a campaign and a match.

## Pieces that thin out

1. Which things thin out (kinds of debris, body parts, whole bodies, anything else), and which end
   at once? For each: when does the thinning begin, counted from what (thrown, at rest, the end of
   its life), how long does it take, and by which law of time does it go from whole to nothing?
2. What does a viewer see while it thins: is it blended by opacity, darkened, eaten away by holes,
   shrunk, sunk into the floor? Does its light change? Is it still hidden by what is nearer, and
   does it hide what is behind it and its own far side?
3. A material is made from the picture the piece already wears. Which properties of the original
   material does the made one keep and which does it drop (its picture, its light from the map, a
   second layer, holes in the picture, both sides drawn, fog, an animated or moving picture)? In
   which cases can none be made, and what is shown then?
4. When is it made (at load, at the first need), how many can there be, and is one shared by all
   pieces that wear the same picture? What happens for a piece worn in several pictures?
5. Does a thinning piece's shade, glow, smoke or fire thin with it?
6. Does the opacity depend on anything but time (distance, a setting, how many pieces there are)?

## The shade under a body

7. Which things have a shade (living, dying, dead, parts, items, movers, the viewer's own), and
   which never? Does a body have one or several (under its trunk, under each foot), and when which?
8. How is the ground found: from where, in which direction, how far, by a line or by a box, and
   what counts as ground (floors only, slopes to which angle, stairs, moving floors, water, glass)?
9. How dark is it as a function of height over the ground, and of distance from the eye? Give both
   laws, their ends, and how they are combined; where is it gone, and does it end at once?
10. How large is it, does its size change with height, crouching or lying, and is it round or
    turned with the body? Is each foot's own size and turn different?
11. How is it laid on uneven ground: to which depth over and under the ground point, on which faces
    (by their angle), and how is its picture stretched on a face that leans? On stairs, does it
    reach both the step under the body and the one below?
12. How is it laid over the ground (multiplied, blended), in which colour, with what picture in
    words? Does the ground's own light matter? What stops two overlapping ones, or its face
    fighting with the ground's in depth?
13. Are there limits on how many are drawn or how many surfaces one may touch? What happens past
    them?

## The wader's ripple

14. Who has one: at which depths of the body in the water does it begin and end, in which liquids,
    moving or standing still? Is there one for the dead, for things thrown in, for the viewer?
15. Where does it lie (at which height, over which point), how large is it, does it grow, turn or
    pulse, and with what clock? How strong is it and what changes that?
16. How is the water's surface found, and what happens under a ceiling, at a bank, or where the
    surface is not flat?
17. How is it laid over the water (added, blended), with what picture in words?
18. Does one stay behind when the body moves on ("leaves rings"), or does it follow the body?

## Settings and proof

19. Which settings a player sees change any of the three (name, values, default)?
20. List every number a game hands in or could hand in for each of the three, with unit and value.
21. Which behaviours above do the reference's own tests hold (in words, with the numbers asserted)?
22. (measured or derived) A piece: its opacity at 0, 10, 25, 50, 75, 90 and 100 percent of its
    thinning. A shade: its strength at heights 0, 8, 16, 32, 64, 96, 128 and 192 units over flat
    ground, near the eye; and at height 0 at 128, 256, 512, 1024 and 2048 units from the eye. A
    ripple: its size and strength for water 4, 12, 24, 36, 48 and 60 units deep.
23. Is there anything you would call a fault or a limit in any of the three, which ours need not
    repeat, and would its tests notice?
