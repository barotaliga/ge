# Gear for the first-person games: what it must hold

This is the contract a set of gear is built to: what a player picks up that is neither his health,
his armour, his ammunition nor a power, but lets him last longer or carry more. It works in Quake,
QuakeWorld and Quake II. It holds only what the games' rules and the window need: names, places,
sizes. It says nothing of how any game's own gear looks or sounds, and a set made from it is a new work.

## What may be used to make it

As for the health and armour items (`../vitals/SPEC.md` § What may be used to make them), in the same
world: **the warden's own things** (`../../players/warden`, `../STYLE.md`).

## The gear

One of ours for each that lies beside another in one game, so no two share a model there. What each
does stays the game's rules' (`cr_items se` keeps it).

| Ours | What it does | Quake, QuakeWorld | Quake II |
| --- | --- | --- | --- |
| `guard_screen` | burns cells to weaken a blow from the front | - | the power screen |
| `guard_parasol` | the same from every side, and better | - | the power shield |
| `heal_cuff` | heals him whole, and he bears a little more | - | the adrenaline |
| `heal_hearth` | he bears a little more, for good | - | the ancient head |
| `load_yoke` | he may carry more of some ammunition | - | the bandolier |
| `load_frame` | he may carry more of all of it; or what a dead player leaves | the pack a dead player drops | the ammo pack |

- **What it gives is told by its outline alone**, in grey, at 40 pixels, to a player who was told once.
- **What burns cells has a cell's light on it**, so it is seen that it needs them; what heals burns as
  every healing item of ours does; what only carries does not glow.
- The guard for every side is told from the one for the front at a glance.
- Told apart from the powers, the armour and the ammunition's boxes.

## Space

As `../vitals/SPEC.md` § Space: 36 units a side and 38 high at the most, a unit 0.025 m, standing by
itself on the ground, its middle over the origin.

## Time

No frames a rule reads.

## Surface

As `../vitals/SPEC.md` § Surface, all in one set of pictures.

## Sound

| Moment | Heard | Length |
| --- | --- | --- |
| A guard taken | near by | under a second |
| A guard switched on, and off or out of cells | near by | under a second |

The rest is taken with the sound a key has, which stays the game's.

## Size

4000 triangles for one at the most. 4 MiB for the file.

## Checks

`tests/classic_own_items_test.cpp` holds the names, the sizes, the ground, the triangles and the
texels; `assets_check` that the model is what its builder makes.
