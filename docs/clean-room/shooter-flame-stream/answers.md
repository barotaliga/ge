# shooter-flame-stream: answers

Round 1 (questions 1 to 25). Units are world units (u), seconds or milliseconds; "u/s" is units a
second. "Force" is the strength a nozzle is given: 1 for a gun, less for a weaker source.

Read this first (read): the reference has two models, not one.

- **The stream**: many small pieces fed evenly along the nozzle's path. The campaign's server uses it to
  find whom fire reaches, and every client uses it to draw, in the campaign and in a match. It has
  two sets of numbers, "campaign" and "match picture".
- **The match server's puffs**: few, large pieces, one for every second shot, flown in fixed server
  frames. A match's harm comes only from these. The match picture harms nobody.

Fire traps and a burning creature's breath are nozzles of the campaign's stream with a lower force.
Below, "match server" always means the puffs.

## 1

- A nozzle is told: the number of the entity that carries it, whether it burns or only idles (a
  pilot flame), its place, the direction it points (length one), the direction its holder looks
  (length one, usually the same), and its force from 0 to 1. The holder's velocity is not told and
  is not used anywhere (read).
- The entity number alone identifies a nozzle between frames, so one entity has one nozzle (read).
- A change between burning and idling closes the old stream and starts a new one (read).
- Forces: a gun 1; a fire trap 0.6; a fire hung on something in the level 1; a burning creature 0.4
  during its regular short bursts and 0.3 when it breathes out at length. Between bursts it idles
  at 0.1, which only the picture is told about (read).
- The campaign's server is told burning nozzles only, never idling ones. A nozzle whose place is
  under water is not told at all (read).
- The campaign gun's nozzle on the server is 30 u ahead of the eye, 8 to the right and 10 down along
  the view's own axes. A creature's breath starts 8 ahead of the eye and 4 straight down (read).
- The match server is told only that a shot was fired (one every 50 ms while held). A puff starts 8 u
  behind the eye, 10 to the right and 6 down, along the view (read).

## 2

- It is a distance: burning pieces leave 4 u apart at the full starting speed times the force. So the
  time between two is 4 / (starting speed × force) seconds: 4.21 ms for a campaign gun, 7.02 ms for
  a trap, 3.33 ms for the match picture. An idling nozzle sends twice as many, half the time apart
  (read). The spacing uses the force itself, though the real starting speed falls less than the
  force does (question 4), so a weak nozzle's pieces leave further apart than 4 u (derived).
- Each frame counts the time since the newest piece of that stream was born and sends as many whole
  spacings as fit, rounded down. None may fit, and then the time carries over. At most 30 pieces are
  sent in a frame in the campaign and 50 in the match picture; when more would fit, the spacing is
  stretched so that the gap is still filled evenly (read).
- The pieces are born at whole spacings after the newest one's birth, cut to whole milliseconds,
  except that the last of the frame is always born exactly now. So the jet always begins at the
  nozzle, and the spare time falls before the last piece (read).
- Place and direction run in a straight line from what the nozzle was last told to what it is told
  now, by the share of the gap at which each piece is born; the direction is brought back to length
  one. The holder's look is not spread: each new piece gets this frame's (read).
- A piece born in between has that earlier birth time as its age, but starts at the nozzle's place
  of then and is moved on in the same frame if enough time has passed (question 11) (read).
- In effect a campaign gun sends 200 pieces a second at 10 ms frames and 220 at 50 ms (measured).
- The match server sends a puff for every second shot, so ten a second while held. Letting go of the
  trigger makes the next shot send one (read).

## 3

- No wind-up. The first frame of a new stream sends one piece, at the nozzle, with age 0 (read).
- Letting go changes nothing in flight, except that the campaign's push (question 6) stops, because
  it is done by the nozzle as it feeds (read).
- A pause while pieces are still flying is not noticed: the stream stays open, and when the nozzle
  burns again the whole pause is filled with pieces (at most 30 or 50), spread in place from where
  the nozzle was before to where it is now, and with ages up to the length of the pause (read). With
  1 s of nothing but a 400 ms pause, 29 pieces born in the pause appeared at once in the campaign's
  stream, the furthest already 368 u away (measured). See question 25.
- The picture escapes this for guns, since the pilot flame is told between bursts and that starts a
  new stream (derived).
- A new burst after every piece has gone starts afresh (read).
- If the clock runs backwards every stream is dropped (read).

## 4

- Place: the nozzle's, as spread in question 2. Direction: the nozzle's, with no random part. None
  of the holder's velocity is added (read).
- Speed: starting speed × (least + (1 − least) × force). Starting speed 950 u/s and least 0.3 in the
  campaign; 1200 and 0.5 in the match picture. An idling piece takes that times 1 in the campaign
  and times 4.5 in the match picture (read).
- Size at the start: the force, so 1 u for a gun (read).
- Life: (range + 50) / starting speed, range 1250 in the campaign and 2500 in the match picture. That
  is 1368.4 ms and 2125 ms. It is divided by (0.5 + 0.5 × force), so weak fire lives longer, and is
  cut to whole milliseconds (read).
- An idling piece leaves when its time in the jet is over instead: 121 ms in the campaign, 10 ms in
  the match picture (read, derived).
- The one random number is a roll of −179 to 179 whole degrees for the picture. It never touches
  place, speed, size or harm, so server and client need not agree on it. The server draws it from
  a generator of its own with a fixed seed, so no other roll of the game shifts (read). Two seeds
  gave the same table (measured).
- Match server: 1200 u/s along the view, each of the three components cut to whole units; size 1;
  gone once older than 1975 ms (read).

## 5

- Constant loss, with a floor of 60 u/s. Campaign 950 u/s each second; match picture 2400. The loss
  does not depend on the force (read).
- It is done step by step. A piece is slowed only when more than 50 ms have passed since it was last
  slowed, and then by the loss for all the time since. The clock for this starts at the frame that
  made the piece, not at its birth (read). So at 10 ms frames it is slowed every 60 ms and at 50 ms
  frames every 100 ms (derived). The tables in 21 and 22 show how little that changes: under
  0.4 u up to 800 ms (measured).
- The floor also lifts: a piece slowed by a wall to less than 60 but more than 1 is set to 60 at its
  next slowing. One at 1 or less is never slowed or moved again (read).
- Match server: in every 50 ms frame but the first, 120 u/s less, to a floor of 60. It is by
  frame, not by time, and a frame's movement is always 0.05 s of the speed (read).

## 6

- **Push, campaign only.** While the nozzle feeds, each piece of its stream older in this count than
  50 ms is pushed once: it gains half the loss rate (475 u/s each second) times the time since its
  last push, times a factor for how alike the holder's look is now and when the piece left. The
  factor is the fourth power of (cosine − 0.99) / 0.01, and nothing below cosine 0.99, about 8
  degrees. After a push the speed is at least 60 (read).
- So with a steady look the net loss is 475 u/s each second (derived).
- It does not depend on how near other pieces are, and nothing pushes in the match (read).
- **Rise, campaign's idling flame only.** It is lifted by 150 u/s² × age², added again at every step
  to a place that already holds earlier lifts, so the sum depends on the steps: 6.2 u at 10 ms frames,
  5.2 u at 50 ms (measured). It is a picture matter, since the server flies no idling fire (read).
- Nothing else rises, falls or drifts: no gravity and no wind (read).

## 7

- Two straight stretches (read). While the piece is part of the jet it grows 140 u per whole life of
  a gun's piece. After that it grows (its largest size) / (that life × share) until it is at its
  largest, share 0.6 in the campaign and 0.3 in the match picture.
- Part of the jet: 230 u at starting speed in the campaign, 130 in the match picture; as whole ms,
  242 and 108 (read, derived).
- Rates in u per ms: campaign 0.1023, then 0.1705; match picture 0.0659, then 0.2196 (derived).
- Largest size: 140 × (least + (1 − least) × force) and never over 200; least 0.3 in the campaign and
  0 in the match picture. A gun 140; a trap 100.8; a breath 81.2 or 71.4 (read, derived).
- The life in those rates is a gun's, whatever the force (read).
- Size comes from age alone, split exactly at the end of the jet time, so frames do not matter. No
  wall, trigger or joining changes it (read).
- Size is a diameter in the picture, but the full number is used as the radius within which it
  burns (read).
- Match server: 1, then 10 more after each frame, to 100, so full after half a second (read).

## 8

- Its life is over: it is removed at the first frame past it, at once, with no fade in the rules (read).
- An idling piece also goes when its jet time is over, and a whole idling stream goes the moment its
  nozzle stops being told or starts to burn (read).
- Match picture: a piece that begins a step inside something solid goes out, and every older piece of
  that stream with it (read).
- Campaign: a piece in that state is never removed for it. Before 0.4 of its life it flies on through;
  later it stops for good and stays where it is until its life ends (read).
- Never for size, for low speed, or for leaving the world (read).
- Sky: a piece about to enter it is not turned. It keeps its last swept place, is shown and judged
  further on along its way as time passes, and still ends by its life (read).
- Water: ignored by the campaign's sweep; a surface like a wall for the match picture and the match
  server (read).
- Match server: by age only (read).

## 9

- The stream's rules never join pieces, so the campaign's server never does and harm is never
  affected (read).
- The drawing part joins them, and takes the joined piece out of the client's own stream. Two
  neighbours, newer and next older, past the jet, join when: their distance is under
  (a + (1 − a) × age share) × size × b; their sizes differ by less than 40 u; their births are less
  than c ms apart; and the cosine between their directions is over d. Campaign a 0.2, b 0.2, c 50,
  d 0.999; match a 0.1, b 0.35, c 100, d 0.99 (read).
- The newer is removed. The older goes on with its own birth, speed, size, direction and last
  swept place, so its flight is as if nothing happened. For this frame alone it is shown at the newer
  one's place, age share and roll (read).
- There is no heat to join: a piece carries none (read).

## 10

- No limit for a stream or for all together; only the 30 or 50 a frame of question 2 (read). A held
  campaign gun settles at about 270 to 300 pieces, a match picture's at about 640 (derived).
- The match server has none either: about 20 puffs for each holder (derived).

## 11

- Stream, in a frame (read): all nozzles feed, each followed at once by its campaign push. Then,
  stream by stream: pieces past their end go. Then, for each piece from the oldest: it grows; it is
  slowed if due; it is moved and turned at walls. Last, empty streams go. Who is reached is asked
  after the whole of that.
- A step's movement uses the speed after this frame's push and slowing for all the time since the
  piece was last moved (read).
- Campaign pieces are swept only when more than 20 ms have passed since their last sweep. In between,
  and after a sweep that left some time over, the place shown and judged is the last swept place plus
  way × speed × time, not swept. Match picture pieces are swept every frame (read).
- The age share used for "0.4 of its life" counts to the last sweep, not to now (read).
- Match server, in a frame: every puff in turn moves, burns if due, then grows. Then the old ones go.
  The harm of being alight follows, once all bodies are done moving (read).

## 12

- Always a box reaching 4 u each way, whatever the piece's size (read).
- Campaign's server: stopped by solid world, movers, living bodies, corpses, and the invisible brushes
  that stop shots. The nozzle's own entity is passed through always (read).
- Client pictures: the map's own solids alone, no bodies and no movers; in a match, water too (read).
- Match server: solid world, movers, bodies, corpses and water; the shooter's own body is passed
  through always (read).
- Which of these stop it is the game's choice, handed in with the sweep. The stream wants back: the
  share of the way done, the surface's direction, whether it began inside something, and whether what
  it met is sky (read).

## 13

- It stops where the sweep stopped, then turns (read). With "into" the cosine between its direction and
  the surface's outward direction (−1 head on, 0 along it):
  - Direction: it loses k × into along the surface's direction and is brought back to length one. k is 1.3
    in the campaign and 2 in the match picture. 1 would be a pure slide, 2 is a mirror bounce.
  - Speed: times 0.3125 + 0.1875 × into. So an eighth is left head on and just under a third at a
    grazing angle. The campaign then caps it at 20 u/s; the match picture has no cap.
- The next slowing lifts it to the floor of 60 (question 5), so a campaign piece creeps on at 60 u/s
  (derived). Head on it goes straight back, since 1.3 is more than 1 (measured).
- On a 45 degree surface the campaign's new direction is 0.4741 along the old one and 0.8805 along the
  surface's rise, a little off the surface; the match picture's is exactly square to the old (measured).
- The piece also takes its new direction as "the look it left with", so the push no longer helps it
  unless the holder looks that way (read).
- Life, size and growth are untouched (read).
- Floors and ceilings are treated as any wall (read).
- A corner: it meets the walls in turn (question 14), each cutting the speed again. If that takes it
  to 1 u/s or less it stands still for the rest of its life (read).
- The piling up at a wall is nothing but this: many pieces at 60 u/s, still swelling (derived).
- Match server: a mirror bounce with the same speed factor and no cap. Whatever was left of
  the frame is lost. It passes into sky as if it were open (read).

## 14

- No fixed count (read). After a meeting the time left is tried again, and each meeting uses at least
  1 ms, so it ends. The campaign stops trying when 20 ms or less are left; those are then shown
  unswept. The match picture uses every ms. The match server turns once a frame.
- Starting inside solid: see question 8. A nozzle that is itself inside something, by the 4 u box, starts
  no stream. If that happens to an open stream, the pieces before that moment stay, the stream
  closes, and a new one starts when the nozzle is free (read).
- Match server: a puff that begins inside solid loses all its speed and stays there, burning, for
  the rest of its life (read).

## 15

- **Campaign** (read): the distance from the piece's place to the body's origin, one point, is less than
  the piece's size, or 24 u if it is smaller. The body's box is not used. In the reference a standing
  body's origin is 24 u above its feet.
- There must be a clear line, of no width, from the piece's place to that origin. It is stopped by
  what stops a shot, bodies and corpses too. It counts as clear when the first thing met is the body
  itself (read).
- The holder: spared for all but a tenth of the reach, always and not only at first: 2.4 u for a small
  piece, 14 u for the largest. That holds for the player only; a character is never reached by its
  own fire (read).
- **Match server** (read): the distance from the puff's middle to the body's eye is less than the
  puff's size at that moment (before this frame's growth). For the shooter, half the size. There
  must be a clear line of no width from the puff to the eye, the body itself left out, stopped by
  world, movers and other bodies.
- Breakable things in a match: within the puff's size of their nearest point (a brush model) or
  their origin (others), with no line asked for (read).

## 16

- **Campaign**: a reach does no harm of its own. It adds 5 to the body's heat (question 17), at most once
  every 100 ms for a body, whatever the number of pieces or streams that touch. Not by age,
  size, speed or distance (read).
- The first piece that qualifies takes the 100 ms, and gives the blame to its holder. Streams go in
  the order they began, pieces from the oldest (read).
- The server steps 50 ms, so it is every second frame. A frame length that does not divide 100
  ms would lower the rate (derived).
- **Match server**: each puff burns when it is 50 ms old and then every 100 ms. A reached body loses
  5, at most once a server frame however many puffs reach it, and is set alight. Breakable things
  lose 2 for every puff (read). With many puffs round a body that is 5 a frame, 100 a second, and
  the harm of being alight on top (derived).
- All are whole numbers; nothing is rounded (read).

## 17

- **Campaign heat** (read): a whole number on the body. A reach adds 5. It cools by 2.5 a second, worked
  out only when the next reach comes, cut down to a whole number, never under 0. So a body reached
  every 100 ms does not cool at all, and only gaps of 400 ms or more take something off (derived).
- A living character catches fire when its heat is over 50: at the 11th reach, 1 s after the first
  (read, measured). The player and the dead catch fire at the first reach (read).
- How long it burns, from the last reach: the player 2 s; a living character until it dies; the
  dead 6 s, and one that dies burning at most 4 s more (read).
- Harm while alight (read): a character 2 every 50 ms server frame. The player 1 in a frame, by chance:
  the chance is the time left / 5 s, and none once 1 s or less is left; so 40% a frame just after
  a reach and 20% before it stops. These go by frame, not by time.
- Nothing puts the campaign's fire out but time; a body marked flame proof takes no heat (read).
- **Match**: no heat store. A reached body is alight for 2 s from the last reach and loses 5 when at
  least 399 ms have passed since that last took something, every eighth frame. The first is taken in
  the frame it is lit, so a first reach costs 10. The harm is the shooter's while the puff that lit
  the body last still flies, and nobody's after (read).
- Match: water over the head puts it out, and so does the short protection after a spawn (read).
- Match: firing at the ground at one's own feet also lights the shooter, through a rule of its own
  that needs no puff: the view meets something within 77 u, no lower than 8 u under the feet, below
  the origin, and less than 21 u away on the flat (read).
- Where the line runs in the reference: the stream has only the flight. Reach, the 100 ms and the
  clear line are a second part that knows bodies. Heat, thresholds, burning and blame are the
  game's own rules (read).

## 18

- No push at all: no direction is handed to the harm. In a match the body is held in its step for a
  moment, as by any hit, but its velocity is untouched (read).
- Through walls, by intent no: pieces and the clear line are both stopped by walls, closed doors and
  glass, as a shot is, but see the thin wall in question 25. A grate stops it if a shot is stopped by it. Breakable things in a match are the
  exception, having no line (read).
- Water: the campaign's fire goes in and harms there; only a nozzle under water gives none. A match's
  puffs bounce off the surface (read).

## 19

- Decided outside the stream, by the part that knows bodies (read). Every slot with a body in the level is
  tried: watchers and those blown apart have none.
- Campaign: passed over are the one kind of character that itself carries a flame gun, and a
  character's own fire on itself. Sides are not asked about: a character's fire heats its friends.
  The dead are heated too. Flame proof bodies are reached but take no heat (read).
- Match: the own side is passed over when friendly fire is off, which includes the shooter
  unless it is on. Those just spawned and those with water over the head are passed over and put out.
  The dead are not told apart here (read).
- A body in the way shields those behind it, both by stopping pieces and by the clear line (read).

## 20

The stream's numbers. A trap and a breath use the campaign's column with their force. (read)

| What | Campaign | Match picture |
| --- | --- | --- |
| range, u | 1250 | 2500 |
| added to the range for the life, u | 50 | 50 |
| starting speed, u/s | 950 | 1200 |
| loss of speed, u/s each second | 950 | 2400 |
| floor of the speed, u/s | 60 | 60 |
| spacing as they leave, u | 4 | 4 |
| most pieces a nozzle sends in a frame | 30 | 50 |
| length of the jet, u | 230 | 130 |
| an idling flame's share of that | 0.5 | 0.1 |
| an idling flame's speed, times | 1 | 4.5 |
| largest size, u | 140 | 140 |
| second stretch of growth, share of life | 0.6 | 0.3 |
| turn at a wall (1 slides, 2 bounces) | 1.3 | 2 |
| most speed kept at a wall, u/s | 20 | no cap |
| least share of speed for a weak nozzle | 0.3 | 0.5 |
| least share of size for a weak nozzle | 0.3 | 0 |
| swept once this much time has passed, ms | over 20 | over 0 |
| flies through solid it began in until, share of life | 0.4 | never |
| push from behind, share of the loss | 0.5 | none |
| look within which it pushes, cosine | 0.99 | none |
| slowed and pushed when this has passed, ms | over 50 | over 50 |
| water is a surface | no | yes |
| half the swept box, u | 4 | 4 |

By user, with what follows from it (read for force, spacing in ms derived, the rest measured at 50 ms
frames in the open, held for 4 s):

| | Campaign gun | Match picture | Fire trap | Breath in bursts | Breath held |
| --- | --- | --- | --- | --- | --- |
| force | 1 | 1 | 0.6 | 0.4 | 0.3 |
| leaves at, u/s | 950 | 1200 | 684 | 551 | 484.5 |
| time between pieces, ms | 4.21 | 3.33 | 7.02 | 10.53 | 14.04 |
| life, ms | 1368 | 2125 | 1710 | 1954 | 2105 |
| largest size, u | 140 | 140 | 100.8 | 81.2 | 71.4 |
| furthest piece, u | 877 | 452 | 539 | 390 | 330 |

A breath's bursts: 200 ms in every second, shifted by 100 ms for each entity number (read).

Whom it reaches, campaign: least reach 24 u, own share 0.1, at most every 100 ms, heat 5, catches above
50, cools 2.5 a second (read).

Match server: 1200 u/s; −120 a frame of 50 ms to 60; size 1, +10 a frame, to 100; gone after 1975 ms; first burns at
50 ms, then every 100; own share 0.5; body 5, thing 2; alight 2 s, 5 every 399 ms; one puff for two shots
at 50 ms a shot (read).

## 21

All measured, the campaign's numbers, 10 ms frames. The nozzle is told at times 0 to 990 ms and not after.
The random part has no effect. The first piece is born at time 0. The wall is a flat plane held against
a box of 4 u each way, and the sweep stops 0.125 u short of touching.

In the open (y and z stay 0):

| Age, ms | x | Speed | Size |
| --- | --- | --- | --- |
| 50 | 47.5000 | 950.0000 | 6.1154 |
| 100 | 93.0050 | 921.5000 | 11.2308 |
| 200 | 180.5950 | 864.5000 | 21.4615 |
| 400 | 342.3800 | 779.0000 | 52.6995 |
| 800 | 608.0950 | 579.5000 | 120.9047 |
| 1360, its last frame | 815.4801 | 152.0000 | 140.0000 |

Pieces in flight in all three cases: 101 at 0.5 s, 199 at 1 s, 172 at 1.5 s (measured).

A wall square across at x = 200 (speeds after the wall are backward, toward the nozzle; measured):

| Age, ms | x | Speed | Size |
| --- | --- | --- | --- |
| 50, 100, 200 | as in the open | | |
| 400 | 187.0150 | 60.0000 | 52.6995 |
| 800 | 163.0149 | 60.0000 | 120.9047 |
| 1360 | 129.4149 | 60.0000 | 140.0000 |

A wall through x = 200 leaning 45 degrees, its face toward −x and up (measured; the direction after it is
0.4741, 0, 0.8805):

| Age, ms | x | z | Speed | Size |
| --- | --- | --- | --- | --- |
| 50, 100, 200 | as in the open | 0 | | |
| 400 | 196.0617 | 7.8714 | 60.0000 | 52.6995 |
| 800 | 207.4400 | 29.0027 | 60.0000 | 120.9047 |
| 1360 | 223.3698 | 58.5865 | 60.0000 | 140.0000 |

The match picture in the open at 10 ms (measured): x 60.0000, 112.8000, 201.1200, 307.1998, 341.8801 at
50, 100, 200, 400, 800 ms; speeds 1200, 1056, 768, 336, 60; sizes 4.2941, 7.5882, 28.3192, 72.2408,
140; last seen at 2120 ms at 421.0809. In flight 151 at 0.5 s, 298 at 1 s, 298 at 1.5 s. Square wall:
195.2030 at 200 ms (speed 96), 182.1229 at 400, 158.1226 at 800. Leaning wall: x stays at 191.8232
and z is 1.7963 at 200 ms (speed 138.1766), 16.1416 at 400, 40.1416 at 800.

## 22

Measured, the campaign's numbers, 50 ms frames, told at 0 to 950 ms:

| Age, ms | x | Speed | Size |
| --- | --- | --- | --- |
| 50 | 47.5000 | 950.0000 | 6.1154 |
| 100 | 92.6250 | 902.5000 | 11.2308 |
| 200 | 180.5000 | 855.0000 | 21.4615 |
| 400 | 342.0000 | 760.0000 | 52.6995 |
| 800 | 608.0000 | 570.0000 | 120.9046 |
| 1350, its last frame | 802.7500 | 142.5000 | 140.0000 |

In flight: 111 at 0.5 s, 210 at 1 s, 180 at 1.5 s (measured).

Square wall (measured): x 186.2150, 162.2150 and 129.2150 at 400, 800 and 1350 ms, all at 60. Leaning
wall: x and z 196.4409 and 8.5758, 207.8194 and 29.7071, 223.4647 and 58.7626 at the same ages.

The match picture in the open (measured): x 60, 108, 192, 288, 321 at the five ages, 399 at 2100 ms; 151 pieces
at 0.5 s, 286 at 1 s and at 1.5 s.

A match server's puff in the open (measured), x from its start, by age: 60 at 50 ms, 114 at 100, 204 at 200, 312 at
400, 348 at 800, 417 at 1950. Speed 1200, 1080, 840, 360, 60, 60. Size at the end of those frames 11,
21, 41, 81, 100, 100.

## 23

Measured in the reference's rules at 50 ms server frames. Distances are from the shooter's middle to the
body's middle, both on one flat floor. The campaign's nozzle is then 30 u nearer, 8 u to the side and
30 u above the body's origin. Time 0 is the first frame of the held trigger, which already
feeds the stream. The campaign's bodies were 32 wide and 56 tall (feet 24 below the origin). The match
rules put back their own box, 36 wide and 72 tall, eye 40 above the origin; the box has next to no part in the
answer, as only a point is reached. The campaign with that larger box differed by one reach at 64 u
and not at all at 200 and 400.

**Campaign, a living character:** no harm inside the first second at any distance.

| Distance | First reach, ms | Reaches in 1 s | Heat at 1 s | Alight and first harm, ms |
| --- | --- | --- | --- | --- |
| 64 | 400 | 6 | 30 | 1400 |
| 200 | 350 | 7 | 35 | 1350 |
| 400 | 400 | 6 | 30 | 1400 |

- The trigger was let go at 1 s, and what was in flight went on heating it. Then 2 a frame: 64, 66 and 64
  points lost by 3 s (measured).
- Near is not sooner: the stream passes 30 u over the origin of a body close by, and a young piece
  is too small to reach that far down (derived).
- Furthest set alight by a one-second burst: 840 u, at 1900 ms (measured, in steps of 20 u). Furthest
  reached at all by that burst: 1000 u, once, at 1350 ms. Held on, 950 u was alight at 2200 ms
  (measured).

**Campaign, the player as the body** (measured; chance decides the points, one seed):

| Distance | Alight and first harm, ms | Lost in 1 s | Lost in all |
| --- | --- | --- | --- |
| 64 | 400 | 6 | 15 |
| 200 | 350 | 6 | 15 |
| 400 | 400 | 6 | 15 |
| 1000, the furthest | 1350 | 0 | 6 |

**Match server** (measured; a shot in each of 20 frames, time counted from the start of the first):

| Distance | First harm, ms | Lost in 1 s | Lost by 3 s |
| --- | --- | --- | --- |
| 64 | 250 | 50 | 135 |
| 200 | 250 | 50 | 145 |
| 400 | 550 | 35 | 155 |
| 500, the furthest | 1850 | 0 | 70 |

At 510 u nothing (measured, in steps of 10 u).

## 24

The tests of the stream, run through the drawing part, so joining is on (read):

- Range: held 3 s at 10 ms frames, the furthest piece is between 600 and 900 u; there is one stream; the
  picture has three ribbons and between 5 and 120 separate flames.
- Frame rate: held 2 s at 8 ms and at 25 ms, the furthest pieces differ by less than 80 u.
- A wall at 250 u: after 2 s the furthest is at most 260, and more than five pieces are at 60 u/s or less.
- Idling for 0.5 s: nothing past 150 u, no separate flames, one light, blue without red. One frame of
  burning later there is one stream and no light.
- Letting go after 1 s: 100 ms later flames are still shown; 2 s after that nothing is left, streams
  included.
- A match's picture: after 150 ms further out than the campaign's; after 2 s at least 150 u short of it; at a
  wall at 200 u, after 1 s some piece flies back (x of its direction under −0.9).

The tests of the campaign's reach, in 50 ms frames (read):

- The player's gun on a character at 200 u: alight after 1000 to 1800 ms, and the player not alight.
- A character at 200 u behind a wall: not alight in 3 s. The character that carries such a gun, in the
  open at 200 u: not alight in 3 s, heat 0.
- A character's gun on the player at 300 u: alight within 700 ms, the blame that character's. At 2200 u:
  never in 3 s.
- A burning creature at 70 u: the player alight within 1200 ms.

The tests of the match server (read):

- At 200 u hurt within 8 frames, health 100 to 90, no velocity, held in its step, alight for 2000
  ms. At 700 u unhurt in 80 frames.
- Six shots make three puffs, the oldest 61 in size; still some 36 frames later and none 42 frames later.
- Moved away, a lit body loses 20 to 25 more in 3 s and then nothing; the shooter is remembered as
  the attacker.
- A teammate is hurt only with friendly fire. One protected after a spawn is unhurt and not alight.
- A body behind a wall is unhurt in 30 frames.
- Looking 85 degrees down and firing hurts the shooter within 2 frames; looking ahead does not in 10.

Beside those tests, recorded results of whole matches and levels would show a change in the match
server's bits; which of them have fire in them is open.

## 25

Faults and limits, and whether a test would notice if ours did better (read unless marked):

- **A pause is filled with fire** (question 3; measured). The campaign's server meets it in short bursts,
  and a breath in bursts pauses for 800 ms, less than its pieces live. No test looks at it. Better: a
  nozzle not told for a frame has let go. It changes who is reached for breaths, a little.
- **The unswept rest.** In the campaign a piece is shown and judged up to 20 ms of flight, 19 u at full
  speed, past a wall before the sweep turns it. On the server's 50 ms frames only pieces born in the last 20 ms
  are in that state, so within 19 u of the nozzle (derived).
- **A leak through thin walls follows from it.** A line that begins inside a wall and leaves by the far side
  counts as clear, since the reference looks only at how far the line got and not at whether it began in
  solid (measured with a line from the middle of a wall 16 u thick). So a nozzle close to a thin wall
  can heat a body right behind it, within 24 u of the piece. No such case was found in play; it
  was not searched for. No test looks at it. Better: refuse a line that begins in solid, and sweep every
  piece every frame. The wall test allows 10 u past a wall, so sweeping passes
  it; places at a wall would move by a few u from question 21.
- **Slowing and pushing in lumps** of over 50 ms make speed depend a little on the frame (question 5). The
  frame rate test allows 80 u. A smooth law passes every test but will not give the table
  of 21 digit for digit.
- **Piece count by frame**: 200 against 220 a second (question 2). No test.
- **Place and time disagree when no piece left last frame**: the times are filled from the newest birth but
  the places from the last told frame. It shows only when frames are shorter than the spacing, or for
  weak nozzles. No test.
- **The idling flame's rise adds up by step** (question 6). No test reads its height.
- **Harm by server frame**: 2 a frame, 5 a frame and the player's chance would all double at twice the
  frame rate. They are the game's rules rather than the stream's. The tests run 50 ms frames only.
- **The match server slows and grows by frame** and always moves 0.05 s. The test asserts the exact size
  61 after six 50 ms frames, so a law by time must give 10 u for each 50 ms.
- **One point of a body is reached**, not its box, so a close body is passed over by a young stream
  (question 23). Judging the nearest point of the box would light a body at 64 u much sooner. The test at
  200 u wants no less than 1000 ms, which the 11 reaches give by themselves.
- **The clear line stops at other bodies**, so a crowd shields. No test.
- **A match picture's piece caught in solid takes every older one with it.** No test.
- **Corners**: no leak was seen or looked for with a measurement. A piece can stand still in one for life,
  still burning. Open.
