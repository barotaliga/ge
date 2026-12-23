# thinning-shades-ripples: answers

Round 1 (questions 1 to 23). Units are world units (u), milliseconds or seconds. A standing body's
own point is its ORIGIN, 24 u over the floor it stands on. "Left" is how much of a piece is left,
from 1 (whole) to 0. "Strength" of a shade is 0 to 1, before its picture is applied. Where nothing
is said, a campaign and a match are alike.

Read this first (read):
- The ripple is worked out in every frame but cannot be seen in the reference as it is now: its
  corners are given an opacity of 0, and its material takes its opacity from them. Question 23.
- One player's setting turns shades and ripples off together. Question 19.

## 1

A piece has a time at which it goes and a length of thinning. It thins during the last stretch before
it goes, so the thinning is counted back from the end of its life, never from landing. (read)
- The law: left is the time that remains over the length of the thinning, held to 0 to 1. A straight
  line. (read)
- Lives and thinning, counted from the throw (all read; a range is an even chance over it):

| What | Life | Thins during the last |
| --- | --- | --- |
| Part of a body, flesh, bone, or a hat | 15 to 25 s | 1 s |
| Part of the largest boss | 999 s | 1 s |
| Bit of a bone that broke as it landed | the parent's end, later by the parent's age then | 5 s |
| Wood debris, three larger sizes | 5 to 10 s | 4 s |
| Wood debris, three smaller sizes | 2 to 7 s | 4 s |
| Rock debris, three larger sizes | 5 to 10 s | 4 s |
| Rock debris, three smaller sizes | 3 to 8 s | 4 s |
| Metal, brick and cloth debris | 5 to 10 s | 4 s |
| Brick or rock of a ceiling that falls on people | 7 to 12 s | 4 s |
| Glass debris of a breakable of the map | 5 to 10 s | does not thin, ends at once |
| Shards of furniture, glass ones too | 5 to 10 s | 1 s |
| Spent cartridge case, campaign | 1.25 to 1.56 s | 1 s |
| Spent cartridge case, match | 2.5 to 3.1 s | 1 s |
| Spent rocket tube, campaign | 10 to 11.25 s | 5 s |
| Spent rocket tube, match | 20 to 22.5 s | 5 s |

- A small bit with a life under 4 s is therefore already part gone when it is thrown: one that lives
  2 s starts at half. (derived)
- Also at once: a bone that breaks (its bits take its place), the oldest pieces when there are more
  than 384, and a flash that lives for one picture. (read)
- Whole bodies never thin. One kind of dead creature sinks through the floor instead, 64 u over 12 s,
  and stays fully solid. (read)

## 2

Two layers at the piece's true size and place. It does not shrink, sink, or get holes. (read)
- First, what is behind the piece is multiplied by one minus left. (read)
- Second, the piece's own lit picture is added, multiplied by left squared. (read)
- So the result is: behind times (1 - left), plus own times left squared. It darkens as it thins: half
  way, half of what is behind plus a quarter of its own light. This is deliberate. (derived)
- With left at 1 the result is exactly the solid piece, so there is no step at the start for a piece
  whose material was a plain lit picture. (derived)
- The two shares travel as whole numbers from 0 to 255, rounded to nearest. (read)
- Light: worked out at the piece's own point as for the solid piece, from the map's light and the
  moving lights. (read)
- Depth: it is hidden by what is nearer. It writes no depth, so it hides nothing drawn after it. Its
  faces that look away from the eye are left out, so its far side does not show, but two near faces
  of a hollow shape can both show, one over the other. (derived)
- It is drawn in the order of see-through things, after everything solid. (read)

## 3

Kept: one picture, and the light of the place (a diffuse light at each vertex). (read)
Dropped: all else of the material's text. (read) That is: a second layer, light from the map's own
light picture, glow stages, holes by opacity, moving or turning pictures, both sides drawn, bends of
the shape. An animated picture gives its first frame, held still. (derived)
- Which picture: the first stage, in written order, whose first layer is a picture from a file. The
  map's light picture and built-in plain pictures are passed over. (read)
- A material with no text at all: the picture that has its name. (read)
- Fog: laid on the added layer only, never on the layer that multiplies what is behind. (read)
- None can be made when the text shows no picture from a file. Then: (read)
  - a surface of the piece's own model is not drawn at all while it thins, so it vanishes when the
    thinning begins; (derived)
  - debris that wears a map picture falls back to the thinning look of its own model's picture. (derived)

## 4

All at load, none during play. (read)
- For every surface, at every level of detail, of: the parts each body on the level comes apart into,
  its hat, all debris and shards, the cases and tubes, and the first face of every breakable of the
  map. (read)
- One is made for each picture and shared by all that wear it, whatever material they had. There is
  no limit of their number other than the scene's own for materials. (read)
- A piece worn in several pictures has one for each surface, all driven by the same left. (read)
- Debris told to wear a map picture wears that one on all its surfaces, thinning or not. (read)

## 5

- A piece has no soft shade under it at any time. (read)
- Flames on a burning part are drawn as two more passes over the piece. Their strength follows the
  burning's own clock (a straight line down) and not the thinning. A part's burning is timed to end
  1 s after the part goes, so the flames are weak but still there at the end. (read)
- A spent tube's smoke puffs start at an opacity of 63 out of 255 and fall in a straight line over the tube's
  whole life, not over its thinning. Puffs already out live their own second. (read)
- A blood trail stops at the first landing and has its own life. (read)

## 6

No. Only time. Distance, settings and the number of pieces do not enter. (read) Settings change only
how long a case lies (question 19). (read)

## 7

- Every figure of a character or player that is alive, its own viewer included. (read)
- Never: the dead, parts, debris, items, missiles, doors and lifts, furniture. (read) A body that is
  dying loses it at once, in the frame in which it counts as dead. (read)
- Campaign only: a body that nothing bumps into has none, except the viewer's own. (read)
- Campaign only: none when the body's middle is more than 26 u below its origin, that is, when it has
  sunk about half into the ground. (read)
- Near the eye a body has up to three: one under each foot and one under its middle. Far off it has
  one ROUND one. In between it has both sets. (read) The near ones that have no foot or middle to follow
  in the model are left out. (read)
- In a match, a body that looks through a glass has no round one. Its near ones still give way with
  distance, so it has none from 512 u. (read)
- In a campaign, when the VIEWER looks through a glass or a scope, a body's shades depend on the angle
  between the view and the body. With c its cosine: under 0.96 none; from 0.96 to 0.98 the round one
  is multiplied by (c - 0.94) / 0.03, so by 0.67 to 1.33; above, by 1. The near ones are whole as
  soon as c reaches 0.96. (read)

## 8

- A line with no width, from the body's origin straight down, 64 u long. One line for a body, not one
  for each foot. (read)
- It stops at solid matter and at matter that only bodies bump into. Glass that is solid counts. Water
  does not. Any slope counts, there is no angle limit. (read)
- Only the level's fixed part is asked: doors, lifts and other moving floors are not ground. A body on
  a lift gets the shade of the floor under the lift, or none beyond 64 u. (derived)
- Nothing within 64 u: no shade. (read)
- The line starts inside solid matter: in a match none; in a campaign one is made as if the ground
  were at the start, facing up. (read)
- The ground's point and its facing are used by all of the body's shades. (read)

## 9

By height, near ones (read). H is the part's own height over a level 1 u above the ground point, not
below 0. The raw value is 1 - (H - 6) / F, then held to a highest value.

| Part | F | Highest, campaign | Highest, match |
| --- | --- | --- | --- |
| Foot | 4 u | 0.5 | 1 |
| Middle | 96 u | 0.4 | 0.8 |

- The highest value is a cap and not a factor. So in a campaign a foot keeps 0.5 until H is 8 and then
  falls to 0 at 10; a middle keeps 0.4 until H is 63.6 and is gone at 102. In a match a foot falls from
  6 to 10, a middle from 25.2 to 102. (derived)
By height, the round one (read): one minus the ORIGIN's height over the ground divided by 64. Standing
on flat ground this is 0.625, not 1. It is gone when the feet are 40 u up. (derived)
It is the same in a campaign and a match. (read)
By distance D from the eye to the body's origin, in a straight line, through a share R (read):
- up to 250 u, R is 0;
- from 250 to 512 u, R is (D - 250) / 262;
- from 512 to 1024 u, R is 1 - (D - 512) / 512;
- beyond 1024 u nothing.
Combined by multiplying (read): the round one is its height value times R. The near ones are their
height value times (1 - R), and exist only under 512 u. Every end is gradual in this law. (derived)

## 10

| Shade | Half its side, campaign | Half its side, match |
| --- | --- | --- |
| Foot | 10 u times G | 10 u |
| Middle | 18 u times G | 18 u |
| Round | 18 u times G | 16 u |

(read) G is the body's width against a common body's: half its width over 18 u. It is 1 for the
viewer's own body and always 1 in a match. (read)
- Size does not change with height, crouching or lying. (read)
- Near ones turn with their own part: each foot's own way ahead, and the middle's own, seen from above,
  as an angle about the ground's facing. The round one is not turned. (read)
- Near ones lie straight under their part. In a campaign they are moved 4 u along the part's own way
  ahead; this step is in space, so a foot that points down is also counted lower. (read)

## 11

A shade is cut out of the map's surfaces anew in every frame. It is one square for each PLANE it
reaches, laid flat and undistorted on that plane, so it is not stretched on a leaning face. (read)
- Its point is at the part's place seen from above, 1 u over the ground point's height, even on a
  slope. (read)
- A flat plane takes it when the point is within half the shade's side of that plane, measured along
  the plane's facing. (read)
- It does not take it when the plane looks away from the ground's facing by more than 120 degrees, or
  when the point is more than 0.5 u behind a plane that faces at all the same way (cosine 0.01 or
  more). (read)
- The square's middle on the plane: from the point along the ground's facing by the distance to the
  plane, then straight onto the plane. (read)
- On the plane it takes only faces within 1 u of it and within a cosine of 0.99 of its facing. (read)
- Curved surfaces: the square lies as on the ground, half its side deep both over and under the point,
  on parts with a facing cosine above 0.1. (read)
- Stairs: the step below takes it if it is less than half the side minus 1 u lower: a foot's reaches 9 u
  down, a middle's 17 u. A step above the ground point does not take it, since the point is behind
  it. (derived)
- Walls: an upright wall within half the side takes a square too, at full strength, half of it above
  the floor. (derived)
- Left out: surfaces the map marks as taking no marks or no impacts, skies, and all moving parts. (read)

## 12

- What is there is multiplied by one minus (picture times strength). No colour of its own, only grey
  darkening. The ground's light does not enter: a shade in the dark takes the same share. (read)
- Strength is cut down to a whole number from 0 to 255. (read)
- No fog is laid on it. (read)
- Two pictures. Both are 32 by 32, grey, soft blots that are black (no effect) at the edge. The middle
  one is also the round one's. (measured) Values over 255, from the edge to the middle in six even
  steps: (measured)
  - foot, across: 0, 0.01, 0.09, 0.28, 0.41, 0.44; it is longer than wide, along: 0.02, 0.16, 0.27,
    0.39, 0.43, 0.44;
  - middle, both ways: 0.01, 0.18, 0.31, 0.49, 0.62, 0.62.
- So the most that a shade takes from the ground: foot 22 percent in a campaign and 44 in a match,
  middle 25 and 49, round 39 at 512 u in both. (derived)
- Overlapping ones multiply, so the overlap is darker. Nothing prevents it, and a body's own three
  overlap each other. (read)
- Against the ground's own face it is drawn with a depth offset towards the eye and writes no
  depth. (read)
- It is drawn after bodies and marks, before all that shines or smokes. (read)

## 13

- 4096 cut points in a frame for all shades together. A shade that would pass this is left out, with
  the rest of that body's shades and its ripple. Later bodies are still tried. (read)
- No limit on the number of bodies. Order is that of the frame's list, not of nearness. (read)
- One shade looks at 256 of the map's cells and 4096 surfaces at most, and each plane's cut gives 128
  polygons and 384 points at most. What is past these is not drawn. (read)

## 14

- One whose feet are in a liquid and whose head is not. Two points are asked: 24 u below the origin
  (the soles of one who stands) and 32 u above it. (read)
- So for a standing body: water deeper than 0 and less than 56 u. A crouching body is asked at the same
  two points. (derived)
- Liquids: water, slime and lava, all alike. (read)
- Moving or still makes no difference. (read)
- Every figure drawn is asked, the dead and the viewer's own too, and also those with no shade because of
  their distance or width. (read) A thrown or fallen thing has none of this kind. (read)

## 15

- Flat, level, its middle where the upright line through the origin meets the surface. (read)
- A square with half its side 32 u, so 64 by 64 u, never turned, never grown. (read)
- The picture in it swells about its middle, on the level's clock, so all ripples swell together
  whenever they began. (read) Its drawn size against the square: (read)
  - campaign: 1 plus 0.2 times a sine, one round in 5 s, so 51 to 77 u wide (what passes 64 u is cut
    off),
  - match: 0.9 plus 0.03 times a sine, one round in 2 s, so 56 to 60 u wide.
- Its brightness moves too: (read)
  - campaign: 0.3 plus 0.3 times the same sine, so from black to 0.6, brightest when largest;
  - match: 0.7 plus 0.07 times a sine that runs a quarter round ahead, so 0.63 to 0.77.
- Its opacity is the picture's times that of the corners. Depth, speed and distance do not change
  it. The corners' opacity is 0 in the reference now and was surely meant to be 1 (question 23). (read)

## 16

- A line with no width from the head point down to the feet point, which stops at the first liquid. Only
  liquids stop it. (read)
- Only the level's fixed part is asked. (read)
- A ceiling, or anything solid between, is not looked for. (read)
- At a bank the square is not cut: it goes on over land or into it, and only depth hides it. (derived)
- The surface is taken as level at that height, whatever its slope or its waves. (read)
- If the line starts inside the liquid there is none. (read)

## 17

- Blended by opacity: own times opacity, plus what is there times one minus opacity. Not added. (read)
- The picture: 64 by 64, plain white, with thin uneven broken rings in its opacity only. The opacity is
  at most 0.27 and is 0 at the edge. It is not repeated outside its square. (measured)
- So it whitens the water a little when bright and greys it when dark. (derived) Fog is laid on
  it. (read)
- It takes no light from the place. (read)

## 18

It follows the body. It is made anew in every frame at the body's place, and nothing stays behind. (read)
Rings that stay and grow exist for bullets and things that fall in water, but that is another
effect. (read)

## 19

- "cg_shadows": 0 to 3, 1 as shipped. (seen) Only at 1 are there shades and ripples. At 0, 2 and 3 both are
  gone; 2 turns on another kind of shadow. (read)
- "cg_brassTime": -1 to 60000 ms, -1 as shipped. (seen) How long a case lies: -1 is 1250 in a campaign and
  2500 in a match, 0 is no cases. A case lies for this plus up to a quarter, a tube for eight times this
  plus up to once. (read) The lengths of the thinning stay the same, so a short time starts a case part
  gone. (derived)
- A setting for blood takes away body parts altogether, all but a hat shot off. (read)
- No setting for how long debris or parts lie, for the strength of shades, or for ripples alone. (read)

## 20

Pieces (read):
- life of each kind, and its random part: the table of question 1;
- length of thinning: 0, 1000, 4000 or 5000 ms;
- power of left for what is behind: 1; for the piece's own light: 2;
- most pieces at once: 384.

Shades (read):
- reach down 64 u; lift over the ground 1 u; full up to 6 u over that;
- fall after that: foot 4 u, middle 96 u;
- highest strength: foot 1, middle 0.8; both times 0.5 in a campaign;
- round one at the ground: 1, falling to 0 over 64 u of the origin's height;
- half sides: foot 10, middle 18, round 18 in a campaign and 16 in a match;
- step ahead: 4 u in a campaign, 0 in a match;
- a common body's half width: 18 u;
- distances: 250, 512 and 1024 u;
- sunk: the middle 26 u below the origin, campaign only;
- through a glass, campaign only: cosines 0.96, 0.98 and 0.94, divisor 0.03;
- points in a frame: 4096; two pictures.

Ripples (read):
- feet point 24 u down, head point 32 u up;
- half side 32 u; most in a frame: 16, the first ones in the frame's list;
- swelling: campaign 1, 0.2, 5 s; match 0.9, 0.03, 2 s;
- brightness: campaign 0.3, 0.3, 5 s; match 0.7, 0.07, 2 s, a quarter ahead;
- one picture. The swelling and the brightness are in the game's own data, not in the program.

## 21

Pieces (read):
- wood: left is 1 at 4000 ms before the end, 0.25 at 1000 ms before, 0 at the end;
- glass: left is 1 at its end;
- rock debris is all gone 11.1 s after the break.
Shades, for a body with its origin 24 u over the floor, one foot 5 u up, one 14 u up, the middle 40 u up
(read):
- at 100 u, campaign: two shades. The foot's is moved 4 u ahead, 1 u over the floor, turned 90 degrees
  as the foot is, half side 10, strength 0.5. The middle's has half side 18, strength 0.4;
- at 100 u, match: two, the foot's at strength 1 and not moved;
- at 381 u: three; at 768 u: one, strength 0.3125; at 1100 u: none;
- none when dead, with a width of 0 (but two when it is the viewer's own), with the middle 34 u below
  the origin, or with no floor near;
- through a glass at 100 u: two when straight ahead, none when 80 u to the side; two there without a glass.
Ripple (read): one at the surface's height when the surface is 10 u over the floor; none when it is
100 u over, or 5 u under.
Not held by any test: the look of a thinning piece, how its material is made, the cut on uneven ground
for shades, the limits, the ripple's look and opacity. (read)

## 22

A piece (derived):

| Percent of its thinning | Left | Share of what is behind | Share of its own light |
| --- | --- | --- | --- |
| 0 | 1 | 0 | 1 |
| 10 | 0.9 | 0.1 | 0.81 |
| 25 | 0.75 | 0.25 | 0.5625 |
| 50 | 0.5 | 0.5 | 0.25 |
| 75 | 0.25 | 0.75 | 0.0625 |
| 90 | 0.1 | 0.9 | 0.01 |
| 100 | 0 | 1 | 0 |

A shade by height near the eye, under 250 u (measured, by running it). For near ones the height is the
part's own over the ground.

| Height, u | Foot, campaign | Foot, match | Middle, campaign | Middle, match |
| --- | --- | --- | --- | --- |
| 0 | 0.5 | 1 | 0.4 | 0.8 |
| 8 | 0.5 | 0.75 | 0.4 | 0.8 |
| 16 | 0 | 0 | 0.4 | 0.8 |
| 32 | 0 | 0 | 0.4 | 0.740 |
| 64 | 0 | 0 | 0.4 | 0.406 |
| 96 | 0 | 0 | 0.073 | 0.073 |
| 128, 192 | 0 | 0 | 0 | 0 |

These hold only while the body's origin is less than 64 u over the ground. (read) The round one, before
distance, by the height of the soles: 0 u 0.625, 8 u 0.5, 16 u 0.375, 32 u 0.125, 40 u and more 0. (derived)

A shade by distance, for a body that stands, foot 5 u and middle 40 u over the ground (measured, by
running it):

| Distance, u | Round, both | Foot, campaign | Foot, match | Middle, campaign | Middle, match |
| --- | --- | --- | --- | --- | --- |
| 128 | none | 0.5 | 1 | 0.4 | 0.656 |
| 256 | 0.014 | 0.489 | 0.977 | 0.391 | 0.641 |
| 381 | 0.3125 | 0.25 | 0.5 | 0.2 | 0.328 |
| 512 | 0.625 | none | none | none | none |
| 768 | 0.3125 | none | none | none | none |
| 1024 | 0 | none | none | none | none |
| 2048 | none | none | none | none | none |

A ripple for one who stands, by the water's depth (derived): at 4, 12, 24, 36 and 48 u the same, 64 by
64 u with the swelling and brightness of question 15; at 60 u none. Its opacity as drawn now is 0 at all of
them; as meant, at most 0.27.

## 23

- The ripple is invisible. The material takes its opacity from the corners' own, and the corners are
  handed over with 0. (measured for the material's rule, read for the corners) No test would notice.
  To keep the look unchanged would be to draw nothing; as meant, the corners are white and opaque.
- One switch for shades and ripples. Choosing another kind of shadow takes the ripples away. (read) No
  test.
- A thinning piece darkens more than plain blending would: half way it is a quarter of its own light. It is
  the wanted look here. (read) No test sees the picture.
- A small bit with a short life is part gone from the start. (derived) No test.
- A surface with no picture from a file vanishes when the thinning begins; a two-layer or glowing one
  changes its look at that moment. (derived) No test.
- One ground point for the whole body: on stairs and slopes both feet are measured from the ground under
  the middle, so a foot on a higher step casts none on that step. (derived) No test.
- Shades climb walls, at full strength. (derived) No test.
- No shade on lifts and doors. (derived) No test.
- A match's round shade is smaller than the near middle one, and in a campaign the round one is stronger
  than the near ones: at 512 u 0.625 against 0.4 near by. A body seems to darken its floor as it goes off.
  (derived) The tests hold the campaign's values.
- Through a glass the round one's factor jumps: it starts at 0.67, and near a cosine of 0.98 it is 1.33 and
  falls back to 1. (derived) The tests hold only ahead and far aside.
- In a match, the round one is left out for a body that looks through a glass but its near ones still give
  way, so it has less and less from 250 u. (derived) No test.
- When the points run out, that body's ripple goes too, and who is left out is not chosen by
  nearness. (read) No test.
- The dead who lie in shallow water keep a ripple. (read) No test.

# Round 2: corrections

2026-12-23. These replace what questions 15, 19, 22 and 23 say on the same points.
- The ripple was invisible for two reasons. Its corners had an opacity of 0, and its square also faced down,
  so it was left out as seen from behind. (measured)
- The reference is being mended: the corners are white and opaque and the square faces up. A ripple is then
  seen on a real map, and it looks like the one of the original game at the same place. So "the look
  unchanged" now means a ripple that shows. (measured)
- In a campaign its brightness still goes down to black in every round of 5 s, so a picture taken at the
  wrong moment shows nearly none. (derived)
- "cg_shadows" in the original game: ripples are there at 1, 2 and 3, and only 0 takes them away. The
  reference draws them only at 1. This is a fault of the reference and is not mended yet. (read)
