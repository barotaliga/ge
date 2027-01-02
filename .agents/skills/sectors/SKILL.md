---
name: sectors
description: "Use for kits/sectors in gameengine2: rooms and walls in one neutral form for every game whose levels are flat plans of rooms with a floor and a ceiling (Doom and Doom II now, others later): the form (corners, lines with one or two sides, rooms, pictures by number, the edge a wall's picture hangs from, room left for slopes and for rooms over rooms), its check (broken numbers, and odd rooms told by place), and the changes made while a level is played, read as news by whoever draws, collides or listens. Load it before a reader fills the form, before anything is built on it (the 3D converter, the machine that moves floors), and to decide whether a piece belongs here, in a file kit or in a game."
---

# The sectors kit

`kits/sectors/` (`ge_sectors`, namespace `ge::sectors`, GPL-2.0-or-later) holds a level of rooms and walls
once, whatever file it came from. It knows no file form and names no game; the kit that reads a
game's files fills it (`kits/gen1` for Doom), and never the other way round.

| File | What |
| --- | --- |
| `sectors/form.hpp/.cpp` | `Form`: corners, lines, sides, rooms, picture names; `finish_form` works out boxes, slants and each room's lines; `picture_top` and `height_at` |
| `sectors/check.hpp/.cpp` | `check_form`: broken numbers (the form may not be walked) and odd rooms (safe, and told) |
| `sectors/change.hpp/.cpp` | The setters of a level in play, and the news of them by cursor |
| `sectors/movers.hpp/.cpp` | The machine: a floor or ceiling on its way between two heights, what it does at each end and when a body is in the way; stopped and woken by family and tag |
| `sectors/lights.hpp` | Lights that change by themselves: flicker, blink, glow, fire |
| `sectors/neighbours.hpp/.cpp` | Asked of the rooms beside one: lowest and highest floor and ceiling, the next floor up, light |
| `sectors/sample.hpp/.cpp` | `add_loop` (rooms from loops of corners) and the made-up level of the tests and the lab |
| `sectors/labs/sector_form_lab.cpp` | The `sector-form` lab: the level from above, changed, and damaged |

## What belongs here

Ask of each piece whether a second game of rooms and walls would use it unchanged.

- **Here**: what a room or a wall is, where a picture hangs, what may be wrong, what changed; the 3D
  converter (M61h); the machine that moves floors, ceilings and lights.
- **In the kit of the file** (`kits/gen1`): reading lumps, the tree, the grid and the sight table, and
  the old map makers' tricks.
- **In the game**: what a line's or a room's `kind` means, when it goes off, its speeds and sounds.

## Rules

- **Fill, check, finish, in that order**: `check_form` needs nothing worked out; `finish_form` trusts
  every number. A reader that checks its own numbers may finish at once, and a test holds it to
  `check_form`.
- **The order of the lines is the reader's** and is never changed: games try them in it.
- **In play, change a form only through `change.hpp`**, or a reader of the news misses it. What a
  thing means for a body in the room is the machine's business, not the setter's.
- **Nobody is called back.** A reader keeps a cursor and reads when it is ready; on `News::whole` it
  reads the whole form.
- **Odd is not wrong.** Level makers leave outlines open and put a room on both sides of a line on
  purpose. Tell it; the converter mends it.
- **A new kind of door is a row, not code.** A `Mover` says what it does; its kind, speed, sound and
  messages are the game's, which hears of each event through `MoverHooks::told`.
- **A mover arrives a tic after the height is right**, when a step would pass it, and a goal on the wrong side
  is reached in one jump. Both are play: do not tidy them.
- **The machine never looks at a body.** `MoverHooks::fits` asks the game's own movement, so one
  machine serves bodies on the form and bodies on the 3D map's solids.
- **State is plain values**, movers named by their place, so a level can be copied and set back.
- **Slopes and joined rooms have a shape and no user yet.** Code that cannot take one asks `is_plain` and
  refuses with the room's number. The first game that needs them builds the rest.
- **Two lists of pictures**: a wall's and a floor's picture of one name are two numbers.

## Checking

`make test T=sectors`, `make lab LAB=sector-form`, and every level of a real archive through the
check with the file kit's lab (`gen1` § Checking): `broken-forms` must be 0.
