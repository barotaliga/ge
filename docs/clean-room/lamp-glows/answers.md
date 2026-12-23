# lamp-glows: answers

Units are map units. "Ahead" is the distance along the way the eye looks; "off" is the straight-line
distance. The strength runs from 0 (nothing) to 1 (full).

## 1
A lamp hands in four things: a number that tells it from the others, a place, a colour and a size. (read)
The colour is three channels of one byte each, 0 to 255. White is the default, and a level that gives
black or no colour gets white. (read)
The size is a plain factor, default 1. It reaches the client in steps of 1/255. The levels' own data
uses 0.1 to 10 in the campaign and 0.05 to 5 in a match, mostly 1. (measured)
There is no strength of its own, no direction, no group and no light level: only the fade below and
the colour make one glow weaker than another. (read)
A glow is recognised from frame to frame by the number of the level's entity it belongs to. Its fade is
kept under that number. Its place is read anew each frame, so a lamp may move. (read)

## 2
A lamp's glow is the same from every side. Only the way the EYE looks matters (answer 9). (read)
One relative does depend on its direction, a searchlight's glare, laid by the same size law and fade
with its own picture, in white. Its size falls in a straight line with the angle between the beam and
the way from the light to the eye, from full at 0 degrees to nothing at 35 degrees. It is multiplied by
512 / off when the eye is nearer than 512, and by 1 when it is further. So the direction changes the
SIZE, never the strength. Past 35 degrees its size is 0 and it counts as hidden, so it fades out over the
usual time, drawn meanwhile with only the part of the side that shrinks with distance (answer 3). (read)

## 3
The picture is square, and its size is a share of the screen's WIDTH: share = size / 8 + 16 / ahead.
That is the full side; the half side is size / 16 + 8 / ahead. (read)
So one part depends on the lamp's size and is the same near and far, and one part shrinks with the
distance and is the same for every lamp. There is no greatest and no least beyond what the law gives:
far away it tends to size / 8 of the screen's width, and close by it may cover more than the screen.
(derived)
The distance in the law is the one ahead, not the straight-line one. (read)
Field of view: the share of the screen does not change with it, so a scope that narrows the view does
not enlarge the glow. In the world, at the lamp's own distance, its side is therefore
2 × tan(half the horizontal view) × (size × ahead / 8 + 16). (derived)
The width that counts is the view's horizontal one, and the height is the same length, so the picture is
square whatever the screen's shape. (read)
Nothing is drawn when the lamp is 1 unit or less ahead of the eye. (read)

## 4
Neither strength nor colour depends on the distance, a fog or the map's light. The picture is not
fogged. (read)
There is a reach: 1536 straight-line by default. Beyond it the lamp counts as hidden, so it fades out
over the usual time rather than ending at once, and it does not thin out before. (read)
The reach is the same in a campaign and a match. (read)

## 5
It is added: what is drawn is the picture × the lamp's colour × the picture's own opacity × the fade,
summed onto the frame. (read)
The game's picture is a round soft spot with a small bright heart: brightness of its colour, as a share
of full, about 1 in the middle, 0.33 at an eighth of the way to the edge, 0.20 at a quarter, 0.09 at a
half, 0.02 at three quarters and 0 from about 0.94 on. It is near grey with a slight blue. (measured)
Its opacity is the same all over, 57 of 255, so at full strength a white lamp adds about 0.22 of full
white in its middle. (measured)
The fade reaches the picture as a byte: the strength × 255, cut down to a whole number. (read)
It is drawn over everything in the level, near or far, wholly: a wall's edge never cuts through it. It
is all there or, by the fade, on its way out. (read)
The glows come last of the level's things, after smoke, beams and signs. (read)
In a match with the data as it was shipped the picture cannot be read, and then no glow is drawn at
all, rather than a stand-in. (read)

## 6
It is moved toward the eye, along the line from the eye to the lamp, to a depth of 5 units ahead, and
its size is the one that covers the same share of the screen there. (read)
It lies flat to the screen: its sides follow the eye's own left and up, the roll included, and its four
corners have the same depth. It does not turn to face the eye when it stands at the screen's side. (read)
The move only serves to keep it in front; with no depth test the same picture results at any depth.
(derived)

## 7
One straight line of no thickness, from the eye to the lamp's own place, once a frame. One point: there
is no partial sight. (read)
Stopped by: the level's solid walls, and every moving or breakable part of the level that is a brush and
is there this frame, doors included, where it stands and as it is turned now; also when such a part is
drawn as a model instead of its brushes. (read)
Not stopped by: water and other liquids, walls that only bodies meet, models without a solid of their
own, the held weapon, the viewer's own body. Glass stops it only if the level made it solid. (read)
Bodies stop it by the separate test of answer 8, which a searchlight's glare and a treasure's glow
leave out. (read)
A lamp whose place lies inside a solid wall is never seen. (derived)

## 8
An upright box, never turned, round the body's shown place, taken from the box the server tells for a
client's own movement: half its width (the same both ways), how far down, how far up, each a whole
number up to 255, the upper end up to 223. For a player: 18 to each side, 24 down, 48 up. (read)
Counts: every solid upright thing the client was told of, so players, characters and solid props.
Does not count: the viewer, items lying about, brush parts (answer 7 has them), things flagged as not
drawn, and the dead, who are no longer solid. (read)
Crouching does not lower it: the server tells the standing height. (read)
Dying takes it away at once, the glow then fading in. (derived)
The same line is held against each box; touching counts, and so does an eye or a lamp inside the box.
A body beyond the lamp does not hide it. (read)

## 9
A lamp is looked for only within 53.1 degrees of the way the eye looks (cosine above 0.6), whatever the
field of view, and within the reach. Outside, no line is drawn, the lamp counts as hidden, and its fade
runs out as if a wall had come between. (read)
So a lamp that comes back into the picture from outside that cone fades in over the usual time. One
just off the screen but inside the cone is weighed as usual and is full when it enters. (derived)
A part of the level that cannot be seen: the server does not tell of the lamp, so it is not in the
frame's list. Then nothing is drawn and its fade stands still (answer 11). (read)

## 10
200 ms each way, straight in time, alike in and out. (read)
It is worked out from the moment of the last change, on the game's clock in ms, so the frame's length
does not matter except that a change is noticed on the first frame after it. A paused game holds it.
(read)
On the frame a change is noticed the strength is still the old end of the ramp: 1 when it was just
lost, 0 when it was just found. (read)
A change in the middle of a fade starts the other ramp from ITS beginning, not from the strength
reached: a glow half way in that is lost jumps to full and then fades. (derived)

## 11
First time ever: a lamp in sight is at full strength at once, one hidden is at 0. (read)
After a level load nothing is remembered, so every lamp is a first time. A clock that goes back counts
as a first time also. (read)
In the first 200 ms of the game's clock a first sight is only clock / 200 strong. (derived)
After the viewer is moved at once: no special case. A lamp never told of before is full at once; one
already known and hidden until now fades in; one known and now hidden fades out over its 200 ms at its
new place on the screen, if it is ahead of the eye. (derived)
Not in the list for a while: its last state, seen or hidden, and the time of it are kept without end.
If it was seen when it left the list and is seen when it returns, it is full at once; if it was
hidden, it fades in. (derived)

## 12
At once both ways. A lamp switched off is no longer told of, so its glow is gone on that frame without
a fade. Switched on, it follows answer 11: full at once if new or last seen. A level may start a lamp
switched off. (read)

## 13
32 are weighed a frame, and so at most 32 of the lamps' are drawn. Searchlights' glares and treasures'
glows (8 of these at most) come on top. (read)
What counts toward the 32 is every lamp inside the cone and the reach, whether hidden or not; those
outside cost nothing. (read)
Chosen in the order the server tells them, by rising entity number: not the nearest. (read)
Once 32 are reached, every later lamp is left alone for the frame: not drawn, even in the middle of a
fade, and its fade record untouched, so it vanishes and returns with no fade. (derived)
The levels' own data has up to 328 lamps in one level, though far fewer are told of at once. (measured)

## 14
(seen) "cg_coronas": 0 none, 1 those within the reach (the default), 2 from any distance (in fact
1,000,000 units). A value past 2 is taken as 2. (read)
(seen) "cg_coronafardist": the reach in map units, 0 to 65536, default 1536. Kept between runs. (read)
Neither differs between a campaign and a match. Neither changes the glare or the treasures' glow, which
keep the 1536. Turned off, the glows go at once. (read)

## 15
All the same in a campaign and a match. (read)
- A lamp's size: factor, 1. Its colour: 3 bytes, white.
- The reach: 1536 units.
- The cone: cosine 0.6 (53.1 degrees off the way the eye looks).
- The steady part of the side: 1/8 of the screen's width per size of 1.
- The part that shrinks: 16 units / ahead, of the screen's width.
- The fade: 200 ms in, 200 ms out.
- The most weighed: 32.
- The depth it is laid at: 5 units. The least distance ahead: more than 1 unit.
- The picture and its opacity: 57 of 255.
- A body's box: 18 to each side, 24 down, 48 up for a player.
- The searchlight's glare: 35 degrees, 512 units.
- A treasure's glow: size 2, colour 255, 217, 128, shown while the eye rests on it. That is within 255
  units and within a cosine of 0.94 close by, rising in a straight line to 0.997 at 255 units.

## 16
In view: with an eye at the origin looking along the first axis and a reach of 1536, a lamp 500 ahead
and 100 aside is in view; 500 behind, or 100 ahead and 500 aside, or 2000 ahead is not; 2000 ahead is
with a reach of 2500. (read)
A body: a box from 100 to 136 ahead, 18 to each side, 24 down and 48 up hides a lamp 500 ahead, from
either end of the line; not one 500 ahead and 300 up, nor one 90 ahead, nor one 500 aside. (read)
The fade: 1 when first seen at 1000 ms; lost at 1050, still 1 then, 0.5 at 1150 (within a millionth)
and 0 at 1300; found at 1400, 0 then, 0.5 at 1500; one first looked for while hidden is 0. (read)
The size, for a view of 90 degrees and a size of 1: at 64 ahead the picture is wider than at 1024; at
1024 its side is more than an eighth and less than a seventh of the screen's width; the four corners
have the same depth; 64 behind gives no picture. (read)
What is told: colour 255, 128, 64 and size 2 arrive as they were sent; a solid upright thing gives one
box (18 to each side, 24 down, 48 up), a brush, a thing that is not solid and the viewer give none.
(read)
The level: the default colour is white; a lamp comes and goes when it is used, and one may start
switched off. (read)
The settings: defaults 1 and 1536; 7 is taken as 2. (read)
Not held by any test: the limit of 32, the order, the turn in the middle of a fade, a lamp that leaves
the list, and the drawn picture. (read)

## 17
Size 1, straight ahead, horizontal view of 90 degrees, first the side as a share of the screen's width,
then the side in the world at the lamp's distance. For another view multiply the world's side by
tan(half the view). (derived)
- 64: 0.3750, 48 units.
- 128: 0.2500, 64 units.
- 256: 0.1875, 96 units.
- 512: 0.15625, 160 units.
- 1024: 0.140625, 288 units.
- 2048: 0.1328125, 544 units, but not shown at the default reach.
The strength is 1 at each up to 1536, and 0 at 2048 unless the reach is raised. (derived)
Hidden, counted from the frame that noticed it: 1, 0.75, 0.5, 0.25, 0 at 0, 50, 100, 150, 200 ms; as
the byte drawn 255, 191, 127, 63, 0. (derived)
Seen again, counted alike: 0, 0.25, 0.5, 0.75, 1; as the byte 0, 63, 127, 191, 255. (derived)
The same for frames of 10 ms and of 50 ms. Only the noticing differs: up to one frame late. (derived)

## 18
Faults or limits ours need not repeat, and whether a test there would notice. (derived)
- The jump when sight changes in the middle of a fade. A fade that goes on from the strength reached
  gives the same numbers in every tested case, so no test would notice.
- The choice by entity number, and the vanishing without a fade past 32. No test would notice.
- A lamp switched off goes without a fade, as does one whose area is no longer told of. No test covers
  the client's side of it. Fading it out would be a visible change to that game, so it should be a
  choice of the game's.
- Crouching does not lower the box, and the box is as wide as the body's movement needs, wider than
  what is drawn. No test for crouching.
- The fixed cone: with a very wide view (over about 106 degrees across) lamps near the screen's side
  have no glow. The test asserts one lamp 79 degrees off is not in view, which a cone taken from the
  view of 90 degrees would hold too.
- The record of a lamp is never dropped until the level ends. Harmless in size.
- One point decides, so a glow may flicker behind thin bars; the fade softens this.

## 19
Asked by message: can the steps of row M77fk give the look of today? The lamps', yes: the numbers of
step 1 are right, and so is the sudden list. (derived) Three things in step 4 are not covered.
- A treasure is weighed every frame it is told of, and counts as seen only while the eye rests on it
  (answer 15). When the eye turns away it fades over 200 ms at its place. (read) With the sudden
  list, taking it off ends it at once, and leaving it on shows it whenever the line is free. (derived)
- For a treasure the line and the eye's rest go to the place it stands at, but the glow hangs in the
  middle of its model, a different place. (read)
- A searchlight's glare has a picture of its own, a treasure has the lamps' picture. (read) One set is
  drawn with one picture, so the two need a set each. (derived)
The first two are met if a lamp handed in can carry the game's own word that it is hidden this frame:
still on the list, no line drawn, fading as any hidden one. The game then asks its own line. (derived)
