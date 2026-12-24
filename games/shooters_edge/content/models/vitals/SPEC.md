# Health and armour items for the first-person games: what they must hold

This is the contract a set of health and armour items is built to so that it works in Quake,
QuakeWorld, Quake II and Quake III Arena, and in any game the shared item roles
(`classic/item_roles.hpp`) serve later. It holds only what the games' rules and the window need:
names, amounts, places, sizes. It says nothing of how any game's own items look or sound, and a set
made from it is a new work.

## What may be used to make them

- This page, the rules this repository already runs, and your own design. The look to aim for: **the
  warden's own things** (`../../players/warden`): worn iron, chipped paint, leather, linen, used for
  years; readable across a room, for half a second, while running.
- **Never** the games' own files, a picture or recording of them, or anyone's work made from them:
  not opened while designing, not measured, not traced, not converted, not used as a base to change.
- No copied parts from other works: every shape and texel comes from the builder beside this page.
- No letter, number, sign or name of a game. **No cross** of any colour: a red one on white is a
  protected emblem, and none is needed.

## The items

One of ours for each item that lies beside another in one game, so no two share a model there.

| Ours | What it does | Quake, QuakeWorld | Quake II | Quake III Arena |
| --- | --- | --- | --- | --- |
| `health_shard` | a sip, over the limit | - | - | 5 |
| `stim` | a jab, over the limit | - | 2 | - |
| `health_small` | a little health | 15 | 10 | - |
| `health_medium` | the common one | 25 | 25 | 25 |
| `health_large` | a lot | - | - | 50 |
| `health_mega` | over the limit, runs down | 100 | 100 | 100 |
| `armour_shard` | adds to any armour | - | 2 | 5 |
| `armour_light` | the weakest worn | 100 | 25 | - |
| `armour_medium` | the middle one | 150 | 50 | 50 |
| `armour_heavy` | the strongest | 200 | 100 | 100 |

- Health and armour are told apart at a glance: only health gives light of its own.
- Each kind's steps are told apart by outline, in grey, at 40 pixels; colour only helps.
- Players call the worn armours by colour, green, yellow and red from the weakest: ours carry those
  colours where cloth and paint would have them, dulled.

## Space

| What | Value |
| --- | --- |
| File | `vitals.glb`: one model with a mesh for each item, named as above, metres, up is up, the item's front toward the viewer's side in the game (heading 0) |
| Scale | one unit of the game is 0.025 m |
| Origin | on the ground in the item's middle; whoever draws it moves it to where the game's own origin lies (a corner of the box, its middle, or 15 units over the floor) |
| The box a game gives an item | 32 x 32 x 56 units in Quake, 30 units a side in Quake II and Quake III Arena; touch is the game's own and never read from a model |
| Size of ours | 36 units a side and 38 high at the most: past the box is only drawn |
| Standing | flat on the ground, by itself: Quake's stand still on the floor |
| Turning | some games turn an item about its upright axis and float it: it must look right from every side and from a little below |

## Time

An item has no frames a rule reads. It may move by itself (a pulse, a flame) as long as it stays
inside its size and looks whole when it is held still.

## Sound

One sound an item as it is taken, at its place, heard by everyone near; the games' own word for it is
a file's name, and several items share one (`classic/own_sounds.cpp`).

| What | Value |
| --- | --- |
| Length | under half a second for what is taken by the handful, up to a second and a half for the mega health, which the whole level listens for |
| Told apart | health from armour in its first tenth of a second; the mega health from both through a wall |
| Loudness | under a shot's; the mega health's the loudest |

## Surface

| What | Value |
| --- | --- |
| Pictures | 1024 x 1024, 8-bit PNG, one set for the health items and one for the armours: colour, normal (+Y up), occlusion with roughness and metalness, and light given off |
| The colour alone | must do on its own: a game's plain look draws nothing else |
| Brightness | the paint's mean near the warden's, so neither is lost on a dark floor nor bleached under a light |
| Light given off | only what burns in glass, orange, the warden's visor's own |

## Size

4000 triangles for one item at the most, 900 for the smallest: a map holds forty of them. 7 MiB for
the file.

## Checks

`tests/classic_own_items_test.cpp` holds the names, the sizes, the ground, the triangles and what
glows; `assets_check` that the model is what its builder makes. `cr_items se` draws them
(`classic/own_items.hpp`, whose table says which file of which game each one stands in for); the
labs that show them are named in `docs/goals/M126d.md`.
