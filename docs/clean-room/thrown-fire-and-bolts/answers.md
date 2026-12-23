# thrown-fire-and-bolts: answers

Round 1 (questions 1 to 24). Units are world units (u), milliseconds or seconds. "Force" is a nozzle's,
from 0 to 1. "Life" is a gun's piece's: 1368 ms in a campaign, 2125 ms in a match. "Jet time" is the
time a piece is part of the jet: 242 ms in a campaign, 108 ms in a match. "The strip" is a flat band
drawn along a line of points and turned to the eye. Where nothing is said, a campaign, a match, a
trap and a creature's breath are alike.

Read this first (read):
- Fire has three things to draw: a JET strip, a BLUE CONE strip at the nozzle, and loose PICTURES.
- Lightning has three sources with different rules. A GUN's bolts look for foes. A CREATURE's go to
  the ground about it, or to the viewer. A FIXED source in a level throws them round a spot.
- In a match the gun throws no bolts at all: only its steady light is seen.

## 1

By a piece's age, counted from the birth of the newest piece while the trigger is held, else from now.
- The blue cone runs through pieces younger than a third of the jet time: 81 ms, a match 36 ms. (read)
- The jet runs through pieces younger than 1.3 times the jet time: 315 ms, a match 140 ms. It is drawn
  as two strips on the same points (question 5). (read)
- A loose picture, one a piece, from a fifth of the jet time (48 ms, a match 22 ms) to the end of its
  life. So the kinds overlap: young pieces are in the cone, the jet and a picture at once. (read)
- Cone and jet exist only while the nozzle feeds. When the trigger goes both vanish at once, and only
  the pictures burn on. (read)
- Points of the strips are thinned: a piece is left out when it is nearer to the last point than half
  its own size, or behind it along its way. The newest and the oldest piece are never left out
  for that. (read) A gun at 10 ms frames gives 14 points to the cone and 30 to the jet, a match 11
  and 32. (measured)
- An idling flame is a cone only, twice as wide, with no jet and no pictures. (read)
- A piece that has stopped for good shows its picture alone, whatever its age. (read)

What they look like: (measured)
- The pictures: 45 of 64 × 64, one burst of fire filmed from start to end on black. 1 is a dim speck.
  2 to 3 flash up. 3 to 6 are a pale yellow, almost white ball. 7 to 18 are an orange ball with
  dark veins, a little taller than wide. From 16 a brown smoke lobe grows on its right. 19 to 32
  are half fire and half smoke. 33 to 36 are dark red remains. 37 to 45 are nearly black.
  Mean brightness of the red channel, of 255: 6 at 1, 113 at 5, 93 at 13, 90 at 25, 72 at 33, 25 at 37,
  6 at 41, 0 at 45.
- The jet: 256 × 64, a band of nearly white yellow fire with ragged orange edges, black at the top
  and bottom border. It repeats along its length.
- The cone: 8 of 128 × 32, a blue tongue, bright cyan (up to 23, 194, 255) at its right end, fading out
  to the left over half the width; the left half is nearly black.

## 2

- A picture is a rectangle in the world, never by the screen: its long side is the piece's size, at
  least 12 u; its short side is the long one ÷ 1.481. (read) So from 12 × 8.1 to 140 × 94.5 u for a
  gun, 100.8 u for a trap, 81 or 71 u for a breath. (derived)
- The film picture lies a quarter turn over: its up points along the rectangle's long side, to the
  eye's left when the roll is 0. (derived)
- Not stretched along the flight. (read)
- A picture that covers the eye is a square of the full size instead: when the piece's distance ahead
  of the eye, along the way it looks, is under 0.6 of its size. (read)
- The jet's full width is half the piece's size at each point, at most a quarter of its largest size
  (35 u for a gun). In fact 0.5 u at the nozzle to 20 u at the far end, a match to 8. (read, measured)
- The cone's full width is the piece's size, an idling one's twice that: 1 to 8.8 u over 72 u of
  length for a gun, 1 to 3.2 over 41 u in a match, 2 to 9.8 over 36 u for an idling campaign gun,
  2 to 2.3 over 11 u for an idling match gun. (read, measured)

## 3

- 45 pictures, one after the other by age, evenly. With start = a fifth of the jet time, the share is
  (age − start) ÷ (life − start), held between 0 and 0.999, and the picture is 45 × share, cut to
  whole, counting from 0. (read) No clock, no random start, no blend between two. (read)
- The life there is a gun's whatever the force, though weak fire lives longer. So the last of a weak
  piece's life shows only the last picture, which is black. (derived)
- A piece that stopped for good uses its plain age share, as far as it last moved. (read)
- The cone: 8 pictures by the game's clock, the same for every cone. With n = clock ÷ 50 ms cut to
  whole, the picture is (n + n ÷ 2 cut to whole) modulo 8. So it steps by 1 and 2 in turn. (read)
- The jet: one picture that runs along (question 6). (read)

## 4

- A picture has no colour or opacity of its own: always white and full. All fading is in the film. (read)
- It is laid so: result = picture + what is there × (1 − picture), channel by channel. It lightens
  and never passes white. (read) That law gives the same whatever the order of the pictures. (derived)
- The cone is laid by the same law at full strength. (read)
- The jet has a strength s at each point: result = picture × s × s + what is there × (1 − picture × s).
  (derived) With p = age ÷ (1.3 × jet time): s rises straight from 0 at the nozzle to 1 at p = 0.2,
  is 1 to p = 0.95, and falls straight to 0 at p = 1. The stream's oldest piece has 0. (read)
- Nothing depends on size, distance, fog, the map's light, force or the number of neighbours. The
  fog does not touch any of the three. (read)
- Near the end of life nothing is done: the last nine pictures are nearly black by themselves. (measured)

## 5

- A picture lies flat to the screen (its sides along the eye's own left and up), turned in that plane
  by the piece's roll, clockwise as seen. The roll is a whole number of degrees from −179 to 179,
  drawn once at birth, and never changes. (read) A joined piece takes the newer one's roll. (read)
- One that covers the eye (question 2) has its roll cut to a whole number of quarter turns, toward 0. (read)
- The strips turn about their own length to face the eye. The jet is two strips on the same line, the
  sides tipped 0.3 toward and 0.3 away from the eye (about 17 degrees each), so it has some body. The
  cone is one, not tipped. (read)
- Where two lengths of a strip meet, their corners meet halfway. (read)
- Order: the strips first, then all pictures by film number, the youngest picture first and so the
  oldest on top; it matters little (question 4). (read)
- They are hidden by what is nearer and do not hide each other. Where one enters a wall it is cut in a
  hard line; nothing softens it. (read)

## 6

- There is no picture closer to the nozzle than the first loose one, about 45 u out (a match 29). The
  jet begins at the nozzle, half a unit wide and with strength 0, whole after 63 ms or about 57 u (a
  match 28 ms, 34 u). (read, measured)
- The blue cone covers just this gap. Its picture is drawn out once over the whole cone: 0.05 of its
  length at the nozzle and 1 at the far end, straight by distance. (read) So by the pictures as
  stored the bright cyan end is at the far end of the cone and the dim one at the nozzle. (derived)
- The jet's picture repeats every 100 u and runs outward, away from the nozzle, at 300 u/s, by the
  game's clock (three lengths each second, so there is no jump). (read)
- The holder: the nozzle is the muzzle of the gun drawn before their eye. While burning it points where
  they look; idling, it points along the barrel. If that gun is not drawn (scoped, hidden) they have
  no fire at all. (read)
- Others: the muzzle of the gun in the figure's hands, always pointing where the figure looks. (read)
- A breath starts at the creature's mouth, with force 0.4, 0.3 or 0.1. (read)
- Under water a nozzle is not told, so it shows nothing. (read)

## 7

- Joining does not depend on the eye or on a setting. It is done after the frame's moving, as the
  stream is drawn, from the nozzle outward, and only for pieces that are not a point of the jet this
  frame; it goes on as long as the next one fits. The joined piece is gone for good. (read)
- **Hidden behind the last one, a campaign only.** A piece is left out for this frame when the eye sees
  it too close to the last one drawn. With e = the eye's distance to the last one drawn, d = the
  distance between the two, c = 1 − (the cosine between "last to eye" and "last to this", without
  its sign): left out when e × d ÷ size × (0.1 + 0.9 × c) is under 2 × the lesser of 1 and
  size ÷ 30. (read) So looked at end on, far fewer are drawn. (derived)
- **Covering the eye:** of the pictures that cover it (question 2) only the first 3 in a frame are drawn
  in a campaign and 9 in a match, over all streams together. (read)
- **Behind the eye:** not drawn when the middle is not ahead. No other test against the screen. (read)
- **Room:** 1024 pictures a frame, shared with smoke and all else in the air; the fire comes first. 2048
  lengths of strip, shared as well. (read)
- Never for being small or far. (read)

## 8

- No fading by nearness. Only the limit on covering ones, their square shape, and what is behind the
  eye being left out. The holder's own stream and others' are treated alike. (read)
- The holder's own is thinned in a campaign by the rule of question 7, as they look along it. With
  the eye exactly at the nozzle it took only 2 of 77 away. (measured)

## 9

- **Thrown fire gives no light to the world at all**, in a campaign, a match, a trap or a breath. (read)
- An idling flame gives one light for each nozzle, in a campaign and a match: at the middle of its
  pieces, each weighing by its size; pure blue. (read) With S = the sum of the sizes, held between 80 and
  500, times 1 + 0.2 × sin(clock ÷ 50 ms) × cos(clock ÷ 43 ms) (radians): blue = 0.5 × S ÷ 500, at most
  0.5; reach = 90 + the lesser of 80 and S, in u. (read) So 154 to 170 u. (derived) At a steady
  hold: blue 0.36 for a campaign gun, 0.08 for a match gun or a breath's idling, reach 170. (measured)
- It leaves no mark, smoke, spark or drip. (read) Bodies alight are another effect, not asked here. (read)

## 10

None. No setting of the player's changes the fire. (read)

## 11

A source hands in, every frame it throws: its kind, its number, the place the bolts leave, its body's
own place, and: (read)
- a gun: the angles it looks, its side, its reach (800 u, for the largest enemy 2000)
- a creature: whether it is charged, whether it strikes, whether it stands on the ground
- a fixed source: the spot it aims at, how far round it, how long a bolt stays, how many strips a
  bolt has, their width, and its light (colour, reach, how it wavers)

How many bolts, at once and all the time: a gun 4; a creature 3, charged 9; a fixed source 4. (read) A
bolt that has no end this frame is not drawn. (read)
They differ in where they end, in their fixed shape (by their row, question 14) and in width. (read)
A gun's own bolts leave the muzzle of the gun drawn before the eye; if none is drawn there are none. (read)

## 12

**A gun**
- Foes are looked for once when it starts and then when more than 200 ms have passed. (read)
- A foe counts: alive, of another side, nearer to the muzzle than the reach, within cosine 0.8 (36.9
  degrees) of the way it looks as seen from the bearer's own place, and with a clear line of no
  width from the bearer's place to the foe's. The map's solids that stop a shot block it; bodies
  do not. (read)
- Sorted by distance from the muzzle, the nearest first, ONE bolt each. With one foe one bolt goes to
  it and three go to walls; with five foes the fifth gets none. (read)
- On the body: around a place 8 u under its origin, off by up to 6 u each way on the level and up
  to 20 up or down, drawn anew every frame for each bolt. (read)
- A bolt with no foe looks for a wall: up to 10 tries a frame. Each try is a line from the muzzle, 400 u
  long, turned from the look by an even random angle up to 37 degrees up or down and 45 to either side.
  The first that meets the map's solids is taken; sky does not count. (read) So walls beyond 400 u are
  never found, though the reach is 800. (derived)
- None in 10 tries: that bolt is not drawn this frame, and it tries again the next. (read)

**A creature**
- It strikes: every bolt goes to the viewer, wherever they are, with no line test: off by up to 12 u
  on the level and 32 up or down. Only the viewer, never another body. (read)
- Else: up to 10 tries at the ground, a line from its body to an even random place in a box about
  it, R each way, moved down by R ÷ 2. R is 80 u, charged 360. Only while it stands on something. (read)

**A fixed source**
- One line for a bolt, to a place at the given distance from its spot in a random direction. It ends
  where the line is stopped, else in the free air there. No body is struck. (read)

## 13

- **A gun, on a foe:** until the next look, at most about 200 ms, whatever the foe does meanwhile. The
  end follows the body, as it is taken anew each frame. A foe that dies or is no longer told is let
  go on that frame. (read) When a look finds no foe for the bolt it seeks a wall at once. (read)
- **A gun, on a wall:** 3000 ms less a random whole number of ms up to 1500, so 1.5 to 3 s. Let go
  sooner if the end is further from the muzzle than the reach, or more than 45.6 degrees (cosine
  0.7) off the look. (read) The way to it is not looked at again. (read) A foe takes it at any look. (read)
- **A creature:** on the ground 200 ms less up to 100, or until it is out of R. On the viewer 50 ms. (read)
- **A fixed source:** 1 ms to the given stay (500), even. Its end creeps along the face it met: up to
  64 u × the share of the line that was free, straight, at an even pace, arriving where the line
  met the wall as the stay runs out. (read)
- A source not told for one frame loses everything and starts afresh. (read)

## 14

- The straight way is cut into equal parts: length ÷ 11 each, but at least 8 u each, so at most 11
  parts and 10 bends, and fewer under 88 u. (read)
- At each bend all three world axes are moved, each by between half and the whole of J, to a random
  side. J = a quarter of a part's length, or a twentieth in the last three tenths of the bolt, at most
  12 u. (read) So a 200 u bolt has J 4.5 u and lies 3.9 to 7.9 u off at its bends. (derived)
- Nothing special at the nozzle: it does not run along the gun first. The two ends are exact. (read)
- **The shape never changes.** Its dice are seeded by a number fixed for the bolt's row and strip, and
  thrown alike each frame. So the same bends come out each frame, for good, and for every gun
  alike; only the ends move them. (read) What flickers is the end on a body, the width, the number of
  strips and the running picture. (derived)
- Seeds, r the bolt's row from 0, k the strip's: a gun 3 × r × r + 40 × k, a creature 7 × r, a fixed
  source 2 × r × r + 40 × k. (read)

## 15

- Only a bolt that fades out forks: a gun's to a wall, a creature's to the ground, a fixed source's. One
  that struck somebody does not. (read)
- From a bend with between 0.5 and 0.15 of the way left, each with a chance of 0.4, at most two a
  strip. With 11 parts that is four bends. (read, derived)
- Toward the bolt's own end moved by up to 0.3 × the length left on each axis, and going 0.2 to 0.9
  of the way there. It ends in the air. (read)
- It is a bolt of its own by the same laws: its length cut anew, the same width law, beginning with
  the strength the parent has there and fading to 0. It does not fork again. (read)
- A fork's dice are fixed as well (the parent's seed + 765). (read)
- A gun aimed at walls shows 13 strips a frame on average, 7 of them forks. (measured)

## 16

- **Strength** along it: 1 all the way for one that struck; else straight from 1 at the source to 0 at
  the end. Not by age: a bolt comes and goes at once. (read)
- **Width.** W is what the source gives: a gun 20, 25, 30 and 20 u by row plus 0 to 6 at random each
  frame; a creature 25 to 37 at random each frame; a fixed source 20. With w = 0.6 × W and D the
  point's distance from the eye, the width is w × (0.5 + 0.5 × strength) × (0.5 + 0.5 × D ÷ 128), held
  between the lesser of 4 and w, and 2 × w. (read) So it widens in the world with distance, and stays
  visible. The bright line in the picture is far narrower than the strip. (read, measured)
- **Colour**, s the strength: red 0.8 × s, green 0.9 × s, blue s × (2 − s). (read) White with a hint of blue
  when whole, bluer as it fades. Added to the frame: picture × colour. Not fogged, hidden by what is
  nearer. (read)
- **Picture:** 512 × 64, a jagged white line about a tenth of the height wide, wandering over the middle
  half, in a blue glow that is black at the borders. (measured)
- One length of it covers P widths of the strip, P even from 15 to 30, fixed for each strip by its
  dice. It is laid by the width at each point. (read)
- It runs outward from the source, 20 widths a second, by the game's clock. At each whole second it
  jumps back, unless P divides 20. (read, derived)
- **Strips on one another:** a gun's bolt has 1 or 2, of different shape. With t the clock in ms and r the
  row: 1 + ((t modulo ((r + 2) × (r + 3))) + r) modulo 2. So it changes from frame to frame. (read) A
  creature's has 1. A fixed source's has the number given, 2 by default. (read)

## 17

- **A wall, a gun's bolts only:** once, on the frame a bolt finds a new wall: a glow in the wall's plane,
  a square reaching 4 u each way, at a random turn, added to the frame. Its picture is a soft blue
  white disc at a fifth of its brightness (51 of 255). It lasts 300 ms: whole for 150, then
  straight out. (read)
- Nothing for a creature or a fixed source on what they end on, and no lasting mark. (read)
- **A body a gun's bolt struck** shines all over: its own figure drawn over itself again so that the frame
  under it is made brighter: each layer gives what is there × (1 + colour), colour (50, 130, 255) ÷ 255
  × left. It has 4 layers, or 2 on some frames: with n = clock ÷ 50 ms cut to whole, 2 when n divides
  evenly by 2 + (clock in ms modulo 2). (read)
- "Left" is 1 when struck and falls straight to 0 in 400 ms; each look that finds the body (every 200
  ms) sets it to 1. (read) So under fire it swings between 1 and 0.5. (derived)
- There is no crawl over the body, no spark and no smoke. (read)
- A struck player's own screen is brightened by a like veil for 150 ms, told by the server. (read)
- Sounds: a creature's bolt that finds a new end snaps, at most every 100 ms; a charged one crackles
  about it more than 30 ms apart. (read)

## 18

A light is a place, a colour and a reach; "twice" means it is laid on the walls a second time, on bodies
once. (read)
- **A gun's aim**: colour 0.2, 0.6, 1; on the line of the look, 300 u out or where that line is stopped;
  reach 256 + 600 × the free share of the 300 u. With t the clock in ms, and n = (t ÷ 50 cut to
  whole) modulo (4 + t modulo 4): none when n is 1, twice when n is 0. (read) At 10 ms frames it was
  off in 19 of 100 and twice in 21. (measured)
- **A gun's muzzle**: the same colour, reach 200 to 231 at random each frame, for as long as it fires. A
  match has this one only. (read)
- **A struck body**: the same colour at its origin, reach 0 to 256 at random each frame, for the 400 ms,
  alive or dead. (read)
- **A creature**: always one at the place its bolts leave, twice: with q = the sine of the clock in ms
  (radians, so in effect random) and p = 0.2 + 0.3 × q without its sign: colour p, 0.3 + 0.7 × p, 1, and
  reach 80 × (2.75 + q ÷ 4), so 200 to 240. (read)
- **A charged creature**: one more at its body, twice: colour p, 0.2 + 0.8 × p, 1, all times what is left
  of the charge (1, and to 0 over 400 ms after it ends). Reach 450 to 750, by (sine of T + 1) ÷ 2,
  T in seconds running from 0 to its number + 2 and starting over. (read)
- **A fixed source**, if the level asks: its colour (0.2, 0.6, 1), its reach (500), on the frames where
  (t ÷ 50 cut to whole) modulo (w + t modulo w) is 0, w = 4 by default. (read)

Settings the player sees: none for any of the lightning. (read)

## 19

- Each is its own. The server decides whom a gun harms by the same rule at its own times (200 ms, the
  four nearest, cosine 0.8, 800 or 2000 u); the client looks again by itself for the picture. Nothing
  about ends is sent. They agree but for moments. (read)
- One difference: against a player the server also accepts a clear line from the muzzle to the head or
  to the origin, which the picture does not. (read)
- A creature's strike and charge are told by the server as states; where the bolts go is the
  picture's own. A fixed source is told as numbers, and its ends are the picture's own. (read)

## 20

Fire (the flight's numbers are in the earlier record). Campaign, then match where they differ. (read)
- Jet time 242 and 108 ms; life 1368 and 2125 ms
- Cone until 1/3 of the jet time, jet until 1.3 of it, pictures from 1/5 of it
- Jet strength: up over the first 0.2 of its time, down over the last 0.05
- Jet width 1/2 of the size, at most 1/4 of the largest; tip 0.3; picture length 100 u; 300 u/s
- Cone width 1 × the size, 2 × for idling; picture from 0.05 to 1; 8 pictures, 50 ms each
- Pictures 45; least long side 12 u; sides 1.481 to 1
- Covering: under 0.6 of the size ahead; at most 3 and 9 a frame
- Hidden behind the last: 0.1, 0.9, 2, 30 u; on and off
- Joining: as in the earlier record
- Idling light: 80, 500, 0.2, 50 ms, 43 ms, blue 0.5, reach 90 + up to 80 u

Lightning. (read)
- Gun: 4 bolts; look every 200 ms; reach 800 (2000); cosine 0.8 to find and 0.7 to let go; wall tries 10
  of 400 u, 37 and 45 degrees; stay 1500 to 3000 ms; body scatter 6, 6, 20 u, 8 down; width 20 + 5 for
  each row modulo 3, + 0 to 6
- Creature: 3 within 80 u, 9 within 360; stay 100 to 200 ms; strike 50 ms, scatter 12, 12, 32 u; width 25
  to 37
- Fixed source: 4 bolts; strips 2; width 20; stay up to 500 ms; distance round the spot 0; creep 64 u
- Shape: 11 parts, 8 u least, J 0.25 and 0.05 of a part, 12 u most, straighter from 0.3 left
- Width: 0.6 of the given, 128 u, 4 u least, 2 × most; picture 15 to 30 widths long, 20 widths a second
- Forks: 2, chance 0.4, 0.5 to 0.15 left, 0.3 aside, 0.2 to 0.9 of the way
- Shine 400 ms; wall glow 4 u, 300 ms, 51 of 255

## 21

Fire: (read)
- Held 3 s from 10 ms frames in the open, a campaign: furthest piece between 600 and 900 u; one
  stream; three strips (the cone and the jet's two); more than 5 and fewer than 120 pictures.
- 2 s at 8 ms and at 25 ms frames: the furthest pieces less than 80 u apart.
- A wall at 250 u: nothing past 260, and more than 5 pieces at 60 u/s or slower.
- Idling 0.5 s: nothing past 150 u, no pictures, one light with blue and no red. After one burning frame
  one stream and no light.
- Trigger gone: pictures still there after 100 ms, nothing at all after 2.1 s.
- A match: further than a campaign's at 150 ms, at least 150 u shorter at 2 s, and some pieces
  fly back from a wall.

Lightning: (read)
- A gun with a foe 300 u ahead, a friend at 200, a foe behind and one at 900: in the open every bolt
  drawn ends within 28 u of the first on each axis. The shine is 1 at once and 0.5 after 200 ms, and 0
  for the other three.
- A wall 200 u ahead and no foe: 4 ends on it (within 0.1 u), 4 wall glows; a second later the same ends
  and no new glow; 5 s later a new end. One light.
- A bolt that struck nobody: strength 1 at the start and 0 at the end, wider at the start.
- A charged creature that strikes: 9 strips, all ending within 32 u of the viewer. Idle in the open: no
  strip, one light.
- A fixed source: 10 ms on, the ends that stay do not creep off the wall, but along it.
- The charge's light: reach 450 to 750, blue 1, twice; half as strong 200 ms after it ends, gone after
  480. A crackle within 256 u of its feet, none 20 ms later.
- A snap: one for all three bolts, none when the viewer is dead.
- A struck body is lit (reach at most 256) at once, 300 ms later though dead, and not after 400.

No test looks at the pictures, colours, forks, bends or widths, but for the one line above. (read)

## 22

Force 1, 10 ms frames, steady look, open air. (measured)

At 1 s, eye at the nozzle, then 400 u to the side:
- Campaign: 75 and 77 pictures; 1 cone and 2 jet strips in both. 87 pieces are left after joining.
- Match: 73 and 73; the same strips. 80 pieces left.
- At 2.5 s from the side: 81 in both. With force 0.6: 66 and 44. With 0.4: 46 and 45.
- The jet reaches 288 u, a match 156. The furthest picture is at 713 u at 1 s, a match 354.

By age share, all pictures white and at full opacity: (derived from the laws, the first three checked
against the run)
- Campaign: 0.1: 137 ms, 15.0 × 10.1 u, picture 4. 0.25: 342 ms, 42.8 × 28.9, picture 11. 0.5: 684 ms,
  101 × 68, picture 22. 0.75: 1026 ms, 140 × 94.5, picture 34. 0.95: 1300 ms, 140 × 94.5, picture 43.
- Match: 0.1: 213 ms, 31 × 21 u, picture 5. 0.25: 531 ms, 101 × 68, picture 11. 0.5: 1063 ms, 140 × 94.5,
  picture 23. 0.75: 1594 ms, the same size, picture 34. 0.95: 2019 ms, the same, picture 43.

Pictures are counted from 1. At 0.1 a campaign piece is also a point of the jet, 7.5 u wide, strength 1.

The jet of the campaign, place and width and strength: 0 u, 0.5, 0. 10 u, 1.0, 0.16. 25 u, 1.8, 0.41. 48 u, 3.1,
0.79. 62 u, 3.9, 1. 99 u, 5.9, 1. 155 u, 9.2, 1. 223 u, 13.6, 1. 264 u, 17.8, 0.93. 288 u, 20.4, 0.

## 23

A cube of 512 u, the gun in its middle, the eye there too. (measured)
- Over 50 starts all 200 bolts found a wall on the first frame: 305 u off on average, 256 to 394.
- A body at 200 u ahead: 1 of the 4 ends on it. At 200 u and 30 degrees aside: 1 as well. Both at once: 1
  each, and 2 on walls.
- The bolt to the body at 200 u over ten frames: 10 bends (9 once, when the end fell just short); the
  furthest bend 4.9 to 5.8 u off the straight line, the same shape each time. Width at the nozzle 6.3 to
  7.5 u, at the body 15.9 to 19.2, growing evenly between.
- The other three, to walls at about 220 to 390 u: up to 13.5 u off the line, 6.5 to 10.3 u wide at the
  nozzle, 12.5 to 18.3 at the wall. Seen from the nozzle they do not narrow, as distance widens them
  faster than fading narrows them.

## 24

Faults or limits ours need not repeat, and whether a test there would notice. (derived)

Fire:
- No light from a burning stream. A light would be a visible change to that game, so a choice of the
  game's. A test there expects no light while burning, just after idling.
- The jet and the cone vanish at once when the trigger goes, and pieces younger than 48 ms show
  nothing until they are old enough. No test would notice a fade.
- The film steps from picture to picture without a blend; 45 over 1.3 to 2.1 s. No test.
- Weak fire outlives its film and is flown on as black pictures. No test.
- Hard cuts at walls and floors. No test.
- Joining makes a piece jump to the newer one's place for one frame. No test.
- The limits on covering pictures are taken in stream order, so one may blink in and out. No test.
- The cone's bright end lies away from the nozzle. It may be meant or not. No test.

Lightning:
- The shape is frozen, and the same for every gun of a level. New dice every so often would look more
  alive. No test holds the shape, but one holds that a wall's END stays for a second.
- The running picture jumps once a second. No test.
- What flickers depends on the clock's single ms, so it looks different at different frame rates. No
  test.
- Walls past 400 u are not found, and a gun in a large hall shows no bolts. No test.
- A bolt held on a wall is drawn through whatever comes between. No test.
- A fixed source that gives light has its stay replaced by the light's waver, 4 by default, so its
  bolts take a new end every frame or so instead of staying 500 ms. A quirk of the level's own data
  as it is told. A test sets the stay by hand and would not notice.
- The widest strip is about 32 u and lies turned to the eye, so it looks flat close by. No test.
- A creature strikes the viewer only, so a watcher sees the bolts come to themselves. No test.
