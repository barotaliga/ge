# Weapons, their ammunition and what they throw: what they must hold

This is the contract our weapons and the boxes of their ammunition are built to, so that they work
in Quake, QuakeWorld, Quake II and Quake III Arena, in the hand, in another player's hands, on the
floor and in flight. It holds only what the game's
rules and the window need: names, counts, times, sizes and places. It says nothing of how the game's
own look, and a set made from it is a new work. How ours look is `STYLE.md`'s, for every model we
make. `cr_items se` (classic remix) plays with the set, by its own
numbers (`classic/own_arsenal.hpp`).

## What may be used to make them

- This page, `STYLE.md`, the rules this repository already runs, and your own design. The look to
  aim for: **one maker's tools, every one plainly of the same set**; told apart on the floor from
  across a room, for half a second, while running.
- **Never** the game's own files, a picture or recording of them, or anyone's work made from them:
  not opened while designing, not measured, not traced, not converted.
- No copied parts from other works: every shape and texel comes from the builders beside this page.
- No letter, sign or name from the game.

## The weapons

Twenty-nine, so that no two weapons of one game (with one of its mission packs) are the same one of ours; `docs/goals/M126a.md` says
which stands in for which. Each must say what it does by its shape. The numbers played by are
`classic/own_arsenal.hpp`'s; the clip `fire` has to fit the shortest time here.

| Slot | Ours | What it does | Shots | Uses |
| --- | --- | --- | --- | --- |
| 1 | `axe` | strikes at arm's length | every 0.5 s | nothing |
| 2 | `shotgun` | a tight spread of 6 pellets | every 0.5 s | 1 shell |
| 3 | `double_shotgun` | a wide spread of 14 pellets | every 0.7 s | 2 shells |
| 4 | `nailgun` | a stream of nails, in turn from two sides | every 0.1 s | 1 nail |
| 5 | `heavy_nailgun` | a stream of heavier nails | every 0.1 s | 2 nails |
| 6 | `grenade_launcher` | throws a grenade that bounces | every 0.6 s | 1 rocket |
| 7 | `rocket_launcher` | a rocket that flies straight | every 0.8 s | 1 rocket |
| 8 | `lightning_gun` | a beam 600 units long, held | every 0.1 s | 1 cell |
| 9 | `pistol` | one bullet, true; it never runs out | every 0.3 s | nothing |
| 10 | `machine_gun` | a stream of bullets, held | every 0.1 s | 1 bullet |
| 11 | `minigun` | a storm of bullets, held, wide of the mark | every 0.1 s | 2 bullets |
| 12 | `plasma_rifle` | balls of plasma one after another, slow enough to be seen | every 0.1 s | 1 cell |
| 13 | `railgun` | one slug through everything in its line | every 1.5 s | 1 slug |
| 14 | `room_clearer` | one great slow ball that empties a room | every 1.2 s | 40 cells |
| 15 | `hand_grenade` | thrown by hand, bounces, goes off by its fuse | every 0.9 s | 1 bomb |
| 16 | `power_saw` | cuts for as long as it touches | every 0.1 s | nothing |
| 17 | `mine_launcher` | throws a mine that holds on where it lands and goes off when someone comes near | every 0.6 s | 1 mine |
| 18 | `planted_charge` | laid or thrown by hand, lies there, goes off in its own time | every 1.0 s | 1 charge |
| 19 | `ricochet_gun` | bolts of light that fly off walls | every 0.1 s | 1 cell |
| 20 | `pulse_cannon` | one heavy ball with a blast of its own | every 0.8 s | 1 slug |
| 21 | `heavy_pistol` | one heavy bullet, slower and harder than the pistol's | every 0.4 s | 1 heavy round |
| 22 | `submachine_gun` | a stream of heavy bullets, held, at a short way | every 0.1 s | 1 heavy round |
| 23 | `silent_gun` | a stream of bullets nobody hears; too hot, it stops | every 0.1 s | 1 bullet |
| 24 | `automatic_rifle` | a stream of rifle bullets, true a long way | every 0.1 s | 1 rifle round |
| 25 | `scoped_rifle` | one rifle bullet, aimed through a glass | every 1.2 s | 1 rifle round |
| 26 | `night_rifle` | one quiet bullet, aimed through a glass that sees in the dark | every 0.4 s | 1 rifle round |
| 27 | `flamethrower` | a stream of fire, held, at arm's length and some | every 0.05 s | fuel |
| 28 | `iron_grenade` | thrown by hand, rolls far, goes off by its fuse | every 0.9 s | 1 of its own |
| 29 | `grapple` | throws a hook on a chain that draws the player to what it bites | on the hook coming home | none |

The slot here is our own order; each game puts ours where its own weapon was.

These are one player's at the same time, so each is told from the others of its group by outline,
in grey, at 40 pixels: the two nailguns; the two shotguns; the machine gun and the minigun; the
plasma rifle, the lightning gun, the ricochet gun, the pulse cannon and the room clearer; the launchers,
the mine launcher and the hand grenade; the machine gun, the submachine gun, the silent gun and the
automatic rifle; the scoped rifle, the night rifle and the automatic one; the two pistols; the two
grenades and the planted charge.

## Space

One unit of the game is 0.025 m.

| What | Value |
| --- | --- |
| In the hand | `view/<name>/<name>.glb`, built at true size by the `held-weapons` skill: the grip hand's hold at the origin, +Y away from the eye, the shared hands, pictures of 2040 x 1020 |
| Everything else | `items/items.glb` (rows 1 to 8), `arms/arms.glb` (the rest): a mesh for each weapon and each box, named as here, with one picture a file |
| On the floor, a weapon | its box is 32 x 32 x 56 units, the origin in the middle of its bottom; it turns about the origin; up to 44 units long is fine, since it is drawn past its box |
| On the floor, ammunition | the origin is a CORNER of a box 32 x 32 x 56 units; ours stands in its middle, still, on the floor, and stays inside 32 x 32 |
| In another player's hands | the floor's model, carried by its grip in 143 poses: the grip is the rearmost piece hanging below the rest, taller than it is long, a piece of its own |
| Muzzle | the front-most point of the weapon, on its barrel's axis |

## The ammunition

| Ours | Holds | Small | Large |
| --- | --- | --- | --- |
| `shells_small`, `shells_large` | shells | 20 | 40 |
| `nails_small`, `nails_large` | nails | 25 | 50 |
| `rockets_small`, `rockets_large` | rockets and grenades | 5 | 10 |
| `cells_small`, `cells_large` | cells | 6 | 12 |
| `bullets_small`, `bullets_large` | cartridges | 50 | 100 |
| `slugs_small`, `slugs_large` | slugs | 10 | 20 |
| `bombs_small`, `bombs_large` | pipe bombs and hand grenades | 5 | 10 |
| `mines_small`, `mines_large` | mines | 5 | 10 |
| `charges_small`, `charges_large` | planted charges | 1 | 3 |
| `heavy_small`, `heavy_large` | heavy rounds | 30 | 60 |
| `rifle_small`, `rifle_large` | rifle rounds | 10 | 30 |
| `fuel_small`, `fuel_large` | fuel for the flamethrower | 50 | 100 |
| `pulses_small`, `pulses_large` | the pulse cannon's capsules | 10 | 50 |
| `belts_small`, `belts_large` | the minigun's belts, where cartridges lie beside them | 100 | 100 |
| `brands_small`, `brands_large` | nails that arrive glowing hot, where plain nails lie beside them | 25 | 50 |
| `clusters_small`, `clusters_large` | rockets and bombs that burst into more, where plain ones lie beside them | 5 | 10 |

Bullets, slugs and bombs are Quake II's and Quake III Arena's; mines, charges, pulses and belts their
mission packs' and Quake's; heavy rounds, rifle rounds and fuel, with charges and bullets, Return to
Castle Wolfenstein's.

- The small one and the large one of a kind are told apart by size and outline; the kinds by what
  shows in them, not by colour alone.
- They never turn, so they must read from all four sides and from above.

## What flies

A missile is seen for half a second from ahead, from behind and from the side, and must be told from
the others by outline alone; the trail, the light and the blast are the engine's effects
(`client/effects/world_fx.hpp`). `shots/shots.glb` holds a mesh for each under one picture.

| Ours | Thrown by | Long | Triangles, most | In flight |
| --- | --- | --- | --- | --- |
| `shot_rocket` | rocket launcher | 18 to 22 units | 900 | nose first, still or turning about its length |
| `shot_bomb` | grenade launcher | 9 to 13 | 900 | tumbles on every axis, bounces, lies |
| `shot_grenade` | hand grenade | 11 to 14 | 900 | the same; it is the one the hand held |
| `shot_nail` | nailgun | 10 to 13 | 120 | point first; fifty in the air at once |
| `shot_mine` | mine launcher | 9 to 12 across | 900 | flat, spinning like a thrown plate; then still, its foot on a floor, a wall or a ceiling |
| `shot_charge` | planted charge | 15 to 19 with its stake | 900 | tumbles, then lies or stands |
| `shot_iron` | iron grenade | 7 to 9 | 900 | rolls and bounces as a ball does |
| `shot_spike` | heavy nailgun | 14 to 18 | 200 | point first; told from the nail by its size and its fins |
| `shot_hook` | the grapple | 13 to 18 | 900 | flies point first, then stands in a wall with its origin on it: what bites is a hand ahead of the origin, the ring the chain ends at 10 units behind |
| `shot_links` | the grapple's chain | 30 to 33 | 900 | one step of `client/effects/chain.hpp`: laid end to end along the way, the next piece's first link reaches into its last |

- The nose is the way it flies; the origin is the middle of its length, on its axis: a bomb's and a
  grenade's the middle of the body, since they turn about it, the fuse or the cord left out.
- A bomb and a grenade look right lying at any angle, and a player can see one lying 600 units off:
  no part of them is thinner than a unit but the fuse and the cord.
- Bullets, slugs, pellets, bolts, plasma and the great ball have no model: they are effects.

## Time

- **In the hand**: at rest, and a clip `fire` no longer than the time between shots above. The shot
  leaves on the clip's first frame. Those that fire every 0.1 s end their clip where it began, so it
  runs on without a seam.
- **Loading**: every weapon but the axe, the saw and what is thrown by hand has a clip `reload`, 1 to 2 s, that ends where it began: the
  weapon tilted to the eye, the left hand bringing what the weapon is fed with. The game has no
  reload, so it is only seen: played once the weapon has been still for 0.8 s after a shot, ended on
  the spot by a shot or a weapon change, and turned off by `r_viewmodel_reload 0`.
- **Spent cases** leave the shotguns, the pistol, the machine gun and the minigun by the game's effects (`r_shells`), the flame and smoke by
  `r_muzzleflash_smoke`; neither is in the model.
- **On the floor and in others' hands**: one still pose. Nothing moves in it.

## Surface

- One picture in 8-bit colour, no transparency; a glow map for what lights itself; in the hand also
  a normal map and one of occlusion, roughness and metal, each the colour's size, read by the
  colour's coordinates. The colour alone must do: the classic look reads nothing else.
- Lit by the game: no light or shadow painted in beyond dirt in the hollows. Mean brightness of the
  picture between 0.2 and 0.5 (sRGB), so a weapon is seen on a dark floor and is not white
  under open sky.

## Size

| What | At most | Why |
| --- | --- | --- |
| A held weapon | 4608 KiB, 2040 x 1020 pictures, JPEG inside the .glb (the glow PNG) | eight colour pictures fill the view model's 4096 atlas |
| A held weapon in triangles | 28000 | every baked frame holds every vertex, and the set shares one GPU buffer of 128 MiB |
| A weapon on the floor | 2300 triangles | 16 players carry one, each in 143 stored poses |
| A box | 2800 triangles | a map holds thirty |
| `items.glb`, `arms.glb` | 6400 KiB, 2048 x 2048 pictures | packed beside the game's own skins; `arms.glb` holds rows 9 to 16 and the last three boxes, read only by the games that have them |
| `shots.glb` | 1536 KiB, 1024 x 1024 pictures | read by every game |

## Checks

- `tests/classic_own_weapons_test.cpp` reads the built files and holds the rows above.
- `se-weapon-stage` for each held weapon; the `se-client` lab with
  `--hand=1 --remix-items=se` for the set in the game, in every place it is held.
