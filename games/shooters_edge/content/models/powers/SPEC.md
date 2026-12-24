# Powers for the first-person games: what they must hold

This is the contract a set of powers is built to: what a player picks up to be, for a while or once,
more than anyone else on the map. It works in Quake, QuakeWorld, Quake II and Quake III Arena, and
in any game the shared item roles (`classic/item_roles.hpp`) serve later. It holds only what the
games' rules and the window need: names, times, places, sizes. It says nothing of how any game's own
powers look or sound, and a set made from it is a new work.

## What may be used to make them

As for the health and armour items (`../vitals/SPEC.md` § What may be used to make them), in the same
world: **the warden's own things** (`../../players/warden`, `../STYLE.md`).

## The powers

One of ours for each that lies beside another in one game, so no two share a model there. Times are
the games' own rules' (`cr_items se` keeps them).

| Ours | What it does | Quake, QuakeWorld | Quake II | Quake III Arena |
| --- | --- | --- | --- | --- |
| `power_damage` | every blow counts many times | 30 s | 30 s | 30 s |
| `power_ward` | nothing hurts | 30 s | 30 s | - |
| `power_veil` | he is hardly seen | 30 s | - | 30 s |
| `power_suit` | what burns, drowns or poisons does not | 30 s | 30 s | 30 s |
| `power_breath` | he breathes under water | - | 30 s | - |
| `power_hush` | his shots are quiet | - | 30 shots | - |
| `power_haste` | he runs and fires faster | - | - | 30 s |
| `power_regen` | his health comes back by itself | - | - | 30 s |
| `power_flight` | he flies | - | - | 60 s |
| `carry_door` | kept, used once: he is elsewhere | - | - | once |
| `carry_case` | kept, used once: healed | - | - | once |

- **What it gives is told by its outline alone**, in grey, at 40 pixels, to a player who was told once.
- **Seen from across a hall**: a power is what a match turns on, so each of the first four gives light
  of its own, however little, and so does every one a team waits for.
- **Its light is the light its carrier wears**: damage is blue and the ward red in every one of these
  games, so what is taken and what is then seen running are of one colour. What heals burns as every
  healing item of ours does.
- Told apart from health and armour: no vial alone, nothing worn on a chest.

## Space

As `../vitals/SPEC.md` § Space: 36 units a side and 38 high at the most, a unit 0.025 m, standing by
itself on the ground, its middle over the origin. Quake III Arena's float and turn, and are looked at
from a little below: the underside is finished too.

## Time

No frames a rule reads.

## Surface

As `../vitals/SPEC.md` § Surface, in two sets of pictures: the six that Quake and Quake II may lay down
in one, Quake III Arena's others in the other, so the first two games carry one set only.

## Sound

| Moment | Heard | Length |
| --- | --- | --- |
| Taken | by everyone, wherever they are, in the games that announce it; near by in the others | up to a second and a half |
| About to end | by him, and near by | under a second |
| Used while it lasts (a blow, a hit turned away, a tick of healing) | near by, many times a second | a tenth to half a second |

## Size

4000 triangles for one at the most: a map holds five. 7 MiB for the file.

## Checks

`tests/classic_own_items_test.cpp` holds the names, the sizes, the ground, the triangles and what
glows; `assets_check` that the model is what its builder makes.
