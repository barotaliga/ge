Status: done
Milestone: **The shared solo player holds out longer and gives up sooner**: the habits Return to Castle Wolfenstein's bot had to add on its own side are the shared player's
Exit: `kits/shooterbots/solo_*` has each habit listed here, held by a test on a made level; `campaign-play`'s sixteen runs still end; a game that worked around one of them can drop its own
Labs: `campaign-play`, before and after

Seen while Return to Castle Wolfenstein's 22 levels were played on the shared player (M77gk). It is told
as behaviour only: the shared part is under version 2 or later and that game's side under version 3, so
whoever takes this row reads this list and the shared part, never `games/shooters_edge/rtcw/`.

**Finding his way on**

1. When the thing a step is about is asleep but can be walked to, he waits beside it for ever. He should
   look for what wakes it.
2. A press, or shots at a thing, that comes to nothing from one place is tried again from the same
   place. It should be tried from another one near by, for the step itself too.
3. Something he tried for another reason a while ago is rated below its namesakes when a later step
   names it by its place. The place should count for more.
4. Asking what shuts him off searches the whole level each time, open water too. It needs a limit, or
   to be spread over turns.
5. Beside a ledge, the first place of his way may lie on top of it, where he can't get up. He pushes at
   it for good.
6. A leap that lands him beside its mark is tried again without end, though a way round is there. After
   two or three falls the way round should win.
7. While he waits for a door under water he sinks, and has to come up again before he can go through,
   on a breath that is short. He should keep his height once the door is on the move.

**Fighting**

8. He runs for health across a line of fire, or turns his back on one that shoots at him near by.
9. Losing sight of a foe for a moment (a door between them) starts the clock of a fight in vain anew,
   so he never lets that foe be.
10. He doesn't step out of sight while a gun that ran hot cools, or when a gun that has to turn before
    it shoots has come up to speed on him; and he waits long before he looks for a corner again.
11. With a gun that scatters he fights from as far off as he first sees the foe. He should close in on
    a very tough one.
12. With nobody about he loads only the gun in his hands, not the big ones he will want next.
13. Told to clear a place, he goes to where he reckons he should see the last foe from. When a wall is
    in between he stands there for good. He should go on, up to the foe.

**Going back to a save**

14. His history can repeat exactly after he goes back to an old save, as he waits one of only eleven
    different times. No two tries should be alike.
15. He saves when the level is as good as lost (an alarm heard out, a breath nearly gone), and goes back
    to that save until its tries are used up. The host should be able to say that this is no moment.

**What it became.** All fifteen are in `kits/shooterbots/solo_*` and `way.*`, each held by a test in
`tests/shooterbots_solo_habits_test.cpp`. Playing the real levels asked for five more, held there too:

- What of the level itself cost him a game (a leap that fell short, a place that kills, a lever or a prize
  that shut him in) he keeps from in the next, where there is another way; and a leap he could not come back
  from is not taken again until he has looked about for another way. A save he died from twice by the level's
  doing is given up for the one before it: luck is for fights.
- Hemmed in by something that moves he pushes at it from all sides, never over an edge.
- Standing where it hurts with no way known, he goes back to the last place that did not.
- What he tries with nothing to go by is, each time, what he has tried least.
- On what a step has him ride he stays until it leaves, whatever lies about to fetch.
- The foe a step names is let be for three seconds, not forty, when nothing hurts him; and a death with a foe
  seen in the last four seconds is that foe's doing, not the level's, so the save keeps all its tries.
- He saves as soon as the foe of a `slay` step is dead, whoever else is about and with hardly any health. Such
  a save given up costs him none of the ones before it.

`campaign-play`, sixteen levels with each of three seeds (Quake II plays the same whatever the seed). All 48
end, before and after:

| Levels | Loads before | Loads after | Played before, s | Played after, s |
| --- | --- | --- | --- | --- |
| E1M1 | 0 | 1 | 262 | 686 |
| E1M2 | 1 | 1 | 932 | 754 |
| E1M3 | 55 | 30 | 1257 | 938 |
| E1M4 | 4 | 3 | 586 | 558 |
| E1M5 | 6 | 12 | 1551 | 2417 |
| E1M6 | 8 | 7 | 1721 | 1953 |
| E1M7 | 0 | 0 | 181 | 175 |
| E1M8 | 3 | 5 | 943 | 1079 |
| Quake II demo, skill 0 | 60 | 21 | 3200 | 2580 |
| Quake II demo, skill 1 | 18 | 12 | 2707 | 2766 |
| **all** | **155** | **92** | **13338** | **13907** |

With the monsters' shots starting at their weapons' muzzles (M136, merged after these runs) the same bot has
110 loads in 13,234 s, and all 48 end; the recorded trails are of that.

One change moves every fight, so one seed says little: a level swung by thirty loads for a change that did
nothing in it. Judge the shared player by three seeds.

`games/shooters_edge/labs/solo_plans.hpp` has E1M6's steps written out now (its old one named a foe that
changes nothing), and the sixteen trails recorded anew.

Return to Castle Wolfenstein's 88 runs on it, played black-box: 87 end, with 1,137 deaths where M77gk had
1,145 in the same 87 (castle 264, chateau 35, sfm 111, dig 136, norway 104, village2 139). The one that does
not is boss2 on skill 3: he is let die 600 times there and never won. M77gs has what is needed.
