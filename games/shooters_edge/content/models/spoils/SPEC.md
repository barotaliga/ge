# Spoils for the first-person games: what they must hold

This is the contract a set of spoils is built to: the powers, helpers, traits, armour and food that
the mission packs of Quake and Quake II, Quake III's Team Arena and Return to Castle Wolfenstein lay
down beside what the first three sets cover (`../powers`, `../gear`, `../vitals`). It holds only what the games'
rules and the window need: names, places, sizes. It says nothing of how any game's own look or sound,
and a set made from it is a new work.

## What may be used to make it

As for the health and armour items (`../vitals/SPEC.md` § What may be used to make them), in the same
world: **the warden's own things** (`../../players/warden`, `../STYLE.md`).

## The spoils

One of ours for each that lies beside another in one game, so no two share a model there. What each
does stays the game's rules' (`cr_items se` keeps it). H and D are Quake's packs (Scourge of Armagon,
Dissolution of Eternity), R and G Quake II's (The Reckoning, Ground Zero).

| Ours | What it does | Quake's packs | Quake II's packs | Team Arena | Wolfenstein |
| --- | --- | --- | --- | --- | --- |
| `power_double` | every blow, or every shot, counts twice | - | G double damage, R double fire | the doubler | - |
| `power_keg` | he goes up with all near him, or leaves it to | - | G the great bomb | the kamikaze | - |
| `power_thorns` | who hurts him is hurt | H the empathy shields | - | - | - |
| `power_lucky` | one of the other powers, no telling which | D the random power | - | - | - |
| `power_sight` | he sees in the dark | - | G the goggles | - | - |
| `call_horn` | a helper comes and fights beside him | H the summoning | G the sphere that defends | - | - |
| `call_hawk` | a helper hunts who hurt him | - | G the sphere that hunts | - | - |
| `call_hive` | a helper waits, and avenges his death | - | G the sphere that avenges | - | - |
| `trait_scout` | faster, and wears no armour | - | - | the scout | - |
| `trait_guard` | bears twice as much | - | - | the guard | - |
| `trait_feed` | his ammunition comes back by itself | - | - | the ammunition's | - |
| `guard_helm` | a little armour, for the head | - | - | - | the helmet |
| `heal_bread` | a little health | - | - | - | the cold meal |
| `heal_roast` | more health | - | - | - | the hot meal |

- **What it gives is told by its outline alone**, in grey, at 40 pixels, to a player who was told once.
- **The three helpers of one game** and **the four traits of another** are told apart at a glance.
- **Light**: a power and a helper give light of their own, however little; a trait need not, since its
  carrier is not told by it; what heals burns as every healing item of ours does; the helmet does not glow.
- Told apart from the powers, the gear, the armour, the ammunition's boxes and the shots.

## Space

As `../vitals/SPEC.md` § Space: 36 units a side and 38 high at the most, a unit 0.025 m, standing by
itself on the ground, its middle over the origin. Team Arena's float and turn, and are looked at from a
little below: the underside is finished too.

## Time

No frames a rule reads.

## Surface

As `../vitals/SPEC.md` § Surface, in three sets of pictures, so a game carries only what it lays down:
the mission packs' (with the first two rows), Team Arena's three traits, and Wolfenstein's.

## Sound

| Moment | Heard | Length |
| --- | --- | --- |
| A power, a helper or a trait taken | by everyone in the games that announce it; near by in the others | up to a second and a half |
| A helper called up; the keg's fuse lit | near by | up to a second and a half |
| A blow handed back by the thorns | near by | under half a second |
| The helmet taken; a meal eaten | near by | under a second |

## Size

4000 triangles for one at the most. 8 MiB for the file.

## Checks

`tests/classic_own_items_test.cpp` holds the names, the sizes, the ground, the triangles and the
texels; `assets_check` that the model is what its builder makes.
