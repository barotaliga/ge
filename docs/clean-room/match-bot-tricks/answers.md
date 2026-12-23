# match-bot-tricks: answers

Round 1 (questions 1 to 31). Units: u is a world unit, ms and s are game time. "Route time" is the bot
map's own, in hundredths of a second. A "server frame" is 50 ms, and every bot thinks once in each.
"The game" is the reference's own game.

How a number came about: (tuned) stands only where the notes of that work tell of a match that went wrong
without it, and what went wrong is said. (chosen) means set by judgement, with no record of a
comparison. Where neither is said, take it as chosen. What a chosen number is for is my reading of
it, marked (derived), unless marked (read).

Maps are called A to H. They were played six a side for 1900 s at most, in a release build on 4 cores.
Each run also plays a small test level of 15 areas for 1854 s, whose share cannot be taken out of the
counts of throws and choices; where that matters it is said.

Areas: A 19243, B 13593, C 23499, D 24923, E 38355, F 24017, G 45069, H 21030. (measured)

What the game's callers rely on, before all else (read):
- Same inputs give the same match, to the bit. All bots of a match draw from ONE stream of chance, in
  seat order, and only when a draw is needed (list in question 29). A shared part that draws once more,
  once less or in another order changes every match after it. So the shared parts should take the
  stream from the game and say when they draw.
- Among equals the first one met wins everywhere: a later one must be strictly better.
- Recording why a bot decided must change nothing, draws included.

## 1

- Five sorts: (read)
  - A wall that breaks and has no health of its own, or whose flags say that only a blast, or only the
    laid charge, harms it: may go.
  - A wall that any shot breaks (a pane, a crate): left out. The bot shoots its way through, see 25.
  - A block a level script moves: may go when its flag says that it stops a body, else left out.
  - A plain static block: may go when it bears a script's name or a target name, because then something
    may take it away or bring it in. One with neither is a plain wall.
  - A door that opens by hand or touch: a door as always, never shuts ground.
- Two exceptions among static blocks: (read)
  - One no higher than 24 u is plain ground. It is a plinth under a flag; bots must step on it. (read;
    chosen)
  - One that starts absent and is brought in by a wall's going is plain ground from the start: the
    ruins, often the only floor there afterwards. (read)
- A thing that hurts whoever touches it, and that a wall which may go sets off, is taken out before the
  build: the barbs of a wire wall last no longer than the wall. (read) Such a
  wire before one goal of map H is what the notes tell of. (read)
- To the builder every wall that may go is declared a DOOR. So it is neither solid nor nothing: its
  volume, widened by the body, is cut out as areas that carry the builder's "mover" mark. (read)
- A block that a script moves is put in once more at each place any of the level's scripts sends it to,
  because the hole it leaves and the place it goes to must both be ground of their own. A place equal
  to where it stands is skipped. Each copy gets a model number of its own, and one that can be told
  apart where two copies overlap, since the builder joins the bits of the two numbers there. (read)
- What is needed of each wall before the build: its class, flags, health, script name, target name,
  the name it sets off, its model's height, its place, and the places scripts send it to. Two scripts
  are read, one for each kind of match, and joined, so that one bot map serves both kinds. (read)
- It is all done on the map file's bytes: the text of the things and the list of brush models are
  written anew at the file's end, before the builder reads it. (read)
- Only that game's: the sorts by class and flags, the scripts, the two kinds of match. (derived)

## 2

- Not by the wall: no area is tied to any wall. Every area that carries the builder's mover mark is
  "cut ground", and keeps one point, its middle. (read)
- The middle is the area's centre. For an area that has no end on some side (question 7) the centre
  means nothing, so it is the middle of the box round all the points where ways touch it, lifted by
  4 u to be clear of a sloping floor. (read) Only 6 such areas in the run of map G, none elsewhere.
  (measured)
- Whatever stands in the middle decides (question 3). An area partly in a wall goes by its middle
  alone. One shared by two walls is shut while either stands in the middle. (read)
- Ground on top of a wall is not handled: the builder treats a door as passable, so no floor is made on
  top of it, unless it is one of the two exceptions of question 1. (derived)

## 3

- Watched of each wall: whether it is in the world and stops anything, and its place. A wall that is
  not there, or stops nothing, counts as standing endlessly far away. (read)
- When: on the first frame of a level or of a restart, then every 500 ms. (read; chosen)
- If no wall has moved by 1 u or more since the last look, nothing is done. (read; chosen)
- If any has, EVERY cut area's middle is tested again: a ducked body, 1 u smaller all round (34 u wide,
  46 u high, about the middle), is put there against all that is solid or stops players. If it starts
  inside something, the ground is shut, else open. Bodies of players do not count. (read)
- Exception: when what it starts inside is an ordinary door, sliding or swinging, the ground stays
  open. (read)
- The body is ducked and a hair smaller (read), so that ground under a low lintel, or touching a frame, is
  not shut for ever. (derived; chosen)
- Tuned, the whole of it: before walls shut ground, bots walked up to standing walls and stayed there on
  maps D and G. (read, from the notes)

## 4

- A wall that starts absent is watched like the others from the start. Its ground is open until it
  comes, and shut at the next look after that. (read)
- No distance is set. The ground opens when the ducked body fits in the area's middle, wherever the
  wall has got to. (read) So for a gate of 16 u thickness sliding sideways it is about half of the
  area's width plus half a body. (derived)
- While a gate is on its way each look tests all middles again. On map A, where one keeps moving, 420
  of 5001 looks found something moved; on the other maps 1 to 5 looks in a whole run. (measured)

## 5

- Only looked for by a bot that is held up (question 25), never planned ahead. (read)
- For each watched wall, in the order of the level, that is in the world and within 48 u of the bot's
  box to the sides (0 u up and down): (read; chosen)
  - The wall's box gives its thin side: the shorter of the two level ones.
  - Two points, 40 u off each face of the wall, one on the bot's side and one behind.
  - The pair is slid along the wall, starting level with the bot, then by turns to one side and the
    other in steps of 24 u, 48 tries in all (up to 24 steps to one side and 23 to the other).
  - A try is good when a box can pass from the near point to the far one, and also from where the bot
    stands to the near point. The box is 36 u wide and reaches from 6 u below the bot's middle to 48 u
    above, so steps in the floor do not stop it. Other players stop it.
  - The first good one is taken, so the nearest.
- The bot then walks straight to the near point and straight to the far one, at full speed, without the
  bot map. A point is reached within 12 u, level distance. It has 5 s for both, then goes on as
  before. (read; chosen)
- Tuned, that it is done at all: on map A a script leaves a gate half open, and bots were held up at it.
  The distances are chosen. (read, from the notes)
- Found 30 times on map A, 41 on D, 3 on E, 4 on F, 6 on G, none on B, C and H; on average at the 8th
  or 9th step on A and D, at most the 23rd. (measured)

## 6

Two lookups:
- For a bot's own place: the plain lookup, then the first area met on a line 10 u up, then on lines to
  the four corners 32 u out and 10 u up. Else no area. (read)
- For the ground under a point (goals, places thrown from, places fled to): (read)
  - Tried from the point itself, then from 12, 25 and 40 u above it, in that order.
  - A start in no area is skipped. From the start the bot map itself, not the level, is traced down
    160 u with the crouched body. (chosen: one storey)
  - A trace that begins in solid, or meets nothing in 160 u, is skipped.
  - Then the last area passed, or failing that the area at the trace's end, is taken if it is one a
    body can stand in. The answer is that place and that area.
  - The first that works wins; there is no choosing between several.
  - Tuned: a trace from a body that stands still sometimes begins a hair inside the floor, and the
    ground was then "nowhere". The higher starts are for that.
- Places of a thing with a box (a field, a brush, a flag): 100 points in the box, 5 by 5 across and 4
  high, taken from the middle outwards, each through the lookup above. One place is kept for each area,
  the first met, so the one nearest the middle. Ground more than 48 u under the box's bottom does not
  count. If none is found, once more with the box widened on every side by 24 u, or 48 u for a lever,
  96 u for a post to guard. (read; chosen) Found once for each thing and kept until the level starts
  again. (read)

## 7

- Only areas that have no end on some side: the builder leaves a few slivers open, and their bounds run
  to the end of the number range. The test is that the diagonal of the area's box is 16384 u or more.
  (read)
- For those: the box round every point where a way leaves the area or enters it. If its diagonal is more
  than 1000 u the area is shut. (read; chosen: no true sliver's ways lie as far apart) Without it a way
  leads into a sliver at one place and out of it at another a map away, where no body gets. (read)
- Once, when the bot map is taken up. It stays shut through restarts of the level. (read)
- 5 areas on map E, 2 on map H, none on the other six. (measured) What it takes was not
  measured; it is one pass over all ways. (derived)
- An area with an end on every side is never false, however long. (read)

## 8

- Routes: the tables worked out are thrown away at each single change, and worked out again when next
  asked for. (read)
- Bots under way are not told: each asks for its next way every frame. Goals are not told: each bot
  weighs them anew within 1.35 s, and one whose way is shut has no way then. What was given up on is
  not forgiven when a wall goes. (read)
- Cost: (measured)
  - A look with nothing moved: under 0.001 ms.
  - A look with something moved: 0.25 ms on A (about 270 cut areas), 0.7 ms on C (760), 1.5 ms on D
    (2480), 2.5 ms on G (5740).
  - The real cost is the tables: the first choice after a change took up to 37 ms on A, 121 on D, 162
    on G, 199 on H, 382 on F, 436 on E and 712 on C, all in one frame.
  - All twelve bots, walls included: 0.1 to 0.2 ms a frame on average, the test level's frames counted
    in; about 0.3 ms on E.
- Watched walls: A 32, B 25, C 7, D 11, E 23, F 10, G 19, H 22. Cut areas: 272, 258, 758, 2482, 454, 233,
  5741, 943. (measured; both with the test level's few)

## 9

- The kept file's name holds the map's name, a checksum of the map file AS CHANGED (question 1) and a
  checksum of the builder's version, its settings and the body's name. The bot map itself bears the
  first checksum. (read)
- So a change in what may go, or in a script's places, changes the bytes and makes a new file. The old
  one is never taken, and never removed. (read)
- A change only in how the match watches (question 3) keeps the file. (derived)
- For ours: a bot map shipped beside the map bears the checksum of the unchanged file, so it is never
  taken once the bytes are changed, not even when nothing in the level may go, since the text is always
  written anew. The game's match maps ship none, so it did not matter there. It would for a game
  whose maps do. (derived)

## 10

Common to all throws at a person, in the order looked at: (read)
- No throw or call is under way, there is an enemy, and the bot's next time to think of it has come.
- It has fought this enemy at least as long as it takes to react (130 ms at the best skill, 700 ms at the
  worst), and saw it within the last 900 ms.
- Then the next time is set 1000 ms on, whatever comes of it.
- An enemy is only held if within 2600 u, and forgotten 1200 ms after it was last seen.
Then by kind:
- Hand grenade: it has one or more, the distance is 320 to 1000 u, and a chance of one in five. So one
  in about 5 s of fighting. After beginning one, 12 s before the next thought. (read;
  chosen) Nearer than that a good burst would mostly be refused for the thrower's own sake. (derived)
- Smoke that calls a strike: only the class that has it, 320 to 1000 u, open sky over the target (4096 u
  up is free, or ends in sky), and its charge bar half full (half of 40 s). No chance: always when it
  can. Then 12 s. (read; chosen)
- Artillery through the glass: the same class, over 1100 u, open sky, a full bar, the glass owned, the
  enemy seen in this very frame. Then 12 s. (read; chosen)
- Smoke and artillery are looked at before the grenade; if neither fits it may still throw a grenade.
- Not looked at: whether the target stands still, is behind something, or is in a group; how many it
  holds; what teammates are throwing. (read)
A throw at a place: only at a wall that is its goal (question 22), as soon as it stands at the place for
it, and again 3500 ms later, when the last has burst. No chance and no distance test. (read)

## 11

- Ten heights of view, from 35 degrees under level to 46 above. Close to level the steps are 8, further
  down 15 and 10. All ten are always flown. (read; chosen)
- The direction across is fixed: straight at the target from the eye. (read)
- Force is no part of the try. The game's own throw ties it to the height: half at level, full from 50
  degrees up, a tenth at the least, and a loft added below 30 degrees. So each height is another
  force as well. (read; that game's only)
- The thrower's motion is not counted; the game's throw does not add it either. (read)
- One round of ten took 0.05 ms on average, 10 ms at the most. (measured)

## 12

- Through the same routine the game throws with, from the hand's place, stopped by a wall between eye
  and hand. (read)
- Steps of 100 ms, a straight line within each, against all that stops a missile, players' bodies too.
  In its first step it is as old as the game's own is when first seen, 50 ms. (read)
- It bounces as the game's does. There a grenade keeps a quarter of its speed, and lies still when it
  meets a floor slower than 40 u a second. (read; that game's only)
- A try has no size: it flies as a point. (read)
- It ends when the fuse runs out, or it lies still; then it bursts there when the fuse runs out. It is
  thrown out when it begins inside something, or meets sky. (read)
- Liquid is not regarded, though the game's own bounce is weaker in it. The target's motion is not
  foreseen: it bursts where the target was when last seen. (read)
- The fuse used: 2300 ms while unlit, what is left but at most 2300 ms once lit, 4000 ms for smoke. (read)

## 13

- Of the ten, the one whose burst is nearest the target's middle is the best. Only that one is judged,
  and it is good when all three hold: (read)
  - It bursts within 0.55 of the blast's reach of the target: 137.5 u of 250. Smoke: within 260 u.
    (chosen)
  - A straight line from 6 u above the burst to the target is free, or ends on the target itself (so a
    wall that is the target counts). Smoke is spared this. (read; chosen)
  - No harm to its own: the burst is further than 1.15 times the reach from the thrower (287.5 u) and
    1.1 times from every teammate who stands (275 u). In a straight line, walls not counted. (read; chosen)
    The margin is about a step's worth. (derived)
- Teammates' motion does not count. Teammates who lie down do not count. (read)
- 57 to 59 of 100 rounds of tries ended good, mostly those of the small test level. (measured)

## 14

- First the grenade is taken in hand. It is lit once it is in hand, the last round of tries was good and
  the view is within 2 degrees of the aim, both up and across. (read; chosen)
- The whole fuse is 4000 ms, the game's. Lit, it is held until 2300 ms are left, so at least 1.7 s; then
  let go in the first frame when the try is good and the view is within 2 degrees. (read; chosen) So it bursts
  soon after it lands and leaves less time to get away. (derived)
- At 900 ms left it is let go whatever the aim. So the longest is 3.1 s. (read; chosen, so that it does not
  burst in the hand)
- The tries are flown again every 100 ms with the fuse that is left. While the target is seen, its place
  is taken anew each frame. Lost from sight, or dead: the last place stays and the throw goes on. (read)
- Not lit within 2500 ms of beginning: given up. (read; chosen) About one in four of those begun ended so,
  and two in five of those thrown went with a last try that was not good, mostly in the test level.
  (measured)
- Thrower dies: the game's rules let the lit one fall at its feet with what is left of the fuse. The
  bot's own plan is dropped when it next looks. (read)
- While it is at it the bot keeps walking its way, and does not fire a gun. Calling artillery, a mounted
  gun or a tool in hand come before it, and it before the fight. (read)

## 15

- Smoke: the same ten heights, with the differences of 10, 12 and 13. Thrown in the first good frame, with
  nothing to hold. (read)
- Artillery: no flight. The bot looks at the place through the glass, stands still, and presses once it has
  looked for 400 ms or more and the view is within 2 degrees. It has 3000 ms. Done when the charge bar
  is spent. (read; chosen)
- Mounted gun: no flight. It fires at an enemy within the gun's arc, seen now, after its time to react.
  Leaves 25 s after it took the gun, or 3 s after the last enemy in the arc if that is later; or at once for one outside the arc nearer than 700 u. (read;
  chosen)
- Laid charge: put down at its own feet, a fifth of the way to the middle of what it blows up but no more
  than 40 u. (read; chosen: it must lie in the field, however far its middle is)
- Rockets are never fired by these bots, and gun shots use no foresight. (read)

## 16

- One thing only: a laid charge that is armed, not yet gone off, and due within 8 s. Its ground is a ball
  of 1.2 times its reach: 720 u of 600. (read; both chosen)
- Every bot knows of every one, of either side, seen or heard or not. (read)
- Not known of: a lit grenade lying about, a called strike, fire, gas. (read)

## 17

- Getting out is a goal like others, worth 690 (question 20). Only defusing (700) and carrying the objective
  home (1000) are worth more, and those two are done on dangerous ground as well. (read; chosen)
- Places: 24, twelve directions at 1.1 and at 1.6 times the ball's radius from the charge (792 and 1152 u), each
  put on the ground as in question 6. One inside another charge's ball is left out. The quickest to
  reach wins. (read; chosen)
- It is not checked that it gets there in time. (read)
- Its old goal is dropped; its fight goes on as it runs. There it stays until it weighs again, and as it then
  stands outside, it takes another goal. (read)
- No safe place: the goal is not offered, and it goes about the others. (read)
- With two charges about, only the first in the list is fled from; places inside the others are still left
  out. (read)
- It was chosen 22 to 98 times in a run. (measured)

## 18

- Another goal is taken: places inside the ball do not count for any goal but the two of question 17. A goal
  with all its places inside is "about to blow", not "without a way", so nobody opens walls for it.
  (read)
- Nothing is shut to routes. A way through the ball to a goal beyond it is taken. (read)
- It does not stand at the edge: it has another goal, a post to guard at the least, and the ball is gone
  when the charge has burst, in 8 s at the most. (derived)

## 19

- Nothing is thrown back, kicked or shot. An enemy's laid charge is defused by the class that can. Nobody is
  warned by the bots. (read)

## 20

- Worth of each goal: carrying the objective home 1000, defusing 700, leaving danger 690, bringing back its own
  loose objective 600, blowing up the enemy's ground 450, reviving a teammate 420, taking the enemy's
  objective 320, taking a flag 260, guarding 60, a mounted gun 50. (read; chosen)
- Added: 330 for guarding to every third seat (seats 0, 3, 6...) when its side has something to lose, and 330
  for a mounted gun to seats 1, 4, 7... (read; chosen)
  So about a third guards and a third looks to the guns. (derived)
- Added: 40 for the goal it has. (read; chosen) It keeps a bot from turning about between two alike. (derived)
- Taken away: the route time to the goal's quickest place, one point for each 0.2 s. (read)
- Never below 1 when there is a way, so a far goal is still better than none. (read;
  chosen)
- Barred: given up on (26), about to blow (18), no way (21).
- Class and gear decide which goals are offered at all, not their worth: only one class lays and defuses, only
  one revives (within 1200 u in a straight line), only a bot with a grenade clears walls. A ground
  where its side's charge burns already is not offered. A mounted gun is offered within 1600 u of
  something its side can lose, and when free. (read)
- Teammates on the same goal do not count. (read)
- Weighed anew every 1000 ms, plus 50 ms for each seat (seat number modulo 8), so that they do not all do it
  in one frame. At once when a goal is done, given up or lost by death. In the air it keeps the goal it
  has. (read; the last tuned: in the air a bot stands in no area, so it lost its goal at each jump)
- A guard's post is one of what its side can lose, drawn by chance; it is kept until it has stood there 4 to 11
  s (drawn). A side with nothing to lose "guards" what the other side has, so it presses on.
  (read; chosen)

## 21

- No way: the goal has places on the bot map (6), is not given up on, and none of its places has a route from
  the bot's area. A goal with no place at all does not count. (read)
- What is remembered is one number: the greatest worth among them, without the way. Not which goal. (read)
- For that one weighing only. It is worked out anew each time. (read)
- Guarding, leaving danger and the openers themselves never count into it: nobody opens a wall only to stand
  behind it. (read; chosen)
- It is only used after all other goals were weighed. If it is not zero, the openers are weighed too. (read)
- Asked of the game then: the walls that a thrown blast brings down and that still stand, and the levers. Not
  asked: which of them stands in the way. (read)

## 22

- Not tied. Every such wall and every lever of the level is offered, and the nearest wins, whether or not
  it leads to the goal. (read)
- Worth: 0.9 of the remembered worth for a wall, 0.7 for a lever, less the way there. So a wall is taken before
  a lever at the same distance, and anything with a way is taken before either when it is worth
  more. (read; chosen)
- Nothing is proved. A lever that did not help is left alone by all for 20 s, so the next nearest is tried. (read;
  chosen) The notes tell of levers pulled twenty times over, but the fault there was a rule of the game that never
  told the script. (read)
- A wall is attacked from places round it: twelve directions at 380, 450 and 520 u from its middle, on ground no
  more than 120 u above or below that, from where an eye 40 u up sees the wall. Found once a level, when
  first needed. (read; chosen) All three lie outside the margin of 13. (derived)
- A wall that only the laid charge brings down is no opener. It is reached as a goal of its own, when the
  level says that it is one. (read)
- A lever: gone to, looked at from within 84 u of the eye for 300 ms, pressed once, goal dropped. (read; chosen)
- A mounted gun opens nothing. It is an ordinary goal. (read)
- Depth: one at a time, but it chains by itself. A lever behind a wall has no way, so only the wall is offered; once
  that is gone the lever is. (derived)
- Clearing was chosen 98 times on A, 61 on C, about 1480 of some 5000 on H, never on the other five; levers
  703 times on A only. (measured) On H that is a great deal of throwing at walls. (derived)

## 23

- It leaves it. With no grenade, walls are not offered; out of grenades at a wall, it gives the wall up for
  25 s. Nobody waits for or goes with another. It takes the next best goal, in the end a post. (read)
- When somebody else opens the way it knows within 0.5 s and one weighing. (derived)

## 24

- Held up: it wants to go somewhere and has not come 40 u, in a straight line, from where it last did. The
  clock runs from then. (read; chosen)
- Not held up, the clock set back: working with a tool, calling, at a mounted gun, standing where its goal is, a
  new goal, giving up. (read)
- "Where its goal is": within 28 u level distance and 60 u up or down; 80 u for a post, since another bot may
  stand on it. (read; chosen)
- NOT spared: a fight, a throw, waiting for a lift or a door. A lift that takes 6 s to come is given up on.
  (read)

## 25

By the time held up: (read)
- From 400 ms: the use key, 400 ms down and 400 ms up. And, if it is not aiming at anything: is something that any
  shot breaks within 72 u ahead of the eye, or of the middle of the body? Then it is shot. (chosen)
- From 1400 ms, once a second: is there a gap beside a wall (5)? Then through it. Else 500 ms sideways, left or right
  by chance, with a jump. (chosen)
- At 6000 ms: the next area on its way is noted (below), and the goal is given up for 25 s. (chosen)
Noted areas: (read)
- The list is all bots', of both sides. The first time an area is only noted.
- The second time it is shut to routes for everybody, unless there is then no way left from this bot to its goal: then
  it is opened again. The goal's own area is never noted. (chosen; that ground is gone round at all is tuned: bots stuck at one
  spot again and again)
- 90 s after it was last noted, an area is forgotten and opened, unless a wall stands on it. (chosen)
- A shut area that is met again is not renewed.
- In the runs: 5 to 30 times held for 6 s a run, 0 to 5 areas shut, up to 4 of them opened again at once. (measured)
With no goal at all: after 1.5 s a walk of 600 ms in a direction drawn by chance, with a jump, every 900 ms. (read; tuned: a
bot on a crate or a rim, from where the bot map has no way, stayed there)

## 26

- 75 s on the way to one goal. It does not depend on the way's time. (read; chosen) It must be longer than the
  longest honest way of a game's largest map, so it may want to be made of the way's time. (derived)
- Left alone for 25 s, by that bot only. Each bot holds the last four; a fifth takes the oldest's place. (read; chosen)
- Set back by: a new goal, being where the goal is, working with a tool, calling, a mounted gun. Moving does not. (read)
- Kept through its death. (read)
- It happened 6 times on map G, never on the others. (measured)

## 27

Two ways:
- By the clock of 26, for anything. (read)
- A missed leap, by itself, since the clock lets it climb and fall for 75 s each time: (read)
  - On its feet, when the next way is a leap, it notes the area it leaps from, the one it leaps to, the route time left
    and the goal.
  - On its feet again in neither area, with the same goal, and the route time now more than 1 s longer than then: the leap
    was missed.
  - The area it leaps to is noted as in 25. So after the second miss all go round.
  - No way round (or that area is the goal's own): the goal is given up for 120 s instead of 25.
  - A mounted gun: after the second miss it is given up even with a way round, and all bots leave it alone until the level
    starts again.
- Tuned, this is what made it: on map E a bot leapt 140 u towards a gun, fell, lost 10 health, climbed and
  leapt again, its whole life. Its side was one short, and some matches there did not end within an hour. (read, from
  the notes) With it: 2 misses and 1 giving up in a run of E, and none on the others. (measured)
- Going to and fro between two goals is not noticed: each change sets both clocks back. Only the 40 points of 20 work
  against it. (read)

## 28

- Its death: goal and enemy dropped, weighed at once when it stands. What it gave up on stays, with its time. (read)
- A new round or level: everything is forgotten and all ground opened, but false ground. Who the bots are, their side,
  class and skill stay. (read)
- A goal taken by another: no event. It is not offered at the next weighing. (read)
- A wall gone: routes open; nothing given up on is forgiven; noted areas keep their time. (read)
- A charge dropped to where no hand reaches: that place is struck off the thing's places for the level, unless it is
  the last. (read)

## 29

Handed in, or worth handing in. The values are the game's own and can stay in its module, in the order it gives them. All (read).
- Walls: the rule for what may go; the low block 24 u; look every 500 ms; moved by 1 u; the test body 34 by 46 u; what stops
  it; what is an ordinary door.
- Gap: beside 48 u, off the face 40 u, step 24 u, 48 tries, box 36 u wide from 6 under to 48 over, reached 12 u, 5000 ms.
- Ground: starts 0, 12, 25, 40 u up, 160 u down; 48 u under a box; widened 24, 48 or 96 u.
- False ground: 16384 u and 1000 u.
- Body of the bot map: half width 18, feet 24 under the middle, top 48 over, crouched 24 over. Most speed: the kit's.
- Throw: distance 320 to 1000 u; seen within 900 ms; thought of each 1000 ms; one in five; rest 12000 ms, at a wall 3500;
  begun for 2500 ms; tries each 100 ms; heights ten; near 0.55 of the reach, smoke 260 u; own 1.15, mates 1.1;
  6 u over the burst; view within 2 degrees; let go at 2300 ms left, at 900 whatever; flight step 100 ms.
- Charges: grenade reach 250 u, fuse 4000 ms; smoke 4000 ms, reach 140; laid charge reach 600.
- Artillery: over 1100 u, steady 400 ms, 3000 ms in all. Open sky 4096 u.
- Danger: 8000 ms, 1.2 of the reach, places at 1.1 and 1.6 of that, 12 directions.
- Goals: the worths, 330, 40, 0.2 s a point, the least 1, openers 0.9 and 0.7; every 1000 ms and 50 a seat.
- Clearing: 380, 450, 520 u, 12 directions, 120 u, eye 40 u. Lever: 84 u, 300 ms, 20000 ms.
- Held up: 40 u; 400, 1400, 6000 ms; sideways 500 ms each 1000; something to shoot within 72 u; too long 75000; left alone 25000,
  no way round 120000; four held; noted 90000; leap missed by 1 s.
- Mounted gun: within 1600 u of what is guarded; stand 38 u behind; at it within 48 u; tries 3000 ms; stays 25000; left for an enemy
  within 700 u; use key 200 ms down and up.
- Skill, five steps, worst to best: reaction 700 to 130 ms, turning 160 to 540 degrees a second, aim off by 7 to 0.9 degrees.
Chance is drawn, in this order in a bot's frame, only when needed: (read)
- the post to guard, when weighing and the one it has is no longer one of them, also for bots that then choose something else;
- the one in five for a grenade, only when all else fits;
- the aim's error, up then across, every 350 ms in a fight;
- the time at a post, on coming there; or left or right for the sidestep;
- with no goal: left or right, then the direction.

## 30

On a hall 1800 by 800 u, split by a wall with one opening 152 u wide and 144 high, the enemy's objective on the far side; the bot starts
700 u from the wall, best skill, frames of 50 ms: (read)
- Wire that only blasts bring down fills the opening. After 700 ms there is no way to the objective; after 700 more the bot is clearing.
  Within 30 s there is a way, and it has thrown at least one. Within 10 s more it holds the objective.
- A gate a script lifts by 160 u in 400 ms, and a lever. No way after 700 ms; within 30 s a way, with exactly one pull; within 10 s more
  it holds the objective.
- Nothing in the opening, a leap made up as missed, twice. After the first: one area noted, nothing given up. After the second: still
  one, not shut as there is no way round, one giving up; a second later it wants something else.
Without a level: (read)
- Which blocks become doors: nine rows, one for each case of question 1, among them low blocks and ruins that do not.
- The places a script sends one mover to: each once, in order, comments and other movers' left out; none for an unknown name.
On an open field with a few things on it: (read)
- An engineer of one side wants the other's ground, lays its charge within 20 s, wants something else while it burns, and the ground is
  gone 32 s later.
- The objective is wanted, taken within 8 s, then carried home within 8 s, for 25 points or more.
- A flag is wanted, taken within 9 s, then guarded.
- A medic wants its dead teammate 400 u away, who lives within 5 s.
- Two sides fight for 30 s with and without a record of why: same deaths, same places to the bit, and somebody died.
- Something given up on for 1000 ms is not wanted now, and is 1100 ms later.
- At 600 u the soldier throws and does not call; at 700 u the class with smoke throws; at 1500 u it calls and does not throw. Each within
  50 s of the enemy standing in sight.
- A gun beside the objective is manned once within 12 s; once on the list of guns nobody reaches, it is no longer wanted.
And the game's match lab holds a digest of a whole match on a small level of its own. It must stay the same. (read)

## 31

Walls:
- An area goes by one point. A large one with a wall over its edge is open though the way is blocked, or the other way round. Tie areas
  to walls when the bot map is built, and test where ways touch them. (derived)
- All cut areas are tested when one wall moves. Only those near it need be. (derived)
- Tables are thrown away for all at each change and worked out within one bot's frame: up to 0.7 s at once. For a real-time server that
  is a visible stop. Work them out beside the match, or in slices. (measured, derived)
- A wall that opens can open an area which was shut for another reason (noted by a held-up bot, or false ground): there is one switch for
  all. Count the reasons. (derived)
- A shipped bot map is never taken (9). (derived)
- A lift, or anything not in the list of walls, that stands in cut ground when a wall moves shuts it until the next wall moves. (derived)
Throws:
- Only the nearest of the ten is judged. When that one is walled off, a second one that would do is not used. Judge each, then take the
  best good one. (read, derived)
- At 900 ms left it goes whatever the aim, also among its own. Throw it where nobody of its own stands. (derived)
- The strike that smoke calls reaches much further than the smoke's own 140 u, which is what the test for its own uses. (derived)
- The target's motion is not foreseen, the try has no size, liquid is ignored. (read)
- The numbers for near and own suit a reach of 250 u and a fuse of 4 s. With a short fuse or one that bursts on touch, holding has no
  meaning: make it part of what the game hands in. (derived)
- Danger is only the laid charge. A lit grenade at a bot's feet does not move it. (read)
- Routes go through ground about to blow, and time is not compared with the way out. (read)
Goals:
- Openers are not tied to the goal: every wall and lever of the level is tried, nearest first. On map H that is most of what some bots
  do. Ask the routes with one wall's areas opened whether there is a way then. (derived)
- Dead, given up and remembered are one number, so why records cannot say what a wall is cleared for. (derived)
- Two on one goal are not counted: a whole side runs at one flag. (read)
- Who guards goes by seat number, not by side: with seats handed out unevenly a side can have no guard. (derived)
- To and fro between two goals is not noticed (27). (read)
- A lift or a fight counts as being held up (24). (read)
- Areas noted by one side's bots, and guns nobody reaches, count for the other side too, though it may come from elsewhere. (derived)
- The first noted area is the next on the way at that moment, which need not be the one that holds it. (derived)
- Drawing a post by chance whenever it has none, also when it is not wanted, ties unrelated parts together through the stream of chance.
  The game's matches depend on it now; a new game's need not. (read, derived)
