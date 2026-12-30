# Lamps for the first-person games' maps: what they must hold

Many classic maps light a room from a point in the air: there is light, and nothing the player sees
gives it. The modern look bolts one of these where the light should come from
(`kits/brush/fittings.hpp` finds the places). It holds only what the window needs: names, places,
sizes. The look is `../STYLE.md`'s iron, brass and glass; nothing of any game's own is read.

There is a set a game, in the tone, the wear and the time of its places, told in words alone:
`lamps` (a rusted ship's cage: bases of rock and rivets), `lamps_foundry` (a war factory's cast
steel, square and heavy, worn ochre paint), `lamps_gothic` (black iron and dull bronze drawn to
points: an arena built to be feared), `lamps_works` (a 1940s plant or bunker: chipped enamel, field
grey). Each holds the ten things below under the same names (`../../kit/lamp_kit.py`).

| Name | Where | Its light |
| --- | --- | --- |
| `lamp_ceiling_warm`, `lamp_ceiling_cold` | flat on a ceiling | a bulb's, a tube's |
| `lamp_wall_warm`, `lamp_wall_cold` | flat on a wall, above a head | a bulb's, a tube's |
| `torch_wall` | on a wall, above a head, in castles and temples | the renderer's fire on its head |
| each with `_far` | once it is 20 pixels long on the screen | the same |

- **Told as a lamp at once**, lit or in grey, from across a hall and from straight below.
- **Flat.** It is only drawn: a player, a shot and a grenade pass through it, so it stands out 8 units
  (20 cm) at the most and never where a head reaches.
- **The glass burns all over**, in the light's own colour, warm or cold; nothing else on it glows.

## Space

Bolted to the ground plane, its light leading up; on a wall the file's back is up. 28 units (72 cm) a
side at the most, a wall's 17 wide, a unit 0.025 m.

## Size

Many are in sight at once: 1400 triangles for one at the most, 320 for its `_far`. 4 MiB for the file.
A `_far` needs an outline of its own (`far_ceiling`, `far_wall`): thinned down from the near one's cage
and hood it crumples.

## Checks

`tests/shooters_edge_lamps_test.cpp` holds the names, the sizes and the triangles; `assets_check`
that the model is what its builder makes.
