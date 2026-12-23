# Weapons and ammunition boxes for Quake and QuakeWorld: what they must hold

This is the contract our weapons and the boxes of their ammunition are built to, so that they work
in the game in the hand, in another player's hands and on the floor. It holds only what the game's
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

Eight exist side by side, so there are eight of ours. Each must say what it does by its shape.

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

The two nailguns are one player's at the same time, and so are the two shotguns: each pair is told
apart by outline, in grey, at 40 pixels.

## Space

One unit of the game is 0.025 m.

| What | Value |
| --- | --- |
| In the hand | `view/<name>/<name>.glb`, built at true size by the `held-weapons` skill: the grip hand's hold at the origin, +Y away from the eye, the shared hands, pictures of 2040 x 1020 |
| Everything else | `items/items.glb`: one model holding a mesh for each weapon and each box, named as here, with one picture for all of them |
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

- The small one and the large one of a kind are told apart by size and outline; the kinds by what
  shows in them, not by colour alone.
- They never turn, so they must read from all four sides and from above.

## Time

- **In the hand**: at rest, and a clip `fire` no longer than the time between shots above. The shot
  leaves on the clip's first frame. Those that fire every 0.1 s end their clip where it began, so it
  runs on without a seam.
- **Loading**: every weapon but the axe has a clip `reload`, 1 to 2 s, that ends where it began: the
  weapon tilted to the eye, the left hand bringing what the weapon is fed with. The game has no
  reload, so it is only seen: played once the weapon has been still for 0.8 s after a shot, ended on
  the spot by a shot or a weapon change, and turned off by `r_viewmodel_reload 0`.
- **Spent cases** leave the two shotguns by the game's effects (`r_shells`), the flame and smoke by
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
| A box | 2700 triangles | a map holds thirty |
| `items.glb` | 6144 KiB, 2048 x 2048 pictures | it is packed beside the game's own skins |

## Checks

- `tests/classic_own_weapons_test.cpp` reads the built files and holds the rows above.
- `se-weapon-stage` for each held weapon; the `se-client` lab with
  `--hand=1 --remix-items=se` for the set in the game, in every place it is held.
