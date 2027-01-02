Status: done
Milestone: **Palette pictures and their light**: pictures kept as palette numbers, with holes, coloured through a light table for each pixel
Exit: A room and a sprite of palette numbers drawn through a light table in bands, equal byte for byte to a CPU twin; the palette changed for the whole screen from one frame to the next; older games' pictures unchanged
Labs: `gpu-palette`
Phase: 1.5

Asked for by the owner on 2027-01-02: what another game needs goes in the engine, and sprite drawing is the
engine's. The games it is for are a sprite shooter in rooms (Doom, later Duke Nukem 3D) and an original
2D game. This file says all there is to build; the thread opens no game's source, no GPL directory of this tree
and not the game's ledger in `porting/`.

- **A picture with holes**: palette numbers, a mask of which pixels are there, and an origin. It extends
  `vfs::IndexedPicture`, so a picture needs no colour given up for see-through.
  An original 2D game with a palette uses the same.
- **Drawn through a table.** Surfaces and sprites keep their numbers on the GPU. Each pixel takes its table row
  from a light and its distance by a rule the game hands in as data (steps, slope, lowest and highest row), or
  one fixed row for the whole view or one draw. No smoothing in this mode.
- **Any size of table and any number of palettes**: today's reader knows 64 rows and one palette; M61d brings
  the reader of other counts.
- **The screen's palette** is picked each frame, so a tint is another palette and costs nothing.
- Above the lowest quality the same pictures are drawn in full colour with the engine's light; the switch
  is the setting every classic game has, and is the game's to make.

- **Written in:** engine; the thread works under MPL-2.0.
- **Starts after:** M61af (both change the sprite pass; one thread does one after the other).
- **Can run beside:** M61d to M61g, M61ai, M61ak.

Done: `render/palette_frame.hpp` (faces and sprites as numbers), `render/palette_light.hpp` (rules and
their CPU twins), `vfs/holed_picture.hpp`, and frames of numbers in the sprite pass
(`number_frame`, `set_sprite_colours`). docs/rendering.md § Palette pictures.
