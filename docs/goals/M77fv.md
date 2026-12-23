Status: open
Milestone: **Return to Castle Wolfenstein's match bots run on the shared walls, throws and goals**: the module's own copies go, and its numbers are handed in
Exit: `games/shooters_edge/rtcw/server/` keeps of `rtcw_bot_map`, `rtcw_match_bot_arms`, `rtcw_match_bot_goals` and `rtcw_match_bots` only what is the game's own (which walls may go, its scripts, its flights, its deeds and their worth); the watch over walls, the picking of a throw, dangerous ground, the weighing of goals and the watch over a bot under way are the kits'; its matches are the same to the bit, or a changed digest is explained and as good
Labs: `se-rtcw-match`, before and after: the digest, who wins, goals chosen, throws

For a session on the GPL-3.0-or-later side. The kits' parts were built in M77do, M77dp and M77dq from
questions and answers (`docs/clean-room/match-bot-tricks/`); answer 29 lists the module's numbers and the
order its chance is drawn in, answer 30 the tests that hold it, answer 31 its faults.

**What to hand in.**

- Walls: the bytes changed before the build stay the module's own (or a `BotWallRule` in their place,
  which leaves shipped bot maps usable). In the match `bot_marked_ground`, and every 500 ms, when a wall
  moved by 1 unit, `bot_ground_look` (then `bot_held_again` every frame) with half a body of 17 by 17
  by 23; its `BotStands` leaves out ordinary doors. The routes' answers change only when an area does.
- The gap: `bot_way_beside` with its defaults (they are this game's numbers), for walls within 48.
- Ground: `bot_place_under` with starts 0, 12, 25 and 40 and a drop of 160; `bot_places_in` with its
  defaults and `wider` 24, 48 or 96. False ground: `BotFalseRule{.slack = -1, .endless = 1000}`.
- Throws: `ThrowAsk` with its ten heights, `finer` 0, `nearest_only`, `lead_most` 0, `per_second` 0,
  `worth_within` 0.55 of the reach, `self_spare` 0.15 and `mate_spare` 0.1 of it, `clear` asked from 6 over
  the burst, `burns` false with the fuse that is left; `throw_let_go` with 2.3 and 0.9.
- Danger: `BlastSpot` with 1.2 of the charge's reach; `blast_reaching` with 8 s; `blast_refuge` with `in_time` false.
- Goals: `GoalRules{.form = less_way, .hold = 40, .per_second = 5, .least = 1, .most_left = 4}`; what has no
  way is offered with any `bar`, guarding and leaving are not when they have none; walls and levers are
  openers with `bar` -1 and `share` 0.9 and 0.7.
- Under way: `HeldRules{.gained = 40, .held = 0.4, .each = 1000, .rounds = 0, .longest = 75, .stretch = 0,
  .give_up = 6, .leave = 25}`, its own deeds (the use key, a shot, the gap, a side step by chance) by
  `HeldStep::stood`; `BadWays` shared by the match, `LeapWatch` for each bot.

**What to look at first.** Bits. Which of two alike wins is the first offered everywhere in the kits, and
none of them draws a random number, so the draws stay where they are. The kits count seconds in floats and
the module in milliseconds: a clock on the edge of a frame is where a digest will differ first. Weights are
floats here; whether the module rounds its points is for this row to see.

**After it.** Answer 31's faults may then be tried one at a time by the kits' own ways (every try judged
and not only the nearest; an opener tied to what it opens; a refuge it reaches in time; the clocks standing
while it waits for a lift), each with a match before and after.
