# shooterbots-way-finding: answers

Conventions: "the reference" is what was read. Lengths are game units, angles degrees, times
milliseconds unless said. "He" is the player looked for. His origin is 24 above his soles. "Cost" is
in units of level walking: a cost of 60 is as dear as 60 units walked. "Measured" facts come from
the reference built optimised and run on one core of a cloud machine over the shipped campaign
levels. Where a number is only a habit of that game this is said.

## 1

- Handed in: the level's rules and state as they stand now, a memory of places that the caller
  keeps for each bot and level, which player is asked for, and the goal. His origin, his health and
  whether he stands on ground or swims are taken from the state of play, not handed in. (read)
- The goal is always a box. Three things may be added to it: a trigger entity whose true shape he
  must touch, a switch he must be able to see from the place he comes to, or nothing. For a point
  the callers hand in a small box about it (see 25). (read)
- The body is fixed, not handed in: 36 wide and deep, 72 tall standing, 48 tall stooped, with a
  round foot (the sweep is of a capsule). Only the trigger test uses the size the player has at that
  moment. (read)
- Health counts in one way: under 60 of 100 he is "weak" (see 14). (read)
- Limits: at most 400,000 places looked at in one search, in practice never met. The search for
  cover also has a greatest cost (420 in the only caller). There is no limit on time. (read)
- Nothing else can be allowed or forbidden by the caller. All kinds of leg are always on. (read)

## 2

- A list of points from where he is to the goal, his own place first. Each point has: his origin
  when standing there, the kind of move that brings him there from the point before, whether it goes
  deep down close by, whether something on the floor there is set off by a step (then he must go to
  the very spot), whether it lies in line with a gap he only just fits (the very spot too), and for
  a climb the horizontal direction into the ladder. (read)
- Costs are not handed back, nor is what must be opened or broken on the way (see 23). The last
  point's "deep beside" mark is not to be trusted: that place was never looked round from. (read)
- No way: an empty list, nothing more. (read)
- What shuts it off is not worked out as an answer. While looking round, each entity that stopped a
  sideways sweep is noted with the last spot the body met it at, for all searches of that memory
  together. It is a list of suspects for a person who reads a lab's print, neither complete (what
  stops an upward or downward sweep is not in it) nor sorted by what matters. No code acts on it. (read)
- What the bot does on an empty answer: he tries each switch he can get to, the nearest first, then
  hunts whoever is left of the enemy, and asks again. A shared version that really named the barrier
  would be better than the reference. (derived)

## 3

- A found way is kept for as long as it can be followed. It is never asked for again only because
  time has passed. (read)
- It is asked for anew when: it is used up, the goal's middle has moved more than 48, he has strayed
  more than 72 across the ground from the point he goes to (232 for a leap over a gap), the point is
  more than 44 above him while he stands on ground (not for a climb or a swim), he has come down from
  a deep leap (he goes on from where he landed, not from where he aimed), he fell off a ladder and
  stands more than 14 aside of its foot, or he slipped past the rungs of one onto a ledge more than 44
  from both ends. (read)
- In the air he keeps the way he has, whatever else says otherwise, unless the goal is another one.
  On a ladder he keeps it even then. (read)
- An empty answer is asked again after 1000, then 2000, 4000, 8000 and at the most 16,000, since
  looking everywhere is the dearest search there is. One found way sets this back. (read)
- Stuck: when he has not got 24 away from one spot (height does not count, except on ladders and in
  water, for a hop is no headway) for 2000 he hops, 400 later he steps aside to a side by the dice,
  900 after the hop he throws the way away and has every place within 160 of him felt out anew. If
  the sidestep freed him, the same is done at once: else he goes back to the very spot he stuck at. (read)
- A door that stands open in his path: the places within 160 of it are felt out anew and the way
  thrown away, at most once in 500. (read)

## 4

- The nearest place out of sight of a set of eyes: any place may be the goal, no guess of what is
  left, cost at most 420. The weak never take a hurting fall for it, not even when there is no other
  place. (read)
- The nearest place that sees a mark (something that blows a wall down when shot): any place whose
  distance from eye to mark lies between a least and a most, no limit of cost. The caller asks first
  for 220 to 450, and with no such place for 220 to any distance. (read)
- Whether one who is under water would come to air by swimming straight up from where he is: no
  search, one test (17). (read)
- Whether something can be got at all, for giving up on it: the caller asks for the way and counts
  its points. More than 80 points (250 when badly hurt) is "too far for a thing lying about", and so
  is any way with a climb up a ladder in it, unless he is near death. (read)

## 5

- A place is come to from another place, never from a bare point: the body goes up, across to the
  next grid spot, and down until floor. Down goes at most 360 below the place he came from, or 1024
  where there is water to fall into. (read)
- The start is where he is now. If he is in the air it is the floor within 360 under him, if he is
  in water it is the top of the water over him when he can rise to it. (read)
- Slope, by how far the floor's normal points up: 0.7 or more is stood on, 0.3 to 0.7 is slid down,
  under 0.3 is no floor. Between 0.7 and 0.8 it is stood on but dear (20),
  and not at all when it lies more than 64 lower, for it would throw him aside. A floor flagged slippery,
  such as a banister's top, is no place. (read)
- No place: the body does not fit even stooped, no floor in reach, or the box round the body's move
  meets a field that does 50 or more harm at a touch and is on just now. A field that is off marks
  the place doubtful. A weaker field is left to the feet, which wait before it (29). (read)
- Lava and slime are not known to the search. A floor under lava is a place there, four times as
  dear like any floor under a liquid. In that game's levels killing fields lie over such pits. A
  shared version must refuse them. (read, derived)
- A brink is no reason to refuse a place, only to charge for it. (read)
- Standing is tried first, stooped second, both with a step's rise. See 10 to 13 for the order of
  the other ways. (read)

## 6

- The same place: the same cell of 12 by 12 across and of 9 in height, each counted from the nearest
  multiple. So the kept note that says a step's height is off by half: it is half a step of 18. (read)
- What is kept is where the body came to the first time that cell was met: the grid's middle across
  (the sweep aims at it) and the floor's true height. Later comers from elsewhere are taken to that
  same spot. A few places are not on the grid's middle: his start, the floor beside a ladder's top,
  the spot on an edge to let himself down from, and places along a gap (below). (read)
- In a gap hardly wider than the body no grid spot may fit. Two answers: (read)
  - A place from which nothing at all leads on tries 12 straight ahead on each of the four axes from
    where it is, not from the grid. This serves one who already stands in such a gap.
  - When a whole search has ended with nothing and fewer than 120 places were reached, he is taken to
    be shut in. From every one of those places he tries 2, 4 and 6 to either side and then straight
    on for up to 8 cells. It is taken only where the grid's own row does not get through and he can
    step back to that row on the far side. Then the search is run once more.
- Diagonal cells are 17 apart, straight ones 12. (derived)

## 7

- Kept for each place: where it is, its legs with their costs, and marks for steep, deep beside,
  afloat, narrow, not yet looked round from, and height not certain. All of it stays for the whole
  level, between searches, for one bot. (read)
- Legs are worked out only when a search gets to the place, so a level is felt out bit by bit. (read)
- Doubtful is a place where a sweep, while looking round from it, met an entity instead of the level
  itself, or came by a harmful field. When a new search begins and more than 1000 has gone since the
  last time, all doubtful places lose their legs. They are looked round from again only when a search
  gets there. (read)
- Moved things: at the start of every search the box and the angles of every solid entity are held
  against those of the search before. Moved by 1 or more, or turned by 0.05 or more, it has the
  places within 48 of its box forgotten, both where it was and where it is. Doors are not in this,
  since they are left out of the sweeps. (read)
- A forgotten place keeps its number and cell, and takes its new height from the next one that comes
  to it: this is how a lift's floor is known at the bottom and later at the top. (read)
- The memory is not part of a saved game. It is felt out again after a load. (read)

## 8

- No search is spread over frames. The first search of a new level is one long step. (read)
- A whole level, from the player's start with a goal that is not there, first time and again with the
  memory filled: (measured)

| Level | places | legs | first | again |
| --- | --- | --- | --- | --- |
| escape1 | 242 (he is shut in a cell) | 1,755 | 15 ms | 0.2 ms |
| village1 | 925 | 6,740 | 85 ms | 0.4 ms |
| castle | 4,573 | 34,264 | 332 ms | 1.1 ms |
| xlabs | 8,500 | 64,241 | 642 ms | 2.3 ms |
| sfm | 16,749 | 126,326 | 714 ms | 5 ms |
| dam | 49,940 | 301,560 | 7,113 ms | 17 ms |

- These are the parts reached from the start before any switch is pressed, so later parts of a level
  add more. A way to a place chosen at random with the memory filled took 0.3 ms on average in
  castle, 1.9 ms in sfm (worst 6 ms) and 7.5 ms in dam (worst 25 ms). (measured)
- About 40 to 90 microseconds go to looking round from one place. Open country with cliffs costs
  most (dam: 140), for each spot at an edge tries leaps and long drops. (derived)
- Legs by kind over dam: 219,000 walked, 82,000 falls, 1,200 jumps, 68 leaps, and under 20 of each of
  the rest. Over sfm: 123,000 walked, 570 stooped, 820 jumps, 1,450 falls, 120 leaps. (measured)

## 9

- Every leg is proved by sweeping the body along straight parts. The player's real move is never
  played, for any kind. (read)
- Only the leap off an edge to a floor far below has a formula, for how far he has fallen at a given
  distance, and even there one straight sweep goes from the top of the jump to that point. (read)
- It holds since each kind has a margin below what the body can really do (12, 13), and since the
  feet repeat what fails. Playing the real move, as row M77df asks, would be new. (derived)

## 10

- One stride goes to the next grid spot: eight directions round the place, 12 or 17 long. One who
  does not stand on his cell's middle also has that middle as a ninth. (read)
- A stride is up 18, across, and down to the floor. Stairs, slopes and kerbs need nothing more. The
  step up is taken before the move even on the flat. (read)
- Coming down up to 18 lower is still walking. Lower than that is a fall (14). (read)
- Off a brink he is kept by cost: a place is "deep beside" when any of its eight neighbours has no
  floor or one more than 64 lower, or slopes away too steeply to stand. The wider look is 36 out on
  the four axes. (read)
- The feet do more than the cost: 0.6 of full speed at such a point, and never a step (30 ahead)
  over a drop of more than 230, unless the way itself goes down there. (read)

## 11

- Tried where standing does not fit with a step's rise, for that one stride. First with a rise of 1
  only, since under a beam there is no room to be lifted a step, then with 18. (read)
- Getting in and out costs nothing and is not proved. Every stooped stride is a leg of its own kind,
  so a passage is many of them. (read)
- The feet hold the stoop key through the point he goes to when either it or one of the two before
  it is stooped, so he does not rise with his back still under the beam. Hopping up into a low place
  he holds it already for the point after. (read)

## 12

- Up to 56 above where he stands, though the bare jump gives 45.6 (270 up a second against a pull of
  800): the step he gets in the air gives the rest. (read, derived)
- Two forms. To the neighbour cell, when neither walking nor stooping gets there: up 56 straight over
  him, across, down, first standing and then stooped. And from an edge, onto something further off
  such as the next crate of a stack: 2 to 4 cells away and no more than 48, landing from level with
  him to 56 higher, standing only, the first floor met is taken. (read)
- Overhead he needs the whole 56 free over his own place in the second form. In the first the sweep up
  may end lower, and the leg stands where he then clears it. (read)
- Never from a steep place or out of water in the second form. No run-up is asked for. (read)
- Landing where there is no floor under the middle 16 by 16 of him costs 150 more: he would slide
  off a corner. Before this he tried such a corner for ever. (read)

## 13

- Reach is not worked out: it is a fixed 176 at the running speed with the sprint key held (352 a
  second for that game). (read)
- Tried in a direction where the neighbour spot is more than 18 lower, too steep, or can not be come
  to at all, in the eight directions. Not from water, nor from steep floor. (read)
- Run-up: 60 behind him, straight back, must be walkable within a step's height and not steep. Only
  its end is felt, by one sweep. (read)
- The arc is one box: up 56 over him, then level for as far as it is free up to 176. Then the grid
  spots under that line are tried from 2 cells out, each with a sweep down. (read)
- It lands on floor from 18 lower to 18 higher that can be stood on. He aims for the second good
  spot in a row, not the first, so as not to land on the edge. (read)
- What lies higher is a jump (12), what lies lower is a drop, a stride off (19) or a deep leap (14).
  (read)

## 14

- A fall is the common stride whose floor is more than 18 lower: at most 360, or 1024 into water. He
  steps off and comes down on the neighbour spot, so the wall under him must be sheer. (read)
- More than 230 is taken to hurt, unless into water. The true start of harm there is about 242, then
  10, 15 past 300, 25 past 362, 50 past 419, and death past 481. So the greatest fall searched for
  costs at most 15 of 100, and the search needs only one sort of hurting fall. (read, derived)
- The weak (health under 60) are searched for without such falls first. Only when that finds nothing
  is it done again with them. A ladder down and a fall into water never count as hurting. (read)
- The leap off an edge to a floor far below: tried where the neighbour spot is more than 64 lower.
  He jumps with no run, taken to fly at 160 a second. The floor must be 64 to 230 below him and at
  most 190 away, level to within a normal of 0.8, and two grid spots in a row must agree within 9 in
  height, so that he has room for both feet. (read)
- Its reason: a floor below that begins further out than the cell beside the wall. (read)

## 15

- A ladder is a surface flag of the level's faces. Nothing marks where it begins or ends. (read)
- Up: on the four axes only, where the plain ways do not get through and the face within 12 ahead is
  a ladder's. The body is swept up along it in rungs of 16, at most 63 of them (about 1000). At each
  rung he tries to get off: 24 straight over the top, and 48 to either side. A floor within 34 under
  that spot counts when it is 18 or more above the last one found. (read)
- The first way off over the top ends the look. Floors to the side are legs too, each its own. When
  his head meets a roof that height is tried last: hatches open to a side. (read)
- Down: on the four axes, wherever no plain level stride leads. He must hang free over the edge from
  15 to 36 out (tried each 3), with rungs behind him 60 under the edge and again 60 over the foot,
  nothing between, and floor he can stand on at the bottom, more than 60 down and at most 1024. (read)
- Shafts may be a few units wider than he is, so along the edge the spot is looked for to the unit,
  6 to each side, and the middle of those that serve is made a place of its own. (read)
- Jumping off a ladder is no leg, nor is getting on one from the side or in the air. Ladders not
  along an axis are not found by either look. (read)
- Its foot in water works: he swims to it and climbs. (read)

## 16

- Yes. A steep floor is a place marked steep, and coming to it is a fall. From it only strides that
  end at least 1 lower are taken, no leaps, and no jumps to things further off. (read)
- It is felt like walking, by the grid. How fast or whereto he really slides is not asked. The feet
  hold him over the next point as they would in the air. (read)
- A steep place beside level ground makes that ground "deep beside", since he would slide off. (read)

## 17

- In: he comes down on water where a floor is more than 26 under his origin when it is measured from
  the water's top, about 50 of water. Shallower is waded, as walking. (read)
- Afloat: his origin is 14 under the top. There he moves by the common strides, twice as dear. (read)
- Under water there is no grid in height. From afloat one leg goes straight down to the floor, up to
  480, four times as dear as its length. On the bottom he goes as on land, four times as dear for
  each leg. From the bottom two ways lead up: straight to the air over him, and beside a wall (on the
  four axes) up in cells of 12 to the first spot where he can go on over it, such as a sluice. (read)
  So "felt out in height" in the kept note means this look along walls, no more. (derived)
- Air is not in the search: no length of dive is refused. The cost makes him prefer dry ways and
  short dives. The feet guard him: after 4000 under water he goes straight up if there is air over
  him, and stops moving on till he has had it. That game gives 12 s. A longer drowned passage could
  kill him. All 22 levels were played to their ends without that. (derived)
- Out at a bank: the common step of 18 and jump of 56 from where he floats. No leap from water. (read)
- Currents are not known. Harmful liquids: see 5. (read)

## 18

- All of it is the caller's business. The search takes a lift as it stands now: level with a floor
  it is walked onto, and no leg goes with it. (read)
- The plan of a level says "stand on this lift", "be carried to there", and he asks for a new way at
  the end. The memory of places near it is then forgotten as in 7. (read)
- Teleporters and pushing fields are not known at all. (read)

## 19

- A stride off a perch: from something too narrow for a run, such as a railing, over a gap to a floor
  lower than it. Up to 72 out and 80 down, and at least half as far down as out. The body is swept
  level, then down. Tried where the neighbour spot is more than 80 lower. (read)
- Squeezing through: see 6. (read)
- The corner he can only leap out of is no leg. It is a rescue of the feet: with no way found at
  least twice in a row and stuck, he jumps again and again in a direction by the dice, 200 with the
  key down and 200 up. (read)
- Tilting boards are no leg either. A tilted thing turned from before is felt anew by 7. For a board
  to be shot, the aim is a point where the line really meets it, for a tilted board fills only part
  of its box. (read)

## 20

Each leg, before extra charges. "Length" is across the ground. (read)

| Leg | Cost |
| --- | --- |
| walk | length |
| walk onto a slope with a normal under 0.8 | 12 times length |
| stooped | 3 times length |
| slide or fall | length + 40 + depth |
| fall over 230 onto dry floor | the same + 300 |
| jump | length + 60 |
| leap over a gap | free line found (up to 176) + 150 |
| deep leap | depth + 150 |
| stride off a perch | length + 40 + depth |
| ladder up | 2 times height |
| ladder down | depth + 12 |
| afloat | 2 times length |
| dive | 4 times depth |
| rise, or up beside a wall | height |

Extra: (read)

- 6 on every leg of a place that has fewer than eight walked ways out (a wall beside), 24 instead when
  it goes deep down beside, and 12 more when it does so only within 36. The first two are not for one afloat.
- All legs from a place under water: times 4, after the above.
- A leg whose end or middle treads within 22 of a floor plate that a step sets off: 600. Within 44:
  20.
- A landing with nothing under his middle: 150.

Doors, breakable things and doubtful places cost nothing extra. Being seen does not count. (read)

What each was for: (derived, from the lessons written while levels were played)

- Beside walls: he scraped along them, and caught on frames. Beside a brink: he ran off it on a turn.
- The slope charge: one step aside on such a slope sets him sliding into what lies below.
- The plate charge at the middle of a leg: he kept off a plate at both ends and crossed its corner,
  and the saw it set off killed him from full health.
- The landing charge: a crate's corner tried for ever.
- The slope and the hurting fall: he took them to save a few steps when a stair was near.
- The stoop and jump: without a charge he hops along instead of walking round.

No number was fitted by measurement. They were set by hand and changed when a level stopped. (derived)

## 21

- Cheapest first with a guess of what is left: the straight line in space from the place to the
  middle of the goal's box, times 1. For cover and sight the guess is 0. (read)
- The guess can be too high: near a large box its middle is further than its side, and a stair gives
  18 of height for 12 walked. So the way found is not always the cheapest. No harm from it was seen. (derived)
- Of two as good the one whose place was made first comes first. Places are numbered as they are
  found, and directions are tried in a fixed order, so the same past gives the same way. The way can
  differ with what was asked before. (read)
- A place is taken again when a cheaper way to it is found. The goal is judged when a place is taken
  off the queue, not when it is put on. (read)

## 22

Needed of any level: (read)

- A sweep of the player's body between two points, with: how far it got, whether it began inside
  something, the floor's normal, the surface's flags (ladder, slippery), and which entity it met.
- A line without a body, against chosen contents (level only, what stops shots, water).
- What liquid a point is in, and where its top is. The top is found by a line up to the first roof
  and one down again to the water.
- Whether the body touches an entity's true shape.
- For each entity: its box and angles now, whether it is solid now.
- Left out of all sweeps: other players and characters, doors that open to him, what his shots or
  his touch breaks. Player-only walls count as walls.

Only that game's: how a door says it is locked, that an unseen use area may lie against a door, the
kinds of breakable, floor buttons pressed by a step, harmful fields and their strength, the clip
flags, and health out of 100. (read)

## 23

- A door is open to him, and left out, when it is not locked and does not already stand open. A door
  that waits for a name to be called is shut to him, unless an unseen use area that calls it lies
  within 16 of it. One locked for good is a wall. Of two leaves of one doorway one that opens is
  enough. A key counts as no hindrance: his plan has him fetch it first. (read)
- A door that stands open is a wall where it now stands: its leaf may bar a side passage. (read)
- A door on its way still counts as left out. (read)
- Breakable: left out when any shot, or a touch, breaks it. What only an explosion brings down is a
  wall. Glass and gratings are no kinds of their own. Broken things are gone from the level. (read)
- A switch is never assumed to be pressed: what it opens is shut until it is. (read)
- The way says nothing of any of this. The feet find it out: each moment they sweep the body 56 ahead
  along the way (up on a ladder, down where the way goes down through something), and what they meet
  is used when it is a door and shot when it breaks. (read)
- For the feet: with a door he waits still until it is open, 80 clear of its swing, and he lets the
  use key go between two presses. A door that stays shut for 4000 under his hand sends him to look
  for a switch. (read)
- A shared search would do better to mark the leg with the entity in it. (derived)

## 24

- They shut nothing. Friend, enemy and dead are all left out, and none makes a place doubtful. (read)
- The feet deal with them: enemies are fought, and for the rest the stuck remedy of 3. (read)

## 25

- The goal's box is met by his standing box (18 to each side, 48 up, 24 down), edges included, at the
  place, or anywhere on the upright part of the leg that brings him there: over the landing for a
  fall, over the foot for a climb or a swim. A trigger halfway up a ladder is so come to by climbing
  past it. (read)
- A box, for a point: 8 to each side and 8 up and down. For "right on it" the box is given a width of
  less than nothing, 12 inward from each side, so that only a body whose middle is within 6 meets
  it. The box test must bear a low side greater than its high side. (read)
- A trigger: also its true shape, by the body at the place and at each 24 of that upright part. (read)
- A switch: its box made 40 larger all round, and from 36 over his origin a line to the middle of the
  box must be free or meet the switch itself first. If no place does, the same is asked again without
  sight. Without this he stood behind the wall that the switch is on the other side of. (read)
- To take a thing lying about: 20 to each side on the one axis, 18 on the other, and in height a box
  turned inside out too, its low side 14 and its high side 10 over the thing's origin. So his origin
  must be within 34 of it in height, a little less than the game's own reach. (read)

## 26

- Nobody sees: from each watcher's eyes, two lines, to 36 over the place's origin and 20 to either
  side of it, square to the line of sight. All of them must meet the level or a solid thing. One line
  to the middle let his shoulders show. (read)
- Watchers: every living enemy within 3000 whose head he sees from where he is at that moment. (read)
- Sees this: one line from 36 over the place to the mark, free or meeting the mark's entity first. (read)
- How many places: as many as lie within the greatest cost, one at a time in order of cost, so the
  first that serves is the nearest. There is no other choice among them, such as better cover. (read)
- Sight is tested only at places taken from the queue. With many watchers this is most of the work.
  (derived)

## 27

What a game hands in, or could. The values are that game's. (read, derived)

| What | Value there |
| --- | --- |
| Body, half across | 18 |
| Body, below and above the origin | 24, and 48 standing or 24 stooped |
| Eyes over the origin | 40 standing, 16 stooped (36 is used for sight) |
| Pull | 800 a second a second |
| Upward speed of a jump | 270 a second |
| Rest between two jumps | 850 from one to the next (the feet stand still for the first 550, then keep asking) |
| Run, sprint, stooped | 256, 352, 80 a second |
| Step | 18 |
| Least normal to stand on | 0.7 |
| Fall that begins to hurt, and that kills | 242, 481 |
| Air | 12 s |
| Deepest fall looked for | 360, 1024 into water |
| Highest thing jumped onto | 56 |
| Widest gap leapt | 176 at a sprint |
| Greatest harm of a field walked through | under 50 |
| Weak below | 60 |

All the rest (cells, rungs, charges) could follow from these or stay the search's own. (derived)

## 28

Two test levels, both passages 128 wide along one axis, with him at one end unless
said. (read)

The first passage has a step of 16, a ledge of 52 with a drop behind it, a beam 52 over the floor, a
door, boards to break and a cliff of 240 with a ladder on its face.

- The way to the cliff's top has walking, a jump, a fall, stooping and a climb in it, begins at his
  own place and ends over 200 high. Asked for again it is as long and only one place is felt out.
- From each of 17 spots 1 to 17 past the ledge's edge there is a way to the floor beyond.
- With the door locked for good, or boards that no gun breaks, there is a way of more than 10 points
  up to them and none to the top.
- From the cliff's top the way to its foot has a climb down and no fall, and he plays it within 20 s
  with no health lost.
- Between two blocks that leave him a unit in all, his way is more than 8 points and keeps his exact
  line until he is clear of them. In 3 s he is out.
- A pool 90 deep behind the ledge: across it the way swims and ends afloat, for its floor it dives,
  and with no water the same way has no swimming.
- A floor plate 30 by 16: every point of the way past it keeps 22 from its edges, and walking past
  sets off nothing.
- Before a field that does 40 he waits as long as it is on, and passes with no health lost once off.
- Seen from high over the start, the cover from the ledge is down behind it, and within a cost of 20
  there is none.
- A thing that lies in the air out of reach is given up once, and he goes on.

The second has walls round floors made for each test.

- A gap of 96, 900 deep: the way has a leap in it, and he is over within 20 s.
- A flooded shaft 200 deep with a drowned passage 60 down on its far side: he gets to the bottom,
  then from there up into the passage, 20 s for each.
- A killing field over half the passage is walked round with health still 100. Over all of it there
  is no way, and there is one when it starts off.
- A trigger halfway up a ladder's way (150 to 170 of 300) is set off by the climb.
- A crate 60 by 57 and 48 high: the jump comes down within 8 of its edges, and he gets to stand on it.
- A gap 40 wide whose middle lies between two rows of the grid: he slips through and is out in 20 s.
- A window's sill 16 thick over a drop of 302: at rest on it, with only the edge of him on the wall,
  he steps off and gets to a place 400 further on within 4.5 s, so without getting stuck first.
- In either level, a locked door is opened after he is shut off from the goal: by a switch behind him,
  by a place that unlocks it, or by shooting the bar that holds it. All within 40 to 60 s.
- A grate under the beam, met stooped, is broken and gone through.

What the 88 recorded runs rely on beside this: that nothing in a search uses chance or the clock,
that the start may be anywhere (mid-air, on a rung, between cells), and that a search with the memory
filled is cheap enough to be asked in any frame. Any change moves the recorded runs, so they are
recorded anew. That each still ends at its exit is what counts. (derived)

## 29

What follows belongs to the kinds of leg. (read)

- A point is reached within 12 across and 30 in height. A plate or trap beside it: 5. A narrow gap
  or a ladder's lip: 1.5. Between one jump and the next: 4, so that he does not jump from a brink.
- Walking, it is also passed when he is within 24 of it and nearer to the next than it is itself.
- A jump's landing is reached only standing, and not more than 8 under it. Carried on past it along
  the way he does not turn back.
- A jump up: he slows until he moves at most 6 a second for each unit beyond 20 from the landing,
  sideways motion under 60 a second, and jumps when he has that speed or when the floor is about to
  end under him.
- A leap over a gap: within the next five points he makes for the run-up at once, not for the last
  points on this side. He goes 56 back from the edge, gets within 8 of the line and under 40 a second
  across it, runs with sprint and jumps 6 before the edge point or when the floor ends under his next
  step. Already running at 200 along the line he needs no going back. After 1500 of backing he runs
  anyway. The leap counts as made when he stands within 12 of the far point along the line, or past.
- A deep leap needs no run: within 12 of the edge point, drifting under 40 a second, he jumps, and
  steers in the air so as to come down over the point.
- A fall: slowly over the edge, and in the air he brakes over the landing.
- Up a ladder: he looks 60 up, presses into the face and steers aside up to 8 to keep in its middle.
  He gets off when he is within 1 under the floor he goes to. To a floor at the side he climbs up to
  24 higher first, since the way over is a gap. No fighting or stepping aside meanwhile.
- Down one: to the lip exactly, back turned within 5 degrees, then backwards at 0.4 speed, and in the
  air pressed to the rungs. On the last part he lets go when the way is a fall.
- Before a field that hurts now or did in the last 1200, on one of the next 8 points, he waits, but at
  most 15 s. One that never ends he runs through.
- Sideways speed is damped all the time (0.3 of it steered against), or he misses turns by a cell.

What belongs with the search if only a part can be shared: the distances of being there, the run-up,
the lip and the ladder's sides. (derived)

## 30

Read as faults or limits by the one who worked on it. (derived)

- The first look round a large open level takes seconds in one frame (dam: 7 s). Spread it over
  frames, or feel out the level before play. All levels but that one stay under a second.
- An impossible goal costs a look at everything. Remembering which places hang together would answer
  it at once.
- The memory is one bot's. Several bots could share one, as nearly all in it is the level's.
- The grid's cell of 12 is a third of the body: it finds nearly every way and makes some ten times
  the places that corridors need. Larger cells in open floor would do.
- Lava and slime, currents, teleporters, pushes and lifts are not known.
- Air is not counted for a dive.
- No leg off or onto a ladder but at its ends, and ladders only along the axes.
- A gap's reach is a fixed number for one speed, and its arc a box 56 high: it refuses leaps under a
  low roof that a body could make, and leaps to lower floors only in narrow bands of depth (19, 14).
  An arc from the game's own pull and speed would make one kind of leg out of the leap, the deep
  leap, the stride off and the jump to a crate.
- The narrow gap is tried only when everything else fails and he is shut in. A short way through a
  narrow gap is never found when a long way round exists.
- The two-search rule for the weak is all or nothing. A charge that rises with the health lost would
  do in one search.
- Shut doors and boards are free. A way through three doors is taken for one a step longer without.
- Brink charges look at depth only, not at what lies below.
- What shuts a way off is not answered (2).
- The guess (21) is not a lower bound. The distance to the goal's box, not its middle, would be.
- Forgetting goes by walking over all places for each moved thing. With many movers that adds up.
- Which places are doubtful is judged by any entity met, so a crate that never moves is felt anew
  each second in which a search is asked for.

## 31

What a door's own key says in the map file, in single player and in multiplayer alike:

- "-1": locked for good. No hand opens it, whether or not anything has its name as a target. (read)
- "0": no lock at all, and the rule of names is not asked. A door with "0" opens to a hand even when a
  switch has its name as its target. (read) One door in the retail maps is so, on escape1. (measured)
- No key given: not the same as "0". Only here does the rule of names decide: shut to a hand when
  something counts as calling it, else open. (read)
- Above 0: the number of a thing he must hold. (read) No door on any retail map has one. (measured)
- Names are matched without regard to upper and lower case. (read)

## 32

Multiplayer follows the same rule for hinged and for sliding doors. A name by itself shuts no door
there either: what shuts it is another entity that has the name as its target, with the same two
kinds left out. (read) On the retail multiplayer maps: five hinged doors have a name that nothing
counted calls, and open to a hand (four on mp_assault, one on mp_beach); two sliding doors on mp_sub
are called, and are shut to it; three on mp_destruction have no name. (measured)
