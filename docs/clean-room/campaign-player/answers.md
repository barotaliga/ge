# campaign-player: answers

Units are the map's own; the bot is 36 wide and 72 tall standing, 48 stooped, his eye 40 over his middle,
he runs 256 units a second. One "moment" is one command of his, 50 ms of level time. "Level time" is the
clock of the level itself, which goes back with a save. The level data is that game's 22 campaign levels,
each on four skills, so 88 recorded runs. A fact without a mark of its own is read.

## 1

Thirteen kinds, of which ten are goals and three only set how he behaves from there on (read).

- Reach a trigger: holds the name of what the trigger sets off. Done when his body, in the stance he is in,
  touches the trigger's real shape (not only its bounding box). Also done when the trigger was awake and has
  since gone, because one that fires once vanishes the moment he is in it (read).
- Reach a place: holds a point, and optionally a time to stay. Done within 40 units of the point, height
  included. With a time, a clock starts on arrival, is wiped when he is over 40 units away on the flat, and
  the step is done when the clock has run that long (read).
- Use a thing: holds a name and optionally where to stand. For a door: done as soon as it is anything but
  shut. For a switch: done by his own press, see 10 (read).
- Board: holds the name of a moving floor and a point. Done when that floor is what he stands on and he is
  within 40 units of the point (read).
- Ride: holds the point where the ride ends. Done when he is within 1 unit of its height and within 200
  units of it on the flat, so anywhere on a large platform counts (read).
- Break: holds a name and where to stand for it. Done when the thing is gone, or, for the one kind of thing
  that stays as a wreck, when it is a wreck (read).
- Kill: holds a character's name and optionally a place to wait. Done when the character's health is 0 or
  less. He goes to where the character is, or to the waiting place while the character is not in the level
  yet (read).
- Lie in wait: like kill, but he goes to the given place and shoots from there, and does not walk up to the
  character (read).
- Hunt: holds the number of one of the level's objectives. Done when the level itself calls that objective
  met. He goes after living enemies until then (read).
- Drop: holds a trigger's name and a point in the air beside a brink. He walks off over that point and falls
  into the trigger, for a trigger to which only a fall leads. Done like a trigger (read).
- Go quietly, go loudly, go in haste: done at once. They set a manner that lasts until the next such step.
  Loud is what he begins with (read).

## 2

- A trigger is named by what it sets off, a door by its own name, a switch and a breakable thing by either
  their own name or what they set off, a moving floor by the name its script goes by, a character by its
  name in the level (read).
- Several answer: those that are awake (in the world and able to be touched) come before those asleep, and
  among equals the one whose box middle is nearest to the step's point. With no point given the first in the
  level's own order is taken. This is looked up again every moment, so when one falls asleep another of
  the same name takes over (read).
- For a trigger he was already on his way to, and which was awake, its vanishing ends the step even though
  another of the same name still waits (read).
- A button that has an unseen use area in front of it is replaced by that area: the area is what the hand
  meets (read).
- None answers at the start of the run: that is a fault of the table, not of the play. All names are checked
  once, at his first real thought, and the run stops and says which name the level lacks (read).
- None answers later, because the thing has been removed from the level: the step counts as done (read).
- A character named by a step is accepted at the start even when it has not entered the level yet, since the
  level knows of it. If the step gives no place to wait, and the character is absent or asleep, the step is
  passed over after 20 seconds (read).

## 3

- The order is fixed. There are no optional steps, no branches and no conditions in the table (read).
- Every moment he looks at the step under way, and leaves behind as many finished steps in a row as he
  finds, so a step that is already done when he gets to it costs no time at all: a door already open, a
  thing already broken, a character already dead, a one-time trigger already gone (read).
- A step further on that comes true early is not noted then. It is judged only when its turn comes, by what
  is true at that time. A place he passed earlier must be visited again (derived).
- A switch is the exception that needs care: what the level or an earlier step did to it does not count,
  only his own press since the step began. One that rests for more than 60 seconds from now is taken to have
  been spent, whoever did it, and counts as done (read).
- Repeating happens in one case. If no way leads on, and he is nearer in height to where his last ride
  began than to where it ended, he goes back to the place step just before that ride, takes the ride again,
  and then resumes at the step he had been at, without doing the ones between. It works only when the step
  before the ride is a place to stand. A ride started by a button is not covered (read).
- A save sets the step number back with everything else, so steps are done again after a death (read).

## 4

- A step can carry, beyond its goal: a point to stand on, a time to stay, the number of an objective (read).
  A manner (quiet, in haste, loud) is a step of its own that lasts, not a property of each step (read).
- There is no field for a weapon, a health level, a longest time, patience or a stance. None was missed in
  the 22 levels (read). The gun follows from the enemy and the distance, and health from what lies about.
- How often the extras were used, over 313 steps: time to stay 2 (17 s under a falling roof and 8 s beside a
  corridor), objective to hunt for 2, quiet 1, in haste 2 (each ended by a loud), lie in wait 3 (measured).
- Haste was needed twice: where a way shuts behind a leader who comes out, and where a doorway is watched by
  riflemen far off (read). Quiet was needed once, where anybody reaching an alarm loses the mission (read).
- A place step is also how he takes a thing the level demands (a book, a treasure) and how he takes a first
  gun: he walks over it (read).
- All 22 levels have a table of between 5 and 22 steps, 14 on average. In three of them every step is a
  plain trigger (measured).
- Tried with nothing but the exit step, on one skill, 60 loads (measured): in 5 of the 22 he gets out all the
  same, by hunting and trying switches on his own. In 1 he comes to the exit, and the level does not let him go
  because a thing it demands was not fetched. In 13 he is stuck for good, no way ever opening. In 2 he uses up
  the loads, and 1 was not finished in 7 minutes of real time. So most levels do need steps, but fewer than
  their tables hold: how few would do was not tried (open).

## 5

- The end: the level's own state says that it lets the player go, either to a next level or to the closing
  credits. That state is what is asked for, not the last step (read). When his table is through and the level
  has not let him go yet, he keeps going into the last thing the table named (read).
- Failure, each leading to a save being loaded: his health at 0 or less, the level's own state saying that
  the mission is lost and must begin again, or 240 seconds at one step (read).
- Failure for good: a name the level lacks, a third time stuck, no save left that loads, more deaths than
  allowed, or the level-time limit (read).

## 6

He does not hold a queue. Every moment each want that applies may name the place he goes to, and a later one
overrides an earlier. From strongest to weakest (read):

1. Held: a scene, the time before the level begins, the pause after a save is loaded, or dead. Empty keys.
2. On a ladder in mid-climb: he fights nobody, hides from nobody, picks up no new want. A thing he was
   climbing to stays his goal.
3. Near death (health under 40): running for something that heals, even out of a fight, see 8.
4. Going out of the enemies' sight (empty clip, health under 35, or under a stream of fire).
5. An enemy in sight. The step's place stays the goal of his feet, but the fight takes his eyes, his trigger
   and, for as long as the enemy is worth standing for, his legs. With only a knife the enemy himself becomes
   the goal.
6. A barrel or the like that would open a way when there is none.
7. A thing worth having near his way.
8. An enemy he hunts, or a switch he tries, while the step is shut off. Both stop while he goes for a thing.
9. The step.

- Laid over the legs whatever the goal is, in this order, later over earlier: the step of the fight, backing
  from a door he opened, stepping out of a rocket's or a grenade's way (not while climbing), rising for air
  after 4 seconds under water, standing still before something that hurts, getting loose when stuck, and last
  a guard that takes away any movement over a drop deeper than 230 units that his way does not ask for (read).
- Eyes, later over earlier: his way, what bars it, the thing to break, the switch within reach, the enemy,
  the barrel. An enemy he has decided to pass by does not take his eyes off a bar or a rung (read).
- Reloading has no place in the order: it is a key he adds when it costs nothing, see 9 (read).
- Against swaying, one rule per choice (read):
  - the enemy he fought last counts as a fifth nearer than he is,
  - the thing he is already going for counts as if it were at no distance at all,
  - the one he hunts stays the one until he is dead or given up,
  - the barrel he chose stays chosen as long as it would still open something,
  - the switch he tries stays until it is pressed or given up,
  - the gun changes at one distance on the way out and at a nearer one on the way in, see 9,
  - the gun in hand is kept for 2 seconds after the last enemy was seen.

## 7

- He asks the game two things: has the level begun yet, and is the player watching a scene. While either says
  he is held, he sends a command with no keys, no buttons and the gun he has, and takes over the view the
  game gives him, so that he does not turn from an old direction afterwards. His clocks for standing still
  and for the step start again (read).
- To end a scene he does what a person's client does: asks for it to be cut. Not in its first 1000 ms, since
  what a scene sets up at its start must have happened, and then again every 1000 ms while it lasts, since a
  level may show the scene's start before it accepts the cut (read).
- A scene that ignores this is waited out. He knows its length from the scene's own file, through a question
  the runner answers. With nobody to answer he assumes 30 seconds. When that time is over he sends the
  message a client sends when its camera has come to its end, because without it the level waits for ever (read).
- He also owns to a scene's start and stop, as that game's server expects from a client (read).

## 8

- What counts as worth having (read): something that heals when his health is under 80; armour when he has
  under 60 points; a gun he does not own; rounds for a gun he owns when he has less than a third of the most
  he can carry for it. Rounds that are thrown by hand are never wanted, since he throws nothing. An emptied
  healing thing is not wanted.
- How far: within 400 units in a straight line, and it must be in clear sight of his eye. Things that heal,
  armour, and rockets need no clear sight, because they are often behind a crate (read).
- Badly off, further: under 75 health what heals is wanted from up to 2400 units, and when no gun he owns has
  even one full clip left, rounds are too (read).
- The nearest in a straight line is taken, and kept (see 6). Then the way decides: no longer than 5 seconds
  of walking, or 16 seconds under 75 health. That limit is handed to the search itself, or a search across
  open water takes a minute (read). A way that goes up a ladder is refused, as he may not get back, unless he
  is under 40 health (read).
- He leaves his way for things only when no enemy is in sight, he is not hiding, and he is not at a drop
  step. Under 40 health he goes for healing during a fight too, but only when no enemy was seen for 3 seconds
  or the thing is within 300 units (read).
- Given up: no way or too long a way: for 30 seconds, or until he is 400 units from where he decided so. Long
  about it: after 8 seconds spent on it (20 when under 75 health), and then for 180 seconds wherever he is.
  Only moments in which he was really going for it are counted, so a fight in between costs nothing (read).
- Nothing is given up while he is in the air, because no way is asked for there (read).
- The point he makes for is the game's own pick-up reach around the thing, a few units inside it, not the
  thing's middle: 44 units along one axis, 36 along the other, and about 34 in height (read, height derived).
  Things two units further off than he believed were once given up over and over (read).

## 9

- Reload (read): in a quiet moment, with nobody in sight and nothing to shoot, when the clip is under half and
  he has rounds for it. While hidden, whenever the clip is not full and either nobody is in sight or it is
  empty. With an empty clip before an enemy he first looks for a place out of sight. When there is none he
  presses nothing and leaves it to the game's own reload of an empty gun (derived).
- Weapon by distance (read): over 500 units the list of accurate guns, nearer the list of fast ones, first in
  the list that has any rounds. With a scoped or a bolt-action gun in hand the change back comes only at 350
  units. A scoped gun is taken only when he will stand still for it. No gun with rounds: the knife.
- By how tough the enemy is, judged by the health it has when whole (read): 600 or more and over 240 units
  away, a rocket (215 with the rocket already in hand, both chosen so that the blast does not reach him). 160
  or more, the heavy guns: a short-range electric one within 600 units, or the rotating one within 500, and
  within 1200 for an enemy that runs up to strike with its hands, since the gun needs most of a second to turn.
- Quiet: guns nobody hears come first, far off the accurate ones that are quiet or need one round. Lying in
  wait: the accurate ones first, at any distance (read).
- With nobody in sight he keeps what he holds while it can be reloaded, and for 2 seconds after the last
  enemy. Otherwise he goes back to the first of the fast guns (read).

## 10

- Where: a box 40 units larger on every side than the switch, reached so that a line from where his eye would
  be to the switch's middle is clear. If no such place can be reached, any place in that box (read).
- When the switch's middle is within 80 units of his eye he turns to it. When both angles are within 4 degrees
  he presses the use key for one command, and lets go in the next. So a second press comes 100 ms later at the
  earliest (read).
- He presses only when the thing would answer: a use area can be off, or resting after its last use, and then
  he stands with his eyes on it and waits. A button that is already on its way in is not pressed again (read).
- When the step gives a place to stand he goes there instead, to within 12 units, steering against a quarter
  of his speed so that he does not overshoot, and presses from there (read).
- How he knows it worked (read): for an area, the time it rests until must be later than his press, and his
  press must be later than the start of the step. For a button, the use key must have met that very button
  (a look 96 units along his view, the first solid thing, body or area it meets), and the button must have
  come all the way in. One that somebody stood before comes out again, has done nothing, and is pressed again.
  Another switch that sets off the same thing counts as well.
- A press for the step puts that switch on the list of those tried, for 30 seconds, so that the search of 11
  does not press a toggle back (read).
- There is no count of retries. If the press does not take, he goes on pressing until the step's 240 seconds
  are over (derived).

## 11

What begins it (read):

- no way to the goal for 2 seconds, or for 10 seconds if the step before was a press less than 10 seconds
  ago, since what a switch started may take time. Only while he is on foot, not fighting, not going for a
  thing, and first the ride of 3 is tried again,
- a shut door in his way for 4 seconds, where gaps under 800 ms between two sightings do not count, as two
  leaves may bar him in turn,
- a trigger the step names that sleeps, or a hunt step: these go straight to the enemies.

What happens, for 10 seconds at a time, renewed while the cause lasts, and only in the loud manner (read):

1. The nearest untried switch in a straight line. A candidate is a switch that sets something off and has no
   name of its own (one with a name is worked by something else), and any place that unlocks a door for whoever
   steps into it. Switches that earlier steps had him press are left out.
2. He goes there. No way to it: given up for 30 seconds. At the end of his way and not pressed within 4
   seconds: the same.
3. Pressed: on the list for 30 seconds, the shut-off state ends, and he looks for his way anew. For 3 seconds
   neither another switch nor a hunt begins, so that he sees what it did.
4. No switch left: the enemies, see 19.
5. No enemy left either: the switches earlier steps had him press, nearest first, since something may have
   shut behind him. He keeps to that however long the walk is.

- When there is a way again, and he was only looking for want of one, the whole thing ends at once (read).
  Without that rule he left a goal beside him to press something far below (read).
- He starts over by itself: entries lapse after 30 seconds, and then the nearest is tried again (derived).
- Asking for a way is costly when there is none. Each failure in a row doubles the pause before the next
  asking: 1, 2, 4, 8 and at most 16 seconds. In the 10 seconds after a press it stays at 1 (read).
- Beside all this, as soon as one asking has failed: something explosive or breakable within 3000 units that,
  by the level's own links, would bring down a wall no gun can break or would take a lock off a door. See 13.

## 12

- For the search a door that his hand opens is no obstacle, a door standing open is a wall where it now
  stands, a door locked for good or worked from elsewhere is shut (read). A named door with an unseen use area
  within 16 units of it counts as opened by hand (read).
- Nothing special is done for doors that open to whoever comes near: they are simply open by the time his
  body would meet them (derived).
- By hand: his body swept 56 units ahead along his way meets the door. He looks at it at the height of his
  eye, and presses when he faces it within 4 degrees sideways or a look of 80 units meets it, every other
  command, for as long as it is shut (read).
- While it opens he backs away at three tenths of his pace if he is within 80 units of its middle, and stands
  still if further. When it has come to rest open he forgets what he knew within 160 units and asks for a new
  way, which leads round the leaf. This is repeated at most every 500 ms (read).
- Open, it is in his way only when he touches it, about 6 units (read, distance derived).
- Two leaves: a lock may sit on one only. He takes hold of the leaf that is not locked and looks at its
  middle, even when the other is the one his body meets (read).
- Locked, or worked from elsewhere: 4 seconds of it begin the search of 11 (read).
- One that shuts on him is treated as one that moves: he backs away, and presses again when it is shut (read).
- Bodies in doorways are the game's rules, not his: the dead must not hold a door, or he waits for ever (read).
- A living body in a doorway is not waited for. If it is an enemy he fights, if a friend only the way of
  getting loose in 20 helps (derived).

## 13

- In his way: whatever breaks by gun or touch is left out of the search at the cost of one second, and when
  his body meets it he shoots at it with what he holds until it is gone. It is met stooped too, under his
  feet when his way goes down through it, and overhead on a ladder (read).
- Aim: its box's middle, at the height of his eye as far as the box allows. If his line does not meet the
  thing there, 216 points spread evenly in its box are tried and the first that does meet it is taken. A board
  that leans fills only a part of its box (read).
- For a thing in his way he fires at once and without a check of his aim. For a break step he fires only when
  a line of 2000 units along his view meets it, standing still within 40 units of the given point (read).
- An enemy in sight comes first in both cases (read).
- There is no time limit of its own, and no change of weapon for it. With nothing loaded he holds the knife (read).
- A thing only a blast breaks is a wall to him. When no way leads on he looks for a barrel or the like that
  would bring it down: he goes to a place that sees it from at least 220 units and preferably at most 450,
  with 2 units free over and under the line, then without that room, then from any distance. There he stands,
  and fires once his view is within about 2.6 degrees (read).
- He gives that 20 seconds plus 3.2 seconds for each second of the way there. If he shot and it still stands,
  he leaves it for 120 seconds and may choose another, otherwise he tries again after 20 (read).

## 14

- A lift is three or four steps in the table: the place on it (or board), what starts it, and the ride. He
  does not work out lifts himself: that game moves them by scripts that nothing about the lift tells (read).
- While the ride is the step, he asks for no way, does not move his legs, and never counts as standing still
  too long. If enemies are in sight he shoots from where he stands and does not sidestep. This holds on any
  moving thing, not only during a ride step (read).
- Over: he is level with the end, see 1. The lift may need up to 2 seconds more to come to rest, and until
  then no way leads off it. That is why 11 waits before it begins anything (read).
- Waiting for a lift to come back is not a behaviour of its own. With no way he falls into 11. For a lift
  that he steps on and that then moves, the repeated ride of 3 helps (derived).
- It was enough for two cable-car rides, one rising block, two lifts by button (measured from the tables).

## 15

- An enemy is a character that is in the world, alive, and whose side is neither the player's friends nor the
  neutral ones. The game decides, he asks (read).
- Range 3000 units, from his eye to the chest (0.4 of the height above the body's middle). Only those of
  whom his eye has a clear shot at the head or the chest, in any direction: there is no field of view and he
  does not need to have turned there (read). Nobody is heard in the sense of being gone after.
- What he does know without seeing: whether an enemy within 500 units that is after him is a tough one. He
  uses it on ladders, see 17 (read).
- Being hit tells him nothing about from where. It ends his letting be of anyone, starts the clock for
  peeking out, and restarts the clock on fighting in vain (read).
- Left alone (read): in the quiet manner those who do not know of him unless within 160 units, and those who
  do when beyond 900. Lying in wait, everybody but his mark beyond 160 units. In haste he still shoots at
  whom he sees, but goes on. And the one his fire does nothing to, see 16.

## 16

- The nearest, where a man at a mounted gun counts as 0.35 of his distance and the one fought last as 0.8 (read).
  The choice is made anew every moment with that preference as its only memory.
- One out of sight for less than 3 seconds is the same fight, and its clocks go on. After longer it is a new
  one (read).
- Let be: an enemy that has lost no health for 5 seconds since he last did, or since the fight began (2
  seconds with rockets, of which he has few). For 60 seconds, and ended at once when anybody hurts him. The
  one a step is about is never let be (read).
- Passed by, which is less: he goes on along his way and shoots as he goes, when the enemy is beyond 1100
  units and he holds no scoped gun, when nothing was achieved for 4 seconds (9 with a scoped gun, 12 against
  one that strikes with its hands), or when the whole fight, whoever was shot at, achieved nothing for twice
  as long. That second clock starts again only when an enemy he was already shooting at loses health, when he
  himself is hurt, or when nobody was in sight for 3 seconds (read).

## 17

In a fight, unless he passes by, hides, runs for healing or has only a knife (read):

- beyond 700 units, or with a scoped gun: he stands, stooped if he would still see the enemy so. Lying in
  wait he does not stoop, as he may be looking over something,
- on a moving floor: he stands,
- with an enemy that strikes with its hands within 180 units (280 for one that shocks everything round it): he
  backs away. Of 16 directions he takes the one that gets him furthest from the nearest of them, needs at
  least 24 units of free floor and must still see his mark from 24 units on. Cornered, he sidesteps,
- otherwise he sidesteps, changing side every 600 ms, only towards a side where 48 units on he still sees the
  enemy and where there is floor (free for up to 72 units, and no drop over 72 at its end),
- at the top of a ladder he first gets off it: a sidestep there is a fall.

Out of sight (read):

- He hides when his clip is empty, his health is under 35, or he was hit in the last 300 ms by one of those
  whose gun gets more accurate the longer it fires. The place is the nearest that no enemy who sees him now
  would see, at most 1.64 seconds of way. He stays at most 2.5 seconds, 5 with an empty clip, comes out when
  he is done reloading, sees nobody and has not been hit for 1.5 seconds, or at once when found there or when
  one with hands is near. Not again for 6 seconds, 1 second against that kind of gun. No place found: he asks
  again after 1 second.
- He never goes after an enemy who has slipped out of sight for the fight's own sake. He goes on with his
  step. He goes after the living only for a kill step, for a hunt step, or shut off (11).
- The rotating gun is kept turning for one worth it: while the enemy is near and tough, for 2 seconds after
  he was last seen, and in the last 140 units of a ladder when a giant (600 health or more) is after him above.

## 18

- 500 degrees a second in each of the two angles, so 25 degrees a command. Straight at the mark, with no
  error of his own, no reaction time and no lead for a moving enemy (read, the absence derived).
- The head when his line to it is clear, else the chest. With a scoped gun the chest when it shows, as one
  round is enough wherever it hits. For a low animal the head's height is limited to 4 units under its body's
  top, or he shoots over it (read).
- He fires when a line along his view, with the scope's sway added, first meets that enemy: 6000 units, 40
  with the knife. Within 300 units, or with his aim settled, that is all. Further off, the gun's stray at that
  distance must also be under 7 units for a head and 16 for a body, one and a half times that with a scope (read).
- That the line must first meet the enemy is also what keeps him from shooting friends: whoever stands between
  stops the trigger. No splash is thought of for friends (derived).
- Himself: rockets only from 215 or 240 units on, barrels only from about 180 (220 less the 40 he may be off
  his place). He never throws anything (read).
- Three times he fires without that check: at what bars his way, to keep the rotating gun turning, and with it
  at a giant within 400 units (read).

## 19

- All living enemies in the level, wherever they are and whether or not he ever saw them: their places are
  read straight from the game. Those that have not been let into the level yet are not counted (read).
- The nearest in a straight line first. The way is asked for next, and with no way he is given up for 30
  seconds and the next nearest is taken (read).
- One is kept until dead, for 60 seconds at most, and is then given up for 30 seconds (read).
- One that comes into sight, that he can do nothing to from where he is, stays the goal of his feet (read).
- They come after the switches when a way is missing, and first when the step's trigger sleeps, because many
  levels wake it by counting the fallen (read).

## 20

Each with its own clock (read):

- Standing still: within 24 units of one spot for 2000 ms, and the times below count from then. Height does not count, except on a ladder or in
  water, or hopping on the spot looks like progress. Then a jump for 100 ms. At 400 ms a step to one side of
  his view, the side by the dice. At 550 ms, if he has not moved 1 unit, straight back. At 900 ms he forgets
  the ground within 160 units, asks for a new way, and the clock starts again.
- When a way was not found twice in a row he is taken to be wedged: any direction by the dice, with the jump
  key 200 ms down and 200 ms up.
- Got loose after more than 2400 ms, he also asks for a new way, else he walks back into the same place.
- The clock is stopped while he fights (but not while he passes an enemy by), rides, waits for something that
  hurts to stop, lies in wait, or stays at a place.
- At the end of his way with the goal not met: he pushes on towards the goal for 500 ms, then asks again.
- Hanging on rungs that are no part of his way counts as standing, so he asks for a way from there.
- Something ahead that hurts now and then: he stands when it hurt within the last 1200 ms and lies within the
  next 130 units of his way, for 15 seconds at most, and then runs through.
- No way: 2 seconds, or 10 after a press. A shut door: 4. A switch: 4 at its side. A thing: 8 or 20. A hunted
  enemy: 60. A barrel: 20 and the way. Fighting in vain: 5, and passing by after 4, 9 or 12.
- The step: 240 seconds of level time, then a save, see 22. For a kill step this clock starts again whenever
  the enemy has less health than ever before, so a long fight that goes forward is no fault.

## 21

All from the notes kept while the levels were made to end (read), each tried and found wanting:

- More saves, and longer steps back in time, against a giant that killed him 200 times: no change at all. He
  had never hurt it once. Printing the enemy's health each moment showed why.
- Going back one save further after each death, without a limit: a hard fight near a level's end sent him to
  the level's start for ever.
- Dropping the first save like any other: the run ended up with nothing to go on from.
- Dropping more saves when the fault was in a choice of his: begun again, he chose the same again.
- Waiting for the aim to settle under one fixed number: he never fired a scoped gun. The stray at the
  enemy's distance held against his width replaced it.
- Taking the heavy rotating gun for ordinary guards of 150 health: a level was lost by it. It is for 160 and up.
- Counting a hop's height as movement: the first thing he tries when stuck reset his patience for good.
- Pressing a step's toggle again because nothing had happened yet: the gate went shut again.
- Standing in a doorway to fight men with rifles at the far end of a corridor: 600 deaths in one place. No
  setting helped, three steps of the table did (open, go in haste to beside the line, stay 8 seconds).
- Pressing on into the first of three strong enemies while his gun reloaded: 120 deaths. Backing off from
  arm's length made it 8.
- Leaving a drop at full run: 114 deaths in eight runs of two levels, 14 once he slowed for what he lands on.
- Judging any change by the number of deaths in one level: it swings by hundreds without cause. Only whether
  every run ends, and the sum over all, say anything.

## 22

- The first save is made at the very start, whatever his state. After that when all of this holds (read): 10
  seconds since the last save or load, no enemy seen for 1.5 seconds, health of 30 or more, under 50 health
  only 60 seconds after the last, and not falling faster than 300 units a second. The game may also refuse
  (while a scene plays, or a level begins or ends), and then he simply tries again the next moment.
- All are kept, with no limit in number, each with a copy of the bot (read). In that game one is a list of
  bytes in memory, not a file.
- After a death the newest is loaded, up to 4 times. The fifth time it is spent: he goes back one save the
  first time that happens and two each time after, and one more for every 8 such setbacks. Spent ones met on
  the way are dropped too. The first save is never dropped and never spent (read).
- The count of setbacks starts again when he makes a save at a step further than he ever saved at (read).
- Stuck for 240 seconds: every save made since the step under way began is dropped, but for the first, and
  the newest left is loaded. Twice in a run, the third time the run is over (read).
- A save is judged bad only by the 4 deaths. Nothing looks at the state it holds, beyond what is asked before
  it is made (read).
- Over the 88 runs: 1647 loads in all, 30 runs with none, the worst with 340 (measured, from the kept table).

## 23

- Set back: everything. The bot is copied whole into the save: step number, clocks, whom he fights, what he
  gave up, his way, his dice (read).
- Kept: what he has learnt of the level's ground, since that is shared by all copies and the search notices
  itself what stands elsewhere now. Without it each load would feel out the level anew, and that was minutes
  in the slowest level (read).
- Set anew: a pause. He stands for 900 ms times the number of times this save has now been loaded, so that the
  same save does not lead to the same death (read).
- Kept by the runner, not by him: how often each save was tried, how far he ever was, the setbacks, the
  number of loads and of times stuck (read).

## 24

- One fixed step of 50 ms of level time for each round: the level moves, he hears what the server told him, he
  thinks, his command is carried out, the trail is taken (read).
- The level's clock starts at a fixed 1000 ms, three rounds of 100 ms pass before the player is in, the game's
  own dice begin from a fixed number, and his dice are his own with a fixed start and travel with the save.
  Nothing reads a wall clock (read).
- The trail: after every command, also while he is held, the player's position as three 32-bit floats, their 12
  bytes as they are, no rounding, folded into one 64-bit hash that takes the last one as its start. It starts
  at 0 and is not set back by a load, so every failed try is in it (read). A build made
  afresh in another container gave the recorded hash of the level that was tried (measured).
- Neither his view, his health nor the enemies are in it. A difference there shows as soon as it moves him (derived).
- It is compared only for a whole run: not for one begun part way in, one in which he cannot be hurt, or one
  that ran out of time. Because it needs the player's own copy of the game, no automatic check runs it (read).

## 25

- 1800 seconds of level time and 600 loads (read). Level time goes back with a save, so the first limit is on
  the length of what he got through and never on the tries. There is no limit on real time (derived).
- What the 88 take: 26,078 seconds of level time together, about 5 minutes each. The longest level averages
  under 9 minutes. In real time about 35 minutes with 4 at once (read from the kept tables).
- Every run reports: steps done, level time, loads, times stuck, his health at the end, objectives met, whether
  the level let him go, and the trail's hash (read).
- One stuck for good says at which step of which level, and with tracing on also the list of 26 from where he
  stands. A wrong name in the table is said with that name (read).
- Tracing has two depths. One line a second: time, step, place, health, gun, whom he fights, hunts, which
  switch he tries, what he wants, what bars him, how far along his way he is and where it leads, and each door
  as it moves. Or a line for every command, with keys, speed, view and the enemy's place and health (read).
- One that merely runs out of loads or time says nothing by itself but that the level did not let him go. That
  is a gap: a table of where the deaths were is what the next person needs first (derived).

## 26

- One second after the level begins, with everything that opens taken as open, a way is asked for from where he
  is to every trigger meant for the player, every switch (to 40 units beside it) and every door. Each is one
  line: way or none, how many seconds, its number, kind, name, what it sets off, and where. For one with no
  way, the shut things between are listed after it, the nearest to him first, by number, kind and name. Then
  the same for every living character, with name, side, and whether it is in the level yet. The number of
  places felt out ends it (read).
- What it proved good for: writing a table in the first place. The nearest trigger with a way is the next step,
  and what bars the others names the switch that must come before. The same list is printed where he got
  stuck for good (read).
- Part way in: a place and a step number are given. The level begins as always, the player is put at the
  place, and the table is entered at that step. What the steps before would have done to the level has not
  happened, so it serves for one room, not for a level's second half (read).
- For writing a table he can be made unhurtable. Such a run proves nothing and is not compared (read).
- Levels that rely on what a player brings are begun with it: for those that arm nobody, the guns, rounds and
  armour the last arming level before gives, and from the sixth mission on every gun found by then with half
  the most rounds (read).

## 27

Questions he asks of the game, and what for (read). Those marked "that game" belong to it alone.

- The level's clock now, and at the last round: every timer, and how far he may turn.
- His own state: place, speed, view, what he stands on, health and armour, guns, rounds in clip and in reserve,
  stooped or not, holding a ladder or not.
- Has the level begun, does he watch a scene: held or not. How long a scene lasts: when to end it (that game).
- Does the level let him go, or call the mission lost: the runner's end or load.
- Is an objective met: the hunt step.
- For a name and a kind: which things answer, where their boxes are, whether they are in the world now.
- Does his body touch this trigger's shape: a trigger step.
- Is this a switch, would it answer now, until when does it rest, does it move, is it fully in: use steps and
  the search of 11. Which hidden area works a button (that game).
- For a door: shut, opening, open, shutting, does his hand open it, which leaf of a pair does.
- Does a gun break this, is it broken, would it bring down a wall or take a lock away: 11 and 13.
- Which places unlock a door for whoever comes: 11 (that game, though others have the like).
- What does his use key meet along his view: whether a press took.
- What lies about: its kind, whether it is there now, how near he must come, whether it is used up: 8.
- Everybody in the level: living, enemy or not, place, head and chest, whole and present health, whom each is
  after, at a mounted gun or not, strikes with hands or not, shocks or not (that game), which gun.
- What flies and what lies about to burst: where, how fast, whose, how far it reaches: stepping aside.
- For a gun: scoped, how far it strays, the most rounds and a full clip, which guns share rounds. How his aim
  is spread and how a scope sways just now (that game).
- Lines and sweeps: is a shot clear, what stands ahead of his body, is there floor.
- What hurts now and then, and when it last did: standing before it.
- Water: is he in it, is there air above.
- When he last jumped, since that game allows the next only 850 ms later (that game).

Orders he gives (read):

- One command each 50 ms: forward and sideways at up to full strength, up or down, a view, which gun, and the
  keys for fire, use, reload and sprint. Everything he does in the world goes through this.
- Client messages: a scene has begun, has ended, please cut it (that game).
- From the runner only: save, load, resume after a load, start the level, let the player in with a wish to pick
  things up by touch (without that wish that game's server gives a client nothing).

## 28

Built in small box worlds, with 50 ms rounds. The first set is one passage, 128 wide, with a step of 16, a
ledge of 52, a beam to stoop under at 52, a door, boards of 5 health, and a ladder of 240 (read).

- Between two blocks with just room for him he goes straight along until he is clear, out within 3 s.
- He plays the passage to its end within 60 s, has fired, and has opened exactly one door.
- A table with a name the level lacks ends in a fault that says the name. A level with no table has none.
- A grate of 5 health under the beam, met stooped, is broken, end reached within 60 s.
- A door locked for good, whose lock a breakable bar elsewhere takes away: no way at first, end reached in 60 s.
- A door worked by a button elsewhere: no way at first, he tries the button, end reached in 60 s. The same with
  a relay between button and door and the button behind him, 40 s.
- A door unlocked by a place one steps into: end reached in 60 s.
- An enemy of 1,000,000 health is the one he fights, and is not when he is told to let him be.
- A hunt step: not done after 1 s with nobody there, an enemy put 400 units off is hunted or fought within 1 s,
  the step is done within 1 s of the objective being met.
- A healing thing 180 up on a wall that he sees and cannot get, at 50 health: given up exactly once, end reached.
- The gun for the distance: knife with none, a fast gun at 100 and a scoped one at 1500, the fast one at 1500
  when he does not stand still, at 400 whichever he holds, and the heavy one at 100 only against 180 health.
- A place out of sight: found within 2 s of way behind the ledge, none within 0.05 s.
- A rocket at 900 units a second from 500 off, 10 to one side: he steps to the other side. Flying away: nothing.
- A drop step from a brink of 52: done within 6 s, and he lands between 40 short of the point and 20 past it.
- A floor plate that sets something off: his way keeps 30 units aside of it, and after 10 s nothing went off.
- A field of 40 harm that is on: after 4 s he stands before it, unhurt. Turned off: past it within 5 s, unhurt.
- A field that kills, across half the passage: he goes round and keeps 100 health. Across all of it: no way.
- A ladder from its top down in 20 s with no health lost. A trigger halfway up a ladder is met.
- A gap of 96 leapt, in 20 s. A crate of 48 jumped on, in 20 s. A gap 4 wider than he is slipped through, in
  20 s. A shaft of 200 dived and a sluice in it swum, 20 s each. A sill thinner than he is stepped over, with
  a drop of 270 behind it, in 4.5 s, which leaves no time to stand there.
- A sidestep: room of 0 at a cliff's edge, 72 over open floor, between 40 and 50 beside a wall.
- An enemy of 180 health that strikes with its hands, 90 units off: he backs straight away from it. With his
  back to the wall he does not go towards it.
- Lying in wait he does not see that enemy 210 units off as his to fight, unless it is the one he waits for.
- A kill step and then a break step, done within 60 s.
- A one-time trigger is done by being touched, 20 s. When two have one name, the first he meets ends the step.
- A place to stay at for 3000 ms: the step ends between 3000 and 3100 ms after he came.
- A switch that rests for ever after one press serves two steps in a row that name it.
- A door comes down through a dead body and shuts (a rule, not him).

## 29

The numbers whose absence, or another value, is known to have cost something (read, from the notes kept with
the levels, unless marked):

- 80 and 75 health for wanting what heals, 5 and 16 seconds of way, 2400 units: without looking further when badly
  hurt he goes into the next fight dying (derived).
- No save under 30 health, and none in a fall: runs went on for ever from a save that was already lost.
- 4 tries for a save, 2 saves back at most, one more after 8 setbacks: with no limit the hardest skill of one
  level went back to its start for ever, with a strict limit a fight lost for long was never left.
- 900 ms of pause per try: without it a load repeats the death exactly.
- 240 seconds at a step, twice: one or two runs in 88 stopped after each change until this was there. 1 of the 88
  used it when last counted.
- 160 health for the heavy gun, 1200 units for one that runs up: see 21, and meeting such an enemy with the gun
  already turning cost 20 health where it had cost 70.
- 215 and 240 units for a rocket: nearer, it hurt him too.
- 4 seconds in a fight before he passes by, 5 before he lets be, 60 seconds of letting be: he stood shooting
  for ever at men he could not hurt.
- 800 ms of memory for a shut door: two leaves in turn began the 4 seconds anew each time.
- 3 seconds of looking after a press, 10 seconds of patience: he pressed the next switch before the first
  had done its work (derived).
- 60 seconds for a hunted one, kept in between: two as near in opposite directions had him walk to and fro.
- 180 seconds for a thing he was long about: he went back to a thing he could not get every half minute.
- 1200 ms and 130 units before a blade: nearer, he waited in its path.
- A longest way for the search: 440,000 places and 59 seconds of real time for one thing across a lake.
- 40 units of reach at a switch with a clear line to it: without the line he pushed at the wall behind which
  the switch was.
- 24 units and no height for standing still, 12 units for a given standing place, and a quarter of his speed
  steered against: hopping counted as going, and he swung to and fro past his mark (the last derived).

## 30

Faults, so that ours need not have them (derived, all from reading):

- The step's clock starts anew with every load, because he counts as held in the pause after it. So 240
  seconds stuck means since the last load, and "saves made since the step began" means since then as well. A
  run that dies every 3 minutes in one step is never called stuck. Keep the step's number with the save and
  drop by that.
- The side to break loose to is thrown only when exactly 400 ms, and 550 for backing out, are on the clock.
  That works because every round is 50 ms. With other rounds it would never happen. Ask for the first moment
  past it.
- The notes say that he takes out the heavy gun when a tough enemy is near but unseen. In fact it is only kept
  turning if it is in his hands already: with nobody in sight he goes back to the first fast gun.
- With no point in the step, the first of several of one name is taken, not the nearest to him.
- The nearest switch and enemy are found in a straight line, through walls and floors, so the first tried is
  often not the first he could reach.
- He knows where all enemies are and sees all round. For a tester that is good, for a bot people watch it is not.
- He fires at a bar before he looks at it, whoever stands behind it.
- Enemies have no turn for "went to where I last saw him", and he does not look where a shot came from.
- A ride begun by a button cannot be taken again.
- A run out of deaths or time says no reason, see 25.
- Any change moves every trail, so all records are made anew for each. A check that a run ends, apart from
  the hash, would tell the two cases apart.

Limits: no swimming fights, no throwing, no keys to carry (none was needed), no waiting for a lift, no stealth but for whom he shoots at, no companions to look after (derived).

Only for that game: scenes and how they are ended, unseen use areas, alarm boxes that stay as wrecks, lists of
guns, how tough "tough" is, 850 ms between jumps, scope sway, the shock and stream enemies, what is brought
along into later levels (derived).

## 31

Over 313 steps (measured by counting the tables): trigger 219, use 36, kill 20, place 18, ride 5, lie in wait
3, break 3, hunt 2, in haste 2, loud 2, quiet 1, board 1, drop 1. So 81 of 100 are triggers and switches.

By level (measured): only triggers in 3 levels, only triggers, places and switches in 7 more. A ride in 4, a kill
in 7, a break in 3.

The three with the most unusual things (read):

- A village where certain officers must die and nobody may reach an alarm. He goes quietly through it all,
  shoots two men who would run for the alarm, and a third later, from chosen places, breaks one thing on the
  way, and has eight more named people to kill.
- Two crypts, the second above all: three hidden switches past saws, over a pit and past a swinging blade let a
  block down in the middle, he stands on it and is carried up. There he takes a treasure, must get away from it
  at once as fire comes up round it, and kills until the level's count is content. It is the only one where a
  ride may have to be taken twice.
- A castle: four of the walking dead to be killed by name before the way opens, a switch that needs one exact
  place to stand, and a double door watched from far off, to be opened, left in haste to the side, and waited
  beside for 8 seconds while whoever comes through is shot.

Close behind (read): ruins at night where the way out opens only to one who stays 17 seconds on a narrow strip
clear of a falling roof, and an end fight that has to be entered in haste because the way shuts.
