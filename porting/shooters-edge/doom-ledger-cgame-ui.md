# Doom ledger: bar, messages, map, menus and screens

Reference: repository niclaslindstedt/doom, commit 500b7f3b1d2cedd1a3359f51d56ecab2a140b30c, folder `DOOM/linuxdoom-1.10/`. Doom II is a game of its own on the same kit; the original's source is one program for both, so its items are here too.

This half: everything drawn flat on the screen.

Columns: **home** is where the piece is built (`engine`, `gen1` for `kits/gen1`, `sectors` for `kits/sectors` (rooms and walls of any sector game), `classic` for the layer every classic game shares, `doom` for `games/shooters_edge/games/doom/`, `doom2` for `games/shooters_edge/games/doom2/`, `module` for a row each of the two games' modules fills in for itself); **row** is the roadmap row that builds it (`docs/goals/M61.md`). Rank 1 is needed to play E1M1 from start to exit, rank 2 for the whole of Doom, rank 3 for Doom II, remix, the modern picture and the last shared features.

## Totals

Counts: `make ledger` counts this ledger's rows by section and the missing rows by rank (`porting/ledger-count.mjs`; `make ledger ARGS=--missing` for the missing count alone). No total is kept here by hand.

Starting missing count, 2027-01-02, against main `7807752a`: 91 (33 at rank 1, 56 at rank 2, 2 at rank 3).

## The status bar (`bar.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| bar.place | the bar | 320 by 32 at the bottom of 320 by 200; gone with the largest view | gen1 | M61j | missing | rank 1 |
| bar.ammo | the ammunition in use | large numbers right-aligned at 44, 171; blank for fist and chainsaw | gen1 | M61j | missing | rank 1 |
| bar.health | health | large numbers and a percent sign at 90, 171 | gen1 | M61j | missing | rank 1 |
| bar.arms | weapons owned | six small digits at 104, 168: yellow when owned, grey when not | gen1 | M61j | missing | rank 1 |
| bar.frags | frags in a deathmatch | take the weapons' place, at 138, 171 | gen1 | M61u | missing | rank 2 |
| bar.face | the face | 42 pictures at 143, 168: five states of health, looking about, hurt from the left, right or front, a grin at a new weapon, rage after two seconds of fire, god, dead | gen1 | M61j | missing | rank 1 |
| bar.face.order | which face wins | dead, grin, hurt by someone, hurt by something, rage, god, looking about every half second | gen1 | M61j | missing | rank 1 |
| bar.face.ouch | the ouch face | in the original it shows only when health went up by more than 20 as the blow came: a slip, kept | gen1 | M61j | missing | rank 1 |
| bar.face.back | the face's colour behind | the player's own colour in a net game | gen1 | M61u | missing | rank 2 |
| bar.armour | armour | large numbers and percent at 221, 171 | gen1 | M61j | missing | rank 1 |
| bar.keys | three keys | cards or skulls at 239, rows 171, 181, 191; the last one picked up shows | gen1 | M61j | missing | rank 1 |
| bar.store | all four ammunitions and their most | small numbers at 288 and 314 | gen1 | M61j | missing | rank 1 |
| bar.tint.hurt | red when hurt | eight strengths by the blow, fading; berserk keeps a slow red | gen1 | M61j | missing | rank 1 |
| bar.tint.bonus | gold at a pickup | four strengths, fading | gen1 | M61j | missing | rank 1 |
| bar.tint.suit | green in the suit | blinks for the last four seconds | gen1 | M61j | missing | rank 1 |
| bar.layout | the shared HUD layout | the bar's pieces named for the shared HUD file, so a player can move them | classic | M61j | missing | rank 1 |
| bar.modern | the series' modern HUD | the same readings through the shared feed | classic | M61aa | missing | rank 3 |

## Lines on the screen (`msg.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| msg.font | the small letters | 63 capital letters and signs; others leave a gap of 4 | gen1 | M61j | missing | rank 1 |
| msg.line | one message line | top left, four seconds, a new one takes its place | gen1 | M61j | missing | rank 1 |
| msg.again | Enter shows the last line again | also when messages are off | gen1 | M61r | missing | rank 2 |
| msg.off | messages off | `Messages OFF` and `Messages ON` still show | gen1 | M61r | missing | rank 2 |
| msg.chat | talking in a net game | `t` to all, `g` `i` `b` `r` to one player, a line with a cursor at the top | classic | M61u | missing | rank 2 |
| msg.chat.names | names by colour | `Green: `, `Indigo: `, `Brown: `, `Red: ` before the words | gen1 | M61u | missing | rank 2 |
| msg.chat.macros | ten ready lines | Alt and a digit | gen1 | M61u | missing | rank 2 |
| msg.chat.self | talking to yourself | five replies that grow sadder, a new one each time | gen1 | M61u | missing | rank 2 |
| msg.chat.sound | the sound of a line | a tink, a radio in Doom II | gen1 | M61u | missing | rank 2 |
| msg.chat.told | sent or not | `[Message Sent]`, `[Message unsent]` | gen1 | M61u | missing | rank 2 |
| msg.pickup.armour | armour lines | `Picked up the armor.`, `Picked up the MegaArmor!`, `Picked up an armor bonus.` | gen1 | M61m | missing | rank 1 |
| msg.pickup.health | health lines | `Picked up a health bonus.`, `Picked up a stimpack.`, `Picked up a medikit.`, `Picked up a medikit that you REALLY need!` (never shown in the original, as health is added first: kept), `Supercharge!`, `MegaSphere!` | gen1 | M61m | missing | rank 1 |
| msg.pickup.keys | six key lines | `Picked up a blue keycard.` and its five sisters | gen1 | M61m | missing | rank 1 |
| msg.pickup.powers | power lines | `Invulnerability!`, `Berserk!`, `Partial Invisibility`, `Radiation Shielding Suit`, `Computer Area Map`, `Light Amplification Visor` | gen1 | M61m | missing | rank 1 |
| msg.pickup.ammo | ammunition lines | clip, box of bullets, rocket, box of rockets, energy cell, energy cell pack, 4 shotgun shells, box of shotgun shells, backpack | gen1 | M61m | missing | rank 1 |
| msg.pickup.weapons | weapon lines | `You got the shotgun!`, the chaingun, the rocket launcher, the plasma gun, the super shotgun, `A chainsaw!  Find some meat!`, `You got the BFG9000!  Oh, yes.` | gen1 | M61m | missing | rank 1 |
| msg.key.door | a locked door | `You need a blue key to open this door`, and yellow and red | gen1 | M61k | missing | rank 1 |
| msg.key.switch | a locked switch | `You need a blue key to activate this object`, and yellow and red | gen1 | M61k | missing | rank 1 |
| msg.saved | `game saved.` | after a save | gen1 | M61s | missing | rank 2 |
| msg.cheats | the cheats' lines | each cheat tells what it did | gen1 | M61r | missing | rank 2 |
| msg.french | French words | the French edition's own list | none | none | not-taken | the strings table takes translations for every game |

## The map on the screen (`map.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| amap.toggle | Tab opens the map | over the whole view above the bar; the game goes on | gen1 | M61r | missing | rank 2 |
| amap.follow | following | on: the map moves with the player; off: the arrows move it (`f`) | engine | M61aj | missing | rank 2; its keys, colours and words stay the game's (M61r) |
| amap.zoom | `=` and `-` | nearer and farther by 2 percent a tic; `0` shows the whole map and back | engine | M61aj | missing | rank 2; its keys, colours and words stay the game's (M61r) |
| amap.grid | `g` | the grid of 128 units | engine | M61aj | missing | rank 2; its keys, colours and words stay the game's (M61r) |
| amap.marks | `m` and `c` | up to ten numbered marks; all cleared | engine | M61aj | missing | rank 2; its keys, colours and words stay the game's (M61r) |
| amap.colours | lines by kind | walls red, steps brown, ceiling steps yellow, teleporters dark red, unseen lines grey with the computer map, secret walls as walls | gen1 | M61r | missing | rank 2 |
| amap.players | arrows for players | white alone, four colours in a net game; an invisible one is hidden from others | gen1 | M61r | missing | rank 2 |
| amap.cheat | the map cheat | all lines, then all things as green triangles | gen1 | M61r | missing | rank 2 |
| amap.title | the level's name | under the map, above the bar | gen1 | M61r | missing | rank 2 |
| amap.seen | lines remembered as seen | a line is drawn once the view has drawn it | engine | M61aj | missing | rank 2; its keys, colours and words stay the game's (M61r) |
| amap.messages | the map's own lines | follow, grid and marks told | gen1 | M61r | missing | rank 2 |
| amap.live | the shared live map | the series' map of a match, from the same lines | classic | M61v | missing | rank 2 |

## Menus (`menu.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| menu.look | the menu's look | pictures for titles and rows, a skull that blinks every 8 tics, rows 16 apart | gen1 | M61r | missing | rank 2 |
| menu.keys | the menu's keys | arrows, Enter, Backspace for the page before, Escape, and the first letter of a row | gen1 | M61r | missing | rank 2 |
| menu.pointer | mouse and joystick in the menu | moves and clicks with a short wait between steps | classic | M61r | missing | rank 2 |
| menu.sounds | the menu's sounds | a stop, a slide, a pistol, a switch opening and closing, an oof when refused | gen1 | M61r | missing | rank 2 |
| menu.main | main | New Game, Options, Load Game, Save Game, Read This!, Quit Game; Doom II has no Read This! | gen1 | M61r | missing | rank 2 |
| menu.episode | the episode | four rows in the full game; the shareware game offers the first and shows its advertisement for the rest; Doom II has none | doom | M61r | missing | rank 2 |
| menu.skill | the skill | five rows, starting on the third; the last asks first | gen1 | M61r | missing | rank 2 |
| menu.skill.ask | Nightmare asks | `are you sure? this skill level` `isn't even remotely fair.` and y or n | gen1 | M61r | missing | rank 2 |
| menu.options | options | End Game, Messages, Graphic Detail, Screen Size, Mouse Sensitivity, Sound Volume | gen1 | M61r | missing | rank 2 |
| menu.options.detail | Graphic Detail | switched off in this release, which says so in the console; the DOS game's works | gen1 | M61r | missing | rank 2; works in ours |
| menu.sound | sound volume | two slides of 16 steps | gen1 | M61r | missing | rank 2 |
| menu.load | load game | six places, `empty slot` where none is | gen1 | M61s | missing | rank 2 |
| menu.save | save game | six places; the name typed in the row, 23 letters at most and no wider than 176 | gen1 | M61s | missing | rank 2 |
| menu.save.refused | when saving is refused | `you can't save if you aren't playing!`; loading in a net game is refused too | gen1 | M61s | missing | rank 2 |
| menu.quicksave | F6 and F9 | the first F6 picks the place; then both ask by the save's name | gen1 | M61s | missing | rank 2 |
| menu.endgame | End Game | asks, then goes to the title; refused in a net game | gen1 | M61r | missing | rank 2 |
| menu.readthis | Read This! | one or two help pages | gen1 | M61r | missing | rank 2 |
| menu.quit | Quit Game | one of the closing lines at random and `(press y to quit)`; a random monster's sound, then out | gen1 | M61r | missing | rank 2 |
| menu.quit.lines | the closing lines | 7 in Doom and 7 more in Doom II, and a second set this release never shows | module | M61r | missing | rank 2; the first two sets only |
| menu.fkeys | the function keys | help, save, load, sound, detail, quick save, end game, messages, quick load, quit, gamma | gen1 | M61r | missing | rank 2 |
| menu.pause | pause | a picture at the top of the view | gen1 | M61r | missing | rank 2 |
| menu.series | the series' own pages | video, sound, controls, game rules, servers, demos in Doom's look | classic | M61r | missing | rank 2 |

## Between levels (`inter.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| inter.music | its music and pictures | a map picture by episode, one plain picture for the fourth episode and Doom II | module | M61o | missing | rank 1 |
| inter.finished | `finished` and `entering` | the names of both levels as pictures | gen1 | M61o | missing | rank 1 |
| inter.count | the count | kills, items and secrets climb 2 percent a tic with a pistol shot every fourth and a boom at the end; then time and par 3 seconds a tic | gen1 | M61o | missing | rank 1 |
| inter.skip | fire or use hurries it | the count ends at once; again goes on | gen1 | M61o | missing | rank 1 |
| inter.par | par times | by level; none for the fourth episode, which shows none | module | M61o | missing | rank 1 |
| inter.sucks | a level over about an hour | `sucks` in place of the time | gen1 | M61o | missing | rank 1 |
| inter.map | where you are | a splat on each finished level and a blinking pointer at the next, four seconds | doom | M61o | missing | rank 1 |
| inter.anims | pictures that move | ten on the first map, nine on the second by the level reached, six on the third | doom | M61o | missing | rank 1 |
| inter.coop | co-op's table | each player's kills, items, secrets and frags | gen1 | M61u | missing | rank 2 |
| inter.deathmatch | deathmatch's table | who killed whom, and totals | gen1 | M61u | missing | rank 2 |
| inter.names | level names | four episodes and thirty-two levels | module | M61o | missing | rank 1 |

## Stories, endings and the title (`end.*`)

| id | thing | what it is / does | home | row | status | ours / note |
|---|---|---|---|---|---|---|
| end.text | the story | letters one by one every third tic over a tiled floor, after an episode; Doom II after 6, 11, 20, 30 and both secret levels | module | M61t | missing | rank 2 |
| end.e1 | episode 1's picture | the help picture, or the credits in the four-episode edition | doom | M61t | missing | rank 2 |
| end.e2 | episode 2's picture | victory | doom | M61t | missing | rank 2 |
| end.e3 | episode 3's end | two pictures slide sideways, then `THE END` shot to pieces | doom | M61t | missing | rank 2 |
| end.e4 | episode 4's picture | one picture | doom | M61t | missing | rank 2 |
| end.cast | Doom II's cast | 17 figures by name that walk, attack and die at a press | doom2 | M61z | missing | rank 3 |
| end.title | the title's loop | title 170 tics, recording, credits 200, recording, help or title, recording; the four-episode edition adds a fourth | module | M61t | missing | rank 2 |
| end.title.stop | any key opens the menu | while the loop plays | module | M61t | missing | rank 2 |
| end.level8 | episodes end on map 8 | Doom II on 30 | module | M61t | missing | rank 2 |
