Status: done
Milestone: **Return to Castle Wolfenstein's campaign bot dies no more than it used to in castle, chateau, sfm and dig**
Exit: over the four skills castle costs no more than 107 deaths, chateau 23, sfm 38 and dig 121, the numbers of M77fj; all 88 runs still end, with no more than 1,380 deaths in all, and are recorded anew
Labs: `rtcw-play`, before and after

For a session on the GPL-3.0-or-later side, best after M77gp (the shared player's habits), since some of
these fights are lost by habits it mends. Since the bot runs on the shared player (M77gk) these four
levels cost more than before: castle 234, chateau 162, sfm 118, dig 152. Where he dies, by the plan's
step in `games/shooters_edge/games/rtcw/server/rtcw_tester_plans.hpp`:

- castle: `touch action18` (nazi11, nazi12 and elite5 in the open yard), `touch action12`, and on skill 2
  `touch action14`; on skill 1 also `slay zombie3`.
- chateau: `touch treasure_guards` and `touch righthallway1` on skills 2 and 3, `slay nazi18` on skill 3.
- sfm: `clear t99` on every skill that costs much (37 of 37 deaths on skill 0).
- dig: `touch action12` (131 of 142 deaths on skills 2 and 3).

Look first at where he stands: a place beside the line of fire in the plan has mended more than any change
to how he fights. Every change moves every fight, so judge by all four skills, not one run.

**What M77gp gives this game's side.** The shared player has all fifteen habits now, so the ways round
them kept in `rtcw_tester*` can go one at a time, each held by all 88 runs. Its host has three new answers
to give, and until it gives them the player does as before: `SoloGun::heat` (0 to 1, how near the gun is
to stopping), `SoloThing::spun_up` (a gun that must turn first is up to speed on him) and
`SoloView::doomed` (no moment to save: an alarm is on its way to losing the mission).

Its 88 runs on the shared player as M77gp left it, over the four skills: castle 174 deaths, chateau 35, sfm
124, dig 136 (98 on skill 3), norway 104, village2 100 (55 on skill 0), boss2 111 on the other three skills,
every other level under 80. Most trails differ from the recorded ones, so all 88 are to be recorded anew.

**boss2 on skill 3 does not end within its 600 deaths** (it took 235 before: a gamble at each try). He does
beat the boss there, 33 times in 855 tries, with 1 to 75 health left, and falls to its helpers seconds later; then he
has to beat it again. The shared run now asks for a save the moment a `slay` step's foe is dead, and this
game's host says no to it (`SoloHost::save`: under 55 health only when the last save is three minutes old). Letting
that one save through is the first thing to try. The second: he loses 5 to 8 health a second while the boss is
500 to 800 units off and does it next to no harm there, and within 300 units takes 13 a second and deals 160;
so `SoloThing::spun_up`, or a stand round a corner in the plan, saves him most of what he has.

**Done.** What each level cost before (the shared player as M77gp left it) and costs now, deaths by skill
0, 1, 2, 3:

| Level | Before | Now | Limit |
| --- | --- | --- | --- |
| boss2 | 8, 83, 5, 428 = 524 | 3, 3, 15, 7 = 28 | ends |
| castle | 13, 14, 80, 67 = 174 | 33, 19, 25, 21 = 98 | 107 |
| chateau | 0, 3, 22, 10 = 35 | 1, 4, 0, 11 = 16 | 23 |
| sfm | 124 in all | 7, 1, 5, 5 = 18 | 38 |
| dig | 4, 0, 34, 61 = 99 | 0, 4, 5, 11 = 20 | 121 |
| all 88 runs | 995 and one run that did not end | 678, all 88 end | 1,380 |

What did it:

- **Each hard foe is a step of its own.** The run asks for a save when a `slay` step's foe is dead, so six
  guards are fought once each and not all six again after each death. This alone took most off chateau, sfm
  and dig (`slay proto3` before the way past it).
- **A save the moment a giant is down, however hurt he is** (`RtcwTester::save`): boss2's helpers no longer
  cost him the boss.
- **No save while one who must live is being shot at** (`comes_to_loss` follows `fireattarget`): he could
  keep a mission that was lost a second later.
- **The venom gun is saved for a giant in sight and near** (`rtcw_tester_keys.cpp`): it ran hot on the way in.
- **Places to stand**: under the boss's line of fire in boss2, at `160 300 24` in castle, where he waits for
  the guards of the hall to come to him.

What the shared player could still take, for a session on its side: a save in the middle of a giant's fight,
once a good part of its life is gone; a `slay ... from x y z` that holds the place; and an end to two who
stand still behind a corner from each other (castle on skill 0, 196 units from `nazi7`: he stood there for
minutes on end, load after load; the plan leaves that guard out).
The numbers of a level nobody touched still swing with every run: xlabs on skill 0 cost 67 (32 in M77gk), 55 of
them in the pool on the way to `action11`, where he goes for a weapon or for health while the water harms him.
That too is a habit for the shared player.
