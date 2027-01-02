# Doom ledger: movement, aim, damage, weapons, items and things

Reference: repository niclaslindstedt/doom, commit 500b7f3b1d2cedd1a3359f51d56ecab2a140b30c, folder `DOOM/linuxdoom-1.10/`. Doom II is the same program, so its items are here too.

This half: the rules of a fight, and every thing a map can hold. A run of pictures is written as letters with the tics each is shown; `*` is a picture at full light, no number is a picture that stays.

Columns: **home** is where the piece is built (`engine`, `gen1` for `kits/gen1`, `sectors` for `kits/sectors` (rooms and walls of any sector game), `classic` for the layer every classic game shares, `module` for `games/shooters_edge/games/doom/`); **row** is the roadmap row that builds it (`docs/goals/M61.md`). Rank 1 is needed to play E1M1 from start to exit, rank 2 for the whole of Doom, rank 3 for Doom II, remix, the modern picture and the last shared features.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2027-01-02, against main `7807752a`: 245 (185 at rank 1, 22 at rank 2, 38 at rank 3).

## The body and its movement (`move.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| move.seam | the move as one row of the move seam | Doom's own move is chosen as the other games' are, and Quake's move runs on the same map | classic | M61l | missing | rank 1 |
| move.run | pushing off | the key's amount gives speed along the view only while on the ground | module | M61l | missing | rank 1 |
| move.friction | slowing down | speed times 0.90625 a tic on the ground, none in the air; stands still under a sixteenth when no key is held | module | M61l | missing | rank 1 |
| move.top | top speed | 30 units a tic along each axis; a step over 15 is made in halves | gen1 | M61l | done | rank 1; `gen1/step.cpp`; only a step east or north is halved, as recordings need |
| move.block | bodies are squares | two bodies meet when their squares overlap; lines are tested against the square | gen1 | M61l | done | rank 1; `gen1/fit.cpp` |
| move.infinite | bodies as tall as the world | nothing walks over or under another; only missiles ask for height | gen1 | M61l | done | rank 1; `gen1/fit.cpp` |
| move.step | steps up to 24 | higher ones block; missiles stop at any step above them | gen1 | M61l | done | rank 1; `gen1/fit.cpp` |
| move.drop | monsters keep from drops | no monster walks off more than 24, save those that float or may | gen1 | M61l | done | rank 1; `gen1/fit.cpp` |
| move.slide | sliding along walls | the three leading corners find the first wall, the rest of the step goes along it, three tries, then each axis alone; wall running comes of this | gen1 | M61l | done | rank 1; `gen1/slide.cpp`; two searches, not three |
| move.gravity | falling | 1 unit a tic faster each tic, 2 at the first | gen1 | M61l | done | rank 1; `gen1/step.cpp` |
| move.land | a hard landing | the view dips and the body grunts; it never hurts | module | M61l | missing | rank 1 |
| move.bob | the view bobs | by speed, 16 at most, over 20 tics; the weapon swings with it | module | M61l | missing | rank 1 |
| move.view | the eye | 41 over the feet; a step up lowers it, then it rises back | module | M61l | missing | rank 1 |
| move.dead | the eye of the dead | sinks to 6 and turns to the killer | module | M61l | missing | rank 1 |
| move.hold | held after a teleport | 18 tics without walking | module | M61l | missing | rank 1 |
| move.noclip | through walls | the cheat | module | M61r | missing | rank 2 |
| move.skull | a charging skull | flies straight, hurts what it meets, then stops; off the floor it bounces in this release, and did not in Doom II 1.7 | module | M61q | missing | rank 2; which one plays is told by the game's own recordings |
| move.bounce | the floor and ceiling | bodies stop at both; a floating one seeks its target's height 4 a tic | gen1 | M61l | done | rank 1; `gen1/step.cpp` |
| move.sky | missiles and the sky | one that hits a wall under open sky vanishes without a burst | gen1 | M61m | missing | rank 1 |
| move.exact | the same to the last bit | the original's recordings and staged runs give the same places, speeds and angles each tic | module | M61l | missing | rank 1 |
| move.lines | read from the map's own lines | so the numbers match; the 3D map carries Quake's move and the picture | gen1 | M61l | done | rank 1; `gen1/level.hpp` |
| move.assist | the easy jump, held crouch and other helps | for a body that has no jump | classic | M61x | missing | rank 2 |

## Aim, shots and sight (`aim.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| aim.auto | shots find their height | the first body that can be hit within 1024 and about 32 degrees up or down, straight ahead, then 5.6 degrees to each side | gen1 | M61l | done | rank 1; `gen1/aim.cpp` |
| aim.window | what may be aimed at | the part of a body seen over and under the edges between, its middle | gen1 | M61l | done | rank 1; `gen1/aim.cpp` |
| aim.trace | a shot's way | every line and body along it by distance; stops at a one-sided line or a closed gap | gen1 | M61l | done | rank 1; `gen1/path.cpp` |
| aim.puff | what a hit leaves | a puff 4 units before the wall, blood 10 before the body; none on the sky | module | M61m | missing | rank 1 |
| aim.spread | bullets spread | the difference of two random numbers, four times as wide for monsters | module | M61m | missing | rank 1 |
| aim.melee | a punch's reach | 64, the saw one more; turns the player to what it hits | module | M61m | missing | rank 1 |
| aim.sight | who sees whom | the table of rooms first, then a line from three quarters of the height through the tree, its opening shrinking | gen1 | M61l | done | rank 1; `gen1/sight.cpp` |
| aim.blast | a burst | falls with the square distance to the body's edge, needs sight, height never counts | gen1 | M61m | missing | rank 1 |
| aim.blast.spared | not by bursts | the cyberdemon and the spider mastermind | module | M61q | missing | rank 2 |
| aim.noise | a shot wakes monsters | the sound fills rooms through open lines; one line that stops sound lets it half through, a second ends it | gen1 | M61n | done | rank 1; `gen1/noise.cpp` |
| aim.missile | a missile starts | 32 over the feet, half a step ahead, its frames a little random; a room with no space bursts it at once | gen1 | M61m | done | rank 1; `gen1/missile.cpp` |
| aim.missile.kin | spares its own kind | an imp's ball goes through no imp but does not hurt it; the two barons count as one kind | module | M61n | missing | rank 1 |
| aim.help | the series' aim help and lag rules | for its hitscan weapons, with the original's own aim as the default | classic | M61u | missing | rank 2 |

## Damage and death (`hurt.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| hurt.skill | half on the lowest skill | what a player takes | module | M61m | missing | rank 1 |
| hurt.armour | armour | green takes a third, blue half, until it is gone | module | M61m | missing | rank 1 |
| hurt.push | a blow pushes | damage times an eighth of 100 over the body's mass; a small blow from below may throw a body forward | module | M61m | missing | rank 1 |
| hurt.saw | the saw does not push | so a monster is held | module | M61m | missing | rank 1 |
| hurt.pain | pain | by each kind's chance in 256; a charging skull never | module | M61m | missing | rank 1 |
| hurt.fight | monsters turn on each other | the one that hit becomes the target for 100 tics; the arch-vile is never one | module | M61n | missing | rank 1 |
| hurt.death | death | falls, can be walked over, its height a quarter; the count goes up; frames a little random | module | M61m | missing | rank 1 |
| hurt.gib | torn apart | when health falls under minus what it began with | module | M61m | missing | rank 1 |
| hurt.drop | what the dead leave | a clip, a shotgun or a chaingun, holding half | module | M61n | missing | rank 1 |
| hurt.god | god mode | stops all under 1000 | module | M61r | missing | rank 2 |
| hurt.barrel | barrels | 20 health, burst for 128 and set others off; the blame goes to who shot first | module | M61m | missing | rank 1 |
| hurt.red | the red view and the face's turn | from the blow and where it came from | module | M61j | missing | rank 1 |
| hurt.keys.drop | a dead player's keys and weapon | none fall; the body stays | module | M61u | missing | rank 2 |

## Weapons (`weapon.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| weapon.change | changing | the old one sinks 6 a tic, the new one rises as fast | module | M61m | missing | rank 1 |
| weapon.out | out of ammunition | takes the best it can use: plasma, super shotgun, chaingun, shotgun, pistol, chainsaw, rockets, BFG, fist | module | M61m | missing | rank 1 |
| weapon.refire | held fire | the first bullet of pistol and chaingun is exact, the next spread | module | M61m | missing | rank 1 |
| weapon.flash | the flash | its own picture over the weapon at full light, and the whole room brighter by one or two bands | module | M61j | missing | rank 1 |
| weapon.bob | swinging | the weapon swings as the player walks and stands still as it fires | module | M61j | missing | rank 1 |
| weapon.auto | fire held through a change | rockets and the BFG wait for a new press | module | M61m | missing | rank 1 |
| weapon.fist | fist | 2 to 20, ten times that with berserk; frames 4, 4, 5, 4, 5 tics | module | M61m | missing | rank 1 |
| weapon.chainsaw | chainsaw | 2 to 20 each 4 tics, reach 65, pulls toward the target; idles loudly | module | M61m | missing | rank 1 |
| weapon.pistol | pistol | 5, 10 or 15; frames 4, 6, 4, 5 tics | module | M61m | missing | rank 1 |
| weapon.shotgun | shotgun | 7 pellets, 1 shell; 37 tics a shot | module | M61m | missing | rank 1 |
| weapon.supershotgun | super shotgun | 20 pellets with a wide spread, 2 shells; 57 tics a shot; Doom II | module | M61z | missing | rank 3 |
| weapon.chaingun | chaingun | two bullets in 8 tics | module | M61m | missing | rank 1 |
| weapon.rocket | rocket launcher | 20 to 160 and a burst of 128; 20 tics a shot | module | M61m | missing | rank 1 |
| weapon.plasma | plasma gun | 5 to 40 a shot each 3 tics, 20 to cool | module | M61q | missing | rank 2; not in the shareware game |
| weapon.bfg | BFG9000 | 40 cells; the ball 100 to 800, then 40 unseen lines from the player over 90 degrees, 15 to 120 each | module | M61q | missing | rank 2; not in the shareware game |
| weapon.lent | its weapons as rows the other games take | name, shots, ammunition, pictures and sounds said once | classic | M61a | missing | rank 3 |

## Ammunition, items and powers (`item.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| item.touch | taking a thing | by touch, from 8 under the feet to the body's height | module | M61m | missing | rank 1 |
| item.bullets | bullets | 50 to start, 200 at most; clip 10, box 50 | module | M61m | missing | rank 1 |
| item.shells | shells | 50 at most; 4 or 20 | module | M61m | missing | rank 1 |
| item.rockets | rockets | 50 at most; 1 or 5 | module | M61m | missing | rank 1 |
| item.cells | cells | 300 at most; 20 or 100 | module | M61m | missing | rank 1 |
| item.backpack | backpack | twice the most, and one clip of each | module | M61m | missing | rank 1 |
| item.weapons | a weapon picked up | two clips with it, one from a dead monster, five in a deathmatch where it stays; changed to at once if new | module | M61m | missing | rank 1 |
| item.armour.green | green armour | 100, if less is worn | module | M61m | missing | rank 1 |
| item.armour.blue | blue armour | 200 | module | M61m | missing | rank 1 |
| item.armour.bonus | armour bonus | 1 more, up to 200 | module | M61m | missing | rank 1 |
| item.health.bonus | health bonus | 1 more, up to 200 | module | M61m | missing | rank 1 |
| item.stimpack | stimpack | 10, up to 100 | module | M61m | missing | rank 1 |
| item.medikit | medikit | 25, up to 100 | module | M61m | missing | rank 1 |
| item.soulsphere | soulsphere | 100 more, up to 200 | module | M61m | missing | rank 1 |
| item.megasphere | megasphere | 200 health and 200 armour; Doom II | module | M61z | missing | rank 3 |
| item.berserk | berserk | health to 100 at least, the fist out, ten times its blow until the level ends | module | M61m | missing | rank 1 |
| item.invulnerability | invulnerability | 30 seconds | module | M61m | missing | rank 1 |
| item.invisibility | partial invisibility | 60 seconds; monsters aim badly | module | M61m | missing | rank 1 |
| item.suit | radiation suit | 60 seconds | module | M61m | missing | rank 1 |
| item.visor | light visor | 120 seconds | module | M61m | missing | rank 1 |
| item.map | computer map | until the level ends | module | M61r | missing | rank 2 |
| item.keys | six keys | card and skull in three colours, either opens; stay in a net game | module | M61k | missing | rank 1 |
| item.count | items counted | bonuses, spheres and powers count toward the level's items | module | M61o | missing | rank 1 |
| item.respawn | things come back | 30 seconds after, in the second deathmatch; never spheres of invulnerability and invisibility | classic | M61u | missing | rank 2; Quake and Quake III Arena each have their own: one shared piece, times handed in |
| item.lent | its items as rows the other games take | by role, with pictures, words and sounds | classic | M61a | missing | rank 3 |

## How a monster thinks (`ai.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| ai.state | a thing is a run of pictures | each state has a picture, a time in tics, an action and the next state; a state may last for ever or nothing | gen1 | M61n | done | rank 1; `gen1/cast.cpp`; the runs of pictures are the engine's (`engine.runs`); what a step does is the kit's |
| ai.look | waiting | looks for a player in sight ahead, or behind when nearer than 64, or wakes at a noise; a mark on the thing makes it wait for sight even after noise | gen1 | M61n | done | rank 1; `gen1/monster.cpp`; in a single game about one in four looks for nobody the first time |
| ai.look.order | which player is found | looks at two players a try, going round | gen1 | M61n | done | rank 1; `gen1/monster.cpp` |
| ai.chase | walking after its target | 8 ways of walking, turned toward a step of 45 degrees at a time, a new way after a few steps or at a wall, the straight way first and back last | gen1 | M61n | done | rank 1; `gen1/monster.cpp` |
| ai.door | opening doors as it walks | a blocked step sets off the line that blocks, if monsters may use it | gen1 | M61n | done | rank 1; `gen1/monster.cpp`; the game's `Cast::use_line` says what opens |
| ai.melee | near enough to strike | within 64 less 20 and the target's width, and in sight | gen1 | M61n | done | rank 1; `gen1/monster.cpp` |
| ai.missile | whether to shoot | by distance: nearer is likelier, at most 200 in 256 against; each kind may change the distance | gen1 | M61n | done | rank 1; `gen1/monster.cpp`; a kind's own distance is `Kind::counts_as` |
| ai.missile.kinds | each kind's own chance | the arch-vile only within 896, the revenant not within 196, the cyberdemon, spider and lost soul twice as often | module | M61q | missing | rank 2 |
| ai.just.hit | answers a hit at once | the first chance after pain shoots | gen1 | M61n | done | rank 1; `gen1/monster.cpp` |
| ai.just.shot | walks between shots | but on the highest skill | gen1 | M61n | done | rank 1; `gen1/monster.cpp` |
| ai.threshold | keeps to one target | 100 tics after it was hurt | gen1 | M61n | done | rank 1; `gen1/monster.cpp`; the game sets it |
| ai.sleep | tries again for a player | when its target is dead or gone it goes back to waiting | gen1 | M61n | done | rank 1; `gen1/monster.cpp` |
| ai.fast | the highest skill and `-fast` | demons twice as fast, three kinds of ball at speed 20, no wait between shots | module | M61o | missing | rank 1 |
| ai.respawn | monsters that come back | the highest skill and `-respawn`: after 12 seconds at least, where they first stood, in green fog | module | M61o | missing | rank 1 |
| ai.float | those that fly | float up or down toward their target | gen1 | M61q | missing | rank 2 |
| ai.shadow | a target half unseen | the aim strays | gen1 | M61n | done | rank 1; `gen1/monster.cpp`, `missile.cpp` |
| ai.raise | raised from the dead | the death run backward, then it walks; the original can raise a crushed one that walks through bodies: kept | module | M61z | missing | rank 3 |
| ai.count | kills counted | a raised monster counts again and a skull spat by a pain elemental does too, as in the original | module | M61o | missing | rank 1 |
| ai.sounds | waking, hurt, death and idle sounds | several to pick from for some kinds; the two big ones heard at full strength everywhere | module | M61n | missing | rank 1 |
| ai.parts | the part each plays for the other games | the series' pairing by parts | classic | M61b | missing | rank 3 |

## Monsters (`mon.*`): numbers and runs of pictures (letters, then tics each)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| mon.zombieman | zombieman (kind 3004, sprite `POSS`) | health 20, speed 8 a step, 40 wide, 56 high, pain 200 in 256, mass 100; one bullet, 3 to 15; drops a clip; stands: AB 10; walks: AABBCCDD 4; hurt: GG 3; shoots: E 10, F 8 (fires), E 8; dies: HI 5 (cries), J 5 (no longer blocks), K 5, L; torn: MN 5 (splashes), O 5 (no longer blocks), PQRST 5, U; raised: KJIH 5 | module | M61n | missing | rank 1 |
| mon.sergeant | sergeant (kind 9, sprite `SPOS`) | health 30, speed 8 a step, 40 wide, 56 high, pain 170 in 256, mass 100; three pellets, 3 to 15 each; drops a shotgun; stands: AB 10; walks: AABBCCDD 3; hurt: GG 3; shoots: EF* 10 (fires), E 10; dies: HI 5 (cries), J 5 (no longer blocks), K 5, L; torn: MN 5 (splashes), O 5 (no longer blocks), PQRST 5, U; raised: LKJIH 5 | module | M61n | missing | rank 1 |
| mon.imp | imp (kind 3001, sprite `TROO`) | health 60, speed 8 a step, 40 wide, 56 high, pain 200 in 256, mass 100; claws 3 to 24, or a ball; stands: AB 10; walks: AABBCCDD 3; hurt: HH 2; strikes: EF 8, G 6 (claws or throws); shoots: EF 8, G 6 (claws or throws); dies: IJ 8 (cries), KL 6 (no longer blocks), M; torn: NO 5 (splashes), PQ 5 (no longer blocks), RST 5, U; raised: ML 8, KJI 6 | module | M61n | missing | rank 1 |
| mon.demon | demon (kind 3002, sprite `SARG`) | health 150, speed 10 a step, 60 wide, 56 high, pain 180 in 256, mass 400; bites 4 to 40; stands: AB 10; walks: AABBCCDD 2; hurt: HH 2; strikes: EFG 8 (bites); dies: IJ 8 (cries), KL 4 (no longer blocks), M 4, N; raised: NMLKJI 5 | module | M61n | missing | rank 1 |
| mon.spectre | spectre (kind 58, sprite `SARG`) | health 150, speed 10 a step, 60 wide, 56 high, pain 180 in 256, mass 400; a demon with the shadow look; stands: AB 10; walks: AABBCCDD 2; hurt: HH 2; strikes: EFG 8 (bites); dies: IJ 8 (cries), KL 4 (no longer blocks), M 4, N; raised: NMLKJI 5 | module | M61n | missing | rank 1 |
| mon.baron_of_hell | baron of hell (kind 3003, sprite `BOSS`) | health 1000, speed 8 a step, 48 wide, 64 high, pain 50 in 256, mass 1000; claws 10 to 80, or a green ball; stands: AB 10; walks: AABBCCDD 3; hurt: HH 2; strikes: EFG 8 (claws or throws); shoots: EFG 8 (claws or throws); dies: IJ 8 (cries), KL 8 (no longer blocks), MN 8, O (asks if it was the last); raised: ONMLKJI 8 | module | M61n | missing | rank 1 |
| mon.cacodemon | cacodemon (kind 3005, sprite `HEAD`) | health 400, speed 8 a step, 62 wide, 56 high, pain 128 in 256, mass 400; bites 10 to 60, or spits a ball; flies; stands: A 10; walks: A 3; hurt: EE 3, F 6; shoots: BCD* 5 (bites or spits); dies: GH 8 (cries), IJK 8 (no longer blocks), L; raised: LKJIHG 8 | module | M61q | missing | rank 2 |
| mon.lost_soul | lost soul (kind 3006, sprite `SKUL`) | health 100, speed 8 a step, 32 wide, 56 high, pain 256 in 256, mass 50; charges at 20 a tic, 3 to 24; flies; its blows count no kill; stands: A*B* 10; walks: A*B* 6; hurt: E*E* 3; shoots: C* 10, D* 4 (charges), C*D* 4; dies: F*G* 6 (cries), H*I* 6 (no longer blocks), JK 6 | module | M61q | missing | rank 2 |
| mon.spider_mastermind | spider mastermind (kind 7, sprite `SPID`) | health 3000, speed 12 a step, 256 wide, 100 high, pain 40 in 256, mass 1000; three pellets again and again while it sees; stands: AB 10; walks: A 3 (steps), ABBC 3 (steps), CDDE 3 (steps), EFF 3; hurt: IIA 3 (steps); shoots: A* 20, G* 4 (fires), H* 4 (fires), H* 1 (goes on if it sees); dies: J 20 (cries), K 10 (no longer blocks), LMNOPQR 10, S 30, S (asks if it was the last) | module | M61q | missing | rank 2 |
| mon.cyberdemon | cyberdemon (kind 16, sprite `CYBR`) | health 4000, speed 16 a step, 80 wide, 110 high, pain 20 in 256, mass 1000; three rockets; stands: AB 10; walks: A 3 (steps), ABBCCD 3 (steps), D 3; hurt: G 10, A 3 (steps); shoots: E 6, F 12 (fires a rocket), EF 12 (fires a rocket), EF 12 (fires a rocket), A 3 (steps); dies: HI 10 (cries), JKLM 10 (no longer blocks), NO 10, P 30, P (asks if it was the last) | module | M61q | missing | rank 2 |
| mon.chaingunner | chaingunner (kind 65, sprite `CPOS`) | health 70, speed 8 a step, 40 wide, 56 high, pain 170 in 256, mass 100; a bullet each 4 tics while it sees; drops a chaingun; stands: AB 10; walks: AABBCCDD 3; hurt: GG 3; shoots: E 10, F* 4 (fires), E* 4 (fires), F 1 (goes on if it sees); dies: HI 5 (cries), J 5 (no longer blocks), KLM 5, N; torn: OP 5 (splashes), Q 5 (no longer blocks), RS 5, T; raised: NMLKJIH 5 | module | M61z | missing | rank 3 |
| mon.hell_knight | hell knight (kind 69, sprite `BOS2`) | health 500, speed 8 a step, 48 wide, 64 high, pain 50 in 256, mass 1000; as the baron; stands: AB 10; walks: AABBCCDD 3; hurt: HH 2; strikes: EFG 8 (claws or throws); shoots: EFG 8 (claws or throws); dies: IJ 8 (cries), KL 8 (no longer blocks), MN 8, O; raised: ONMLKJI 8 | module | M61z | missing | rank 3 |
| mon.revenant | revenant (kind 66, sprite `SKEL`) | health 300, speed 10 a step, 40 wide, 56 high, pain 100 in 256, mass 500; punches 6 to 60, or a rocket; some of them turn after the player; stands: AB 10; walks: AABBCCDDEEFF 2; hurt: LL 5; strikes: G 0, G 6 (swings), HI 6 (punches); shoots: J* 0, J*K 10 (fires), K 10; dies: LMN 7 (cries), O 7 (no longer blocks), P 7, Q; raised: QPONML 5 | module | M61z | missing | rank 3 |
| mon.mancubus | mancubus (kind 67, sprite `FATT`) | health 600, speed 8 a step, 96 wide, 64 high, pain 80 in 256, mass 1000; three times two fire balls; stands: AB 15; walks: AABBCCDDEEFF 4; hurt: JJ 3; shoots: G 20 (raises its arms), H* 10 (two shots, right), IG 5, H* 10 (two shots, left), IG 5, H* 10 (two shots, ahead), IG 5; dies: KL 6 (cries), M 6 (no longer blocks), NOPQRS 6, T (asks if it was the last); raised: RQPONMLK 5 | module | M61z | missing | rank 3 |
| mon.arachnotron | arachnotron (kind 68, sprite `BSPI`) | health 500, speed 12 a step, 128 wide, 64 high, pain 128 in 256, mass 600; plasma again and again while it sees; stands: AB 10; walks: A 20, A 3 (steps), ABBCCD 3 (steps), DEEFF 3; hurt: IIA 3 (steps); shoots: A* 20, G* 4 (fires), H* 4, H* 1 (goes on if it sees); dies: J 20 (cries), K 7 (no longer blocks), LMNO 7, P (asks if it was the last); raised: PONMLKJ 5, A 3 (steps) | module | M61z | missing | rank 3 |
| mon.pain_elemental | pain elemental (kind 71, sprite `PAIN`) | health 400, speed 8 a step, 62 wide, 56 high, pain 128 in 256, mass 400; spits lost souls, none when 21 are about; three as it dies; stands: A 10; walks: AABBCC 3; hurt: GG 6; shoots: DEF* 5, F* 0 (spits a skull); dies: H*I* 8 (cries), J*K*L* 8 (three skulls), M* 8; raised: MLKJIH 8 | module | M61z | missing | rank 3 |
| mon.arch_vile | arch-vile (kind 64, sprite `VILE`) | health 700, speed 15 a step, 40 wide, 56 high, pain 10 in 256, mass 500; a fire that hits for 20 and bursts for 70 if it still sees; looks for the dead at every step and raises them; stands: AB 10; walks: AABBCCDDEEFF 2; hurt: QQ 5; shoots: G* 0 (begins), G* 10, H* 8 (lays fire), I*J*K*L*M*N*O* 8 (strikes), P* 20; dies: QR 7 (cries), S 7 (no longer blocks), TUVW 7, XY 5, Z | module | M61z | missing | rank 3 |
| mon.SS_soldier | SS soldier (kind 84, sprite `SSWV`) | health 50, speed 8 a step, 40 wide, 56 high, pain 170 in 256, mass 100; as the chaingunner; in the two secret levels; drops a clip; stands: AB 10; walks: AABBCCDD 3; hurt: HH 3; shoots: EF 10, G* 4 (fires), F 6, G* 4 (fires), F 1 (goes on if it sees); dies: IJ 5 (cries), K 5 (no longer blocks), L 5, M; torn: NO 5 (splashes), P 5 (no longer blocks), QRSTU 5, V; raised: MLKJI 5 | module | M61z | missing | rank 3 |
| mon.hanging_figure | hanging figure (kind 72, sprite `KEEN`) | health 100, speed 0 a step, 32 wide, 72 high, pain 256 in 256, mass so heavy it never moves; does nothing; the last one dead opens a door; stands: A; hurt: M 4, M 8, A; dies: ABC 6 (cries), DEFGHIJK 6 (asks if it was the last), L | module | M61z | missing | rank 3 |
| mon.the_brain | the brain (kind 88, sprite `BBRN`) | health 250, speed 0 a step, 32 wide, 16 high, pain 255 in 256, mass so heavy it never moves; does nothing; dead it ends the game; stands: A; hurt: B 36 (cries), A; dies: A 100 (rockets burst), AA 10, A (ends the level) | module | M61z | missing | rank 3 |
| mon.the_cube_thrower | the cube thrower (kind 89, sprite `SSWV`) | throws a cube to each goal in turn, every one or two seconds by skill | module | M61z | missing | rank 3 |

## Shots and short-lived things (`fx.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| fx.imp_s_ball | imp's ball (sprite `BAL1`) | speed 10, 12 wide, 8 high, 3 times 1 to 8; flies: A*B* 4; bursts: C*D*E* 6 | module | M61n | missing | rank 1 |
| fx.baron_s_ball | baron's ball (sprite `BAL7`) | speed 15, 12 wide, 8 high, 8 times 1 to 8; flies: A*B* 4; bursts: C*D*E* 6 | module | M61n | missing | rank 1 |
| fx.cacodemon_s_ball | cacodemon's ball (sprite `BAL2`) | speed 10, 12 wide, 8 high, 5 times 1 to 8; flies: A*B* 4; bursts: C*D*E* 6 | module | M61q | missing | rank 2 |
| fx.rocket | rocket (sprite `MISL`) | speed 20, 22 wide, 8 high, 20 times 1 to 8; flies: A* 1; bursts: B* 8 (bursts), C* 6, D* 4 | module | M61m | missing | rank 1 |
| fx.plasma_shot | plasma shot (sprite `PLSS`) | speed 25, 26 wide, 8 high, 5 times 1 to 8; flies: A*B* 6; bursts: A*B*C*D*E* 4 | module | M61q | missing | rank 2 |
| fx.bfg_ball | BFG ball (sprite `BFS1`) | speed 25, 26 wide, 8 high, 100 times 1 to 8; flies: A*B* 4; bursts: A*B*C* 8 (40 lines), D*E*F* 8 | module | M61q | missing | rank 2 |
| fx.bfg_s_green_mark_on_each_body_its_lines_hit | BFG's green mark on each body its lines hit (sprite `BFE2`) | plays: A*B*C*D* 8 | module | M61q | missing | rank 2 |
| fx.revenant_s_rocket | revenant's rocket (sprite `FATB`) | speed 10, 22 wide, 8 high, 10 times 1 to 8; flies: A* 2 (turns toward its goal), B* 2 (turns toward its goal); bursts: A* 8, B* 6, C* 4 | module | M61z | missing | rank 3 |
| fx.its_smoke | its smoke (sprite `PUFF`) | plays: BCBCD 4 | module | M61z | missing | rank 3 |
| fx.mancubus_ball | mancubus' ball (sprite `MANF`) | speed 20, 12 wide, 8 high, 8 times 1 to 8; flies: A*B* 4; bursts: B* 8, C* 6, D* 4 | module | M61z | missing | rank 3 |
| fx.arachnotron_s_shot | arachnotron's shot (sprite `APLS`) | speed 25, 26 wide, 8 high, 5 times 1 to 8; flies: A*B* 5; bursts: A*B*C*D*E* 5 | module | M61z | missing | rank 3 |
| fx.arch_vile_s_fire | arch-vile's fire (sprite `FIRE`) | plays: A*B*A*B*C*B*C*B*C*D*C*D*C*D*E*D*E*D*E*F*E*F*E*F*G*H*G*H*G*H* 2 | module | M61z | missing | rank 3 |
| fx.monster_cube | monster cube (sprite `BOSF`) | speed 10, 12 wide, 32 high, 3 times 1 to 8; plays: A*B*C*D* 3 | module | M61z | missing | rank 3 |
| fx.the_cube_s_fire | the cube's fire (sprite `FIRE`) | plays: A*B*C*D*E*F*G*H* 4 | module | M61z | missing | rank 3 |
| fx.a_bullet_s_puff | a bullet's puff (sprite `PUFF`) | plays: A*BCD 4 | module | M61m | missing | rank 1 |
| fx.blood | blood, in three sizes by the blow (sprite `BLUD`) | plays: CBA 8 | module | M61m | missing | rank 1 |
| fx.teleport_fog | teleport fog (sprite `TFOG`) | plays: A*B*A*B*C*D*E*F*G*H*I*J* 6 | module | M61k | missing | rank 1 |
| fx.an_item_s_return | an item's return (sprite `IFOG`) | plays: A*B*A*B*C*D*E* 6 | module | M61u | missing | rank 2 |

## Things on the floor and for show (`thing.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| thing.place | things stand as the map says | place, way and flags from the map, on the floor or hung from the ceiling; an unknown kind stops the original | module | M61i | missing | rank 1; ours leaves it out with a line |
| thing.barrel | barrel (kind 2035, sprite `BAR1`) | 20 health, 20 wide, 42 high; burst: A*B* 5 (cries), C* 5, D* 10 (bursts), E* 10 | module | M61m | missing | rank 1 |
| thing.green_armour | green armour (kind 2018, sprite `ARM1`) | does not block; taken by touch, pictures A 6, B* 7 | module | M61i | missing | rank 1 |
| thing.blue_armour | blue armour (kind 2019, sprite `ARM2`) | does not block; taken by touch, pictures AB* 6 | module | M61i | missing | rank 1 |
| thing.health_bonus | health bonus (kind 2014, sprite `BON1`) | does not block; taken by touch, pictures ABCDCB 6 | module | M61i | missing | rank 1 |
| thing.armour_bonus | armour bonus (kind 2015, sprite `BON2`) | does not block; taken by touch, pictures ABCDCB 6 | module | M61i | missing | rank 1 |
| thing.blue_card | blue card (kind 5, sprite `BKEY`) | does not block; taken by touch, pictures AB* 10 | module | M61i | missing | rank 1 |
| thing.red_card | red card (kind 13, sprite `RKEY`) | does not block; taken by touch, pictures AB* 10 | module | M61i | missing | rank 1 |
| thing.yellow_card | yellow card (kind 6, sprite `YKEY`) | does not block; taken by touch, pictures AB* 10 | module | M61i | missing | rank 1 |
| thing.yellow_skull | yellow skull (kind 39, sprite `YSKU`) | does not block; taken by touch, pictures AB* 10 | module | M61i | missing | rank 1 |
| thing.red_skull | red skull (kind 38, sprite `RSKU`) | does not block; taken by touch, pictures AB* 10 | module | M61i | missing | rank 1 |
| thing.blue_skull | blue skull (kind 40, sprite `BSKU`) | does not block; taken by touch, pictures AB* 10 | module | M61i | missing | rank 1 |
| thing.stimpack | stimpack (kind 2011, sprite `STIM`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.medikit | medikit (kind 2012, sprite `MEDI`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.soulsphere | soulsphere (kind 2013, sprite `SOUL`) | does not block; taken by touch, pictures A*B*C*D*C*B* 6 | module | M61i | missing | rank 1 |
| thing.invulnerability | invulnerability (kind 2022, sprite `PINV`) | does not block; taken by touch, pictures A*B*C*D* 6 | module | M61i | missing | rank 1 |
| thing.berserk | berserk (kind 2023, sprite `PSTR`) | does not block; taken by touch, pictures A* | module | M61i | missing | rank 1 |
| thing.partial_invisibility | partial invisibility (kind 2024, sprite `PINS`) | does not block; taken by touch, pictures A*B*C*D* 6 | module | M61i | missing | rank 1 |
| thing.radiation_suit | radiation suit (kind 2025, sprite `SUIT`) | does not block; taken by touch, pictures A* | module | M61i | missing | rank 1 |
| thing.computer_map | computer map (kind 2026, sprite `PMAP`) | does not block; taken by touch, pictures A*B*C*D*C*B* 6 | module | M61i | missing | rank 1 |
| thing.light_visor | light visor (kind 2045, sprite `PVIS`) | does not block; taken by touch, pictures A*B 6 | module | M61i | missing | rank 1 |
| thing.megasphere | megasphere (kind 83, sprite `MEGA`) | does not block; taken by touch, pictures A*B*C*D* 6 | module | M61z | missing | rank 3 |
| thing.clip | clip (kind 2007, sprite `CLIP`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.box_of_bullets | box of bullets (kind 2048, sprite `AMMO`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.rocket | rocket (kind 2010, sprite `ROCK`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.box_of_rockets | box of rockets (kind 2046, sprite `BROK`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.cell | cell (kind 2047, sprite `CELL`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.cell_pack | cell pack (kind 17, sprite `CELP`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.shells | shells (kind 2008, sprite `SHEL`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.box_of_shells | box of shells (kind 2049, sprite `SBOX`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.backpack | backpack (kind 8, sprite `BPAK`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.bfg | BFG9000 (kind 2006, sprite `BFUG`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.chaingun | chaingun (kind 2002, sprite `MGUN`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.chainsaw | chainsaw (kind 2005, sprite `CSAW`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.rocket_launcher | rocket launcher (kind 2003, sprite `LAUN`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.plasma_gun | plasma gun (kind 2004, sprite `PLAS`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.shotgun | shotgun (kind 2001, sprite `SHOT`) | does not block; taken by touch, pictures A | module | M61i | missing | rank 1 |
| thing.super_shotgun | super shotgun (kind 82, sprite `SGN2`) | does not block; taken by touch, pictures A | module | M61z | missing | rank 3 |
| thing.tall_lamp | tall lamp (kind 85, sprite `TLMP`) | blocks, 32 wide, 16 high; pictures A*B*C*D* 4 | module | M61z | missing | rank 3 |
| thing.short_lamp | short lamp (kind 86, sprite `TLP2`) | blocks, 32 wide, 16 high; pictures A*B*C*D* 4 | module | M61z | missing | rank 3 |
| thing.floor_lamp | floor lamp (kind 2028, sprite `COLU`) | blocks, 32 wide, 16 high; pictures A* | module | M61i | missing | rank 1 |
| thing.tall_green_column | tall green column (kind 30, sprite `COL1`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.short_green_column | short green column (kind 31, sprite `COL2`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.tall_red_column | tall red column (kind 32, sprite `COL3`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.short_red_column | short red column (kind 33, sprite `COL4`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.red_column_with_a_skull | red column with a skull (kind 37, sprite `COL6`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.green_column_with_a_heart | green column with a heart (kind 36, sprite `COL5`) | blocks, 32 wide, 16 high; pictures AB 14 | module | M61i | missing | rank 1 |
| thing.evil_eye | evil eye (kind 41, sprite `CEYE`) | blocks, 32 wide, 16 high; pictures A*B*C*B* 6 | module | M61i | missing | rank 1 |
| thing.floating_skull_rock | floating skull rock (kind 42, sprite `FSKU`) | blocks, 32 wide, 16 high; pictures A*B*C* 6 | module | M61i | missing | rank 1 |
| thing.burnt_tree | burnt tree (kind 43, sprite `TRE1`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.tall_blue_torch | tall blue torch (kind 44, sprite `TBLU`) | blocks, 32 wide, 16 high; pictures A*B*C*D* 4 | module | M61i | missing | rank 1 |
| thing.tall_green_torch | tall green torch (kind 45, sprite `TGRN`) | blocks, 32 wide, 16 high; pictures A*B*C*D* 4 | module | M61i | missing | rank 1 |
| thing.tall_red_torch | tall red torch (kind 46, sprite `TRED`) | blocks, 32 wide, 16 high; pictures A*B*C*D* 4 | module | M61i | missing | rank 1 |
| thing.short_blue_torch | short blue torch (kind 55, sprite `SMBT`) | blocks, 32 wide, 16 high; pictures A*B*C*D* 4 | module | M61i | missing | rank 1 |
| thing.short_green_torch | short green torch (kind 56, sprite `SMGT`) | blocks, 32 wide, 16 high; pictures A*B*C*D* 4 | module | M61i | missing | rank 1 |
| thing.short_red_torch | short red torch (kind 57, sprite `SMRT`) | blocks, 32 wide, 16 high; pictures A*B*C*D* 4 | module | M61i | missing | rank 1 |
| thing.stalagmite | stalagmite (kind 47, sprite `SMIT`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.tall_techno_column | tall techno column (kind 48, sprite `ELEC`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.candle | candle (kind 34, sprite `CAND`) | does not block; pictures A* | module | M61i | missing | rank 1 |
| thing.candelabra | candelabra (kind 35, sprite `CBRA`) | blocks, 32 wide, 16 high; pictures A* | module | M61i | missing | rank 1 |
| thing.hung_body_twitching | hung body, twitching (kind 49, sprite `GOR1`) | blocks, 32 wide, 68 high; hangs from the ceiling; pictures A 10, B 15, C 8, B 6 | module | M61i | missing | rank 1 |
| thing.hung_body_arms_out | hung body, arms out (kind 50, sprite `GOR2`) | blocks, 32 wide, 84 high; hangs from the ceiling; pictures A | module | M61i | missing | rank 1 |
| thing.hung_body_one_leg | hung body, one leg (kind 51, sprite `GOR3`) | blocks, 32 wide, 84 high; hangs from the ceiling; pictures A | module | M61i | missing | rank 1 |
| thing.hung_pair_of_legs | hung pair of legs (kind 52, sprite `GOR4`) | blocks, 32 wide, 68 high; hangs from the ceiling; pictures A | module | M61i | missing | rank 1 |
| thing.hung_leg | hung leg (kind 53, sprite `GOR5`) | blocks, 32 wide, 52 high; hangs from the ceiling; pictures A | module | M61i | missing | rank 1 |
| thing.hung_body_arms_out_does_not_block | hung body, arms out (does not block) (kind 59, sprite `GOR2`) | does not block; hangs from the ceiling; pictures A | module | M61i | missing | rank 1 |
| thing.hung_pair_of_legs_does_not_block | hung pair of legs (does not block) (kind 60, sprite `GOR4`) | does not block; hangs from the ceiling; pictures A | module | M61i | missing | rank 1 |
| thing.hung_body_one_leg_does_not_block | hung body, one leg (does not block) (kind 61, sprite `GOR3`) | does not block; hangs from the ceiling; pictures A | module | M61i | missing | rank 1 |
| thing.hung_leg_does_not_block | hung leg (does not block) (kind 62, sprite `GOR5`) | does not block; hangs from the ceiling; pictures A | module | M61i | missing | rank 1 |
| thing.hung_body_twitching_does_not_block | hung body, twitching (does not block) (kind 63, sprite `GOR1`) | does not block; hangs from the ceiling; pictures A 10, B 15, C 8, B 6 | module | M61i | missing | rank 1 |
| thing.dead_cacodemon | dead cacodemon (kind 22, sprite `HEAD`) | does not block; pictures L | module | M61i | missing | rank 1 |
| thing.dead_player | dead player (kind 15, sprite `PLAY`) | does not block; pictures N | module | M61i | missing | rank 1 |
| thing.dead_zombieman | dead zombieman (kind 18, sprite `POSS`) | does not block; pictures L | module | M61i | missing | rank 1 |
| thing.dead_demon | dead demon (kind 21, sprite `SARG`) | does not block; pictures N | module | M61i | missing | rank 1 |
| thing.dead_lost_soul_gone_at_once | dead lost soul (gone at once) (kind 23, sprite `SKUL`) | does not block; pictures K 6 | module | M61i | missing | rank 1 |
| thing.dead_imp | dead imp (kind 20, sprite `TROO`) | does not block; pictures M | module | M61i | missing | rank 1 |
| thing.dead_sergeant | dead sergeant (kind 19, sprite `SPOS`) | does not block; pictures L | module | M61i | missing | rank 1 |
| thing.torn_player | torn player (kind 10, sprite `PLAY`) | does not block; pictures W | module | M61i | missing | rank 1 |
| thing.torn_player_second_kind | torn player, second kind (kind 12, sprite `PLAY`) | does not block; pictures W | module | M61i | missing | rank 1 |
| thing.five_skulls_on_a_pole | five skulls on a pole (kind 28, sprite `POL2`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.pool_of_blood_and_flesh | pool of blood and flesh (kind 24, sprite `POL5`) | does not block; pictures A | module | M61i | missing | rank 1 |
| thing.skull_on_a_pole | skull on a pole (kind 27, sprite `POL4`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.pile_of_skulls_and_candles | pile of skulls and candles (kind 29, sprite `POL3`) | blocks, 32 wide, 16 high; pictures A*B* 6 | module | M61i | missing | rank 1 |
| thing.impaled_body | impaled body (kind 25, sprite `POL1`) | blocks, 32 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.impaled_body_twitching | impaled body, twitching (kind 26, sprite `POL6`) | blocks, 32 wide, 16 high; pictures A 6, B 8 | module | M61i | missing | rank 1 |
| thing.large_brown_tree | large brown tree (kind 54, sprite `TRE2`) | blocks, 64 wide, 16 high; pictures A | module | M61i | missing | rank 1 |
| thing.burning_barrel | burning barrel (kind 70, sprite `FCAN`) | blocks, 32 wide, 16 high; pictures A*B*C* 4 | module | M61z | missing | rank 3 |
| thing.hung_body_no_guts | hung body, no guts (kind 73, sprite `HDB1`) | blocks, 32 wide, 88 high; hangs from the ceiling; pictures A | module | M61z | missing | rank 3 |
| thing.hung_body_no_guts_or_brain | hung body, no guts or brain (kind 74, sprite `HDB2`) | blocks, 32 wide, 88 high; hangs from the ceiling; pictures A | module | M61z | missing | rank 3 |
| thing.hung_torso_looking_down | hung torso, looking down (kind 75, sprite `HDB3`) | blocks, 32 wide, 64 high; hangs from the ceiling; pictures A | module | M61z | missing | rank 3 |
| thing.hung_torso_open_skull | hung torso, open skull (kind 76, sprite `HDB4`) | blocks, 32 wide, 64 high; hangs from the ceiling; pictures A | module | M61z | missing | rank 3 |
| thing.hung_torso_looking_up | hung torso, looking up (kind 77, sprite `HDB5`) | blocks, 32 wide, 64 high; hangs from the ceiling; pictures A | module | M61z | missing | rank 3 |
| thing.hung_torso_no_brain | hung torso, no brain (kind 78, sprite `HDB6`) | blocks, 32 wide, 64 high; hangs from the ceiling; pictures A | module | M61z | missing | rank 3 |
| thing.pool_of_blood | pool of blood (kind 79, sprite `POB1`) | does not block; pictures A | module | M61z | missing | rank 3 |
| thing.pool_of_blood_second_kind | pool of blood, second kind (kind 80, sprite `POB2`) | does not block; pictures A | module | M61z | missing | rank 3 |
| thing.pool_of_brains | pool of brains (kind 81, sprite `BRS1`) | does not block; pictures A | module | M61z | missing | rank 3 |
| thing.player | the player's figure (sprite `PLAY`) | 100 health, 32 wide, 56 high, pain always; walks: ABCD 4; hurt: GG 4, A; shoots: E 12, A; dies: HI 10 (cries), J 10 (no longer blocks), KLM 10, N; torn: OP 5 (splashes), Q 5 (no longer blocks), RSTUV 5, W | module | M61m | missing | rank 1 |
