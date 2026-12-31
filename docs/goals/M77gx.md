Status: done
Milestone: **Quake's and Quake II's monsters in Return to Castle Wolfenstein's campaign** (`cr_monsters q1|q2`): each in the place of an enemy, whole, with every level still one that can be finished
Exit: the campaign's levels played to their exits by the tester with each game's monsters, and the monsters seen in their own models
Labs: `rtcw-play --monsters=q1`, `se-rtcw-level --map=escape2 --monsters=q1 --remix=<install>`

`sv_monsters q1|q2` on the campaign's server (classic remix's `cr_monsters`, from the next level on)
puts another game's monster in the place of each enemy. Who stands for whom is the table at the head
of `games/rtcw/defs/rtcw_worn_casts.cpp`:

| Enemy | Quake | Quake II |
| --- | --- | --- |
| Soldier | grunt | light guard (pistol), guard (rifle), machinegun guard (the rest) |
| Elite guard | enforcer | infantry |
| Black guard | death knight | gunner |
| Venom soldier | ogre | iron maiden |
| Zombie | zombie | light guard |
| Warrior zombie | knight | parasite |
| Loper | fiend | mutant |
| Proto-soldier | shambler | gladiator |
| Super soldier | shambler | tank |

- **A guest is worn over the character**: his place, name, side, targets, script and way of getting about
  stay, so a level's story and its counts go on. Health, speed, the choice of an attack, its wind-up,
  shots and spread, flinches, deaths, cries and frames are the monster's, off the numbers its own game
  keeps (`games/shooters_edge/games/q2/defs`, `games/q1/defs`), at this game's skill.
- **They stay themselves**: the player's own side, civilians, Helga and Heinrich, everyone in the story's
  scenes and in the last two levels, the scientists
  (soldiers by their class, with clipboards for guns), and who works a mounted gun or a parachute by his
  script.
- **Quake's zombie stays down in the end**, after getting up as this game's does: in Quake only a blast
  ends one, and a crypt here holds a dozen of them and few grenades. Quake II's guards and
  parasites, which never get up, fall once.
- **Drawn** from the other game's own packs where they are open; a monster whose model they lack (the
  shareware and the demo hold only some) is seen as the enemy it stands for, with the monster's numbers.
- **Told** in fields a campaign's body leaves empty: the guest in `model2`, its frame in `frame`; what it
  sends carries its mark in `damage_flags`, a rail or a bolt of lightning is an event of its own.

Nothing changes with `sv_monsters` empty.

**Played to their exits** by the tester, reloads in brackets, at the normal skill: Quake's monsters in
escape1 (0), escape2 (0), tram (0), village1 (0), crypt1 (7), crypt2 (2), church (0), boss1 (0), sfm (0),
factory (1), trainyard (1), swf (0), norway (8), xlabs (13), dam (4), village2 (3), chateau (1), dark (1),
castle (0) and dig (4); Quake II's in the same levels: 0, 0, 0, 0, 0, 2, 2, 0, 1, 0, 0, 0, 0, 6, 0, 0, 1, 1,
0 and 1. On the hardest, crypt1 takes 1 with Quake's and 9 with Quake II's (8 with this game's own), and crypt2
11 with Quake II's. Those crypts chose the undead's stand-ins: a parasite for each zombie and a
berserker for each warrior had the player die 600 times and never get through.

**The four levels the tester had no steps for** are in his table now, each ended at every skill with this
game's own enemies and at the normal one with each game's monsters. Reloads at the normal skill, own, Quake's,
Quake II's: forest 0, 2, 1; rocket 6, 0, 0; baseout 31, 4, 1; assault 20, 26, 0. Two of them he does not play whole:

- **forest** is a level to sneak through: one alarm rung, or the guards by the truck woken or killed, loses it, and
  he cannot sneak. He plays it with nobody seeing him and fights nobody, which shows that its triggers, its truck
  and its way out work with a monster in each guard's place, and nothing about its fights.
- **rocket** begins in a truck whose way out is a gap two units wider than he is, too narrow for his way search. He
  is set down past it.

Playing assault showed a fault that kept anyone from ending it: the pair of doors before its exit share a name,
and a script that called the name opened them and turned them back in one moment. A team of doors now answers once,
by the name its sliding parts gave the one that leads it (`rtcw_doors_finish`). That moved the recorded runs of the
other levels with such doors (dam, xlabs), recorded anew.

The other way, for `cr_monsters rtcw` in Quake and Quake II (M77gw plays them):

- **The rows it lends**: `games/rtcw/server/rtcw_lent_monsters.*`, eleven enemies, each with the figure, clips, weapon,
  sounds and numbers its own campaign gives it, and `rtcw_lent_minds.*`, five ways of deciding: gunmen who
  steady their aim, reload behind cover and throw now and then; the flamethrower's man and the giants, who walk
  on firing; the dead with claws, spirits and the warrior's shield; the loper's leap and shock. Each number of
  the module's tables is held to them by `rtcw_lent_monsters_test`, which also plays every row against a player
  standing still at three distances. The super soldier's boss health (1300) is the proto-soldier's 600 here.

A guest is as hard as the character it stands for since M159 (`cr_monsters_match`).

Tests: `rtcw_lent_monsters_test`, `rtcw_worn_casts_test`, `rtcw_campaign_guest_test`, `rtcw_guest_scene_test`.
