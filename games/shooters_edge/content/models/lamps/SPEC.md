# Lamps for the first-person games' maps: what they must hold

Many classic maps light a room from a point in the air: there is light, and nothing the player sees
gives it. The modern look bolts one of these where the light should come from
(`kits/brush/fittings.hpp` finds the places). It holds only what the window needs: names, places,
sizes. The look is `../STYLE.md`'s iron, brass and glass; nothing of any game's own is read.

| Name | Where | Its light |
| --- | --- | --- |
| `lamp_ceiling_warm`, `lamp_ceiling_cold` | flat on a ceiling | a bulb's, a tube's |
| `lamp_wall_warm`, `lamp_wall_cold` | flat on a wall, above a head | a bulb's, a tube's |
| `torch_wall` | on a wall, above a head, in castles and temples | the renderer's fire on its head |
| each with `_far` | from 9 m on | the same |

- **Told as a lamp at once**, lit or in grey, from across a hall and from straight below.
- **Flat.** It is only drawn: a player, a shot and a grenade pass through it, so it stands out 8 units
  (20 cm) at the most and never where a head reaches.
- **The glass burns all over**, in the light's own colour, warm or cold; nothing else on it glows.

## Space

Bolted to the ground plane, its light leading up; on a wall the file's back is up. 26 units (66 cm) a
side at the most, a unit 0.025 m.

## Size

Many are in sight at once: 1400 triangles for one at the most, 320 for its `_far`. 4 MiB for the file.

## Checks

`tests/shooters_edge_lamps_test.cpp` holds the names, the sizes and the triangles; `assets_check`
that the model is what its builder makes.
