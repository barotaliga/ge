Status: done
Milestone: **The game going on in a part of the screen**: a page over a match keeps the game in view in a rectangle of its own, drawn whole and in its own proportions
Exit: a game's screen says each frame in which rectangle of the window the 3D view goes, and the window draws it there at that size with the lens of that shape, in the classic look and the modern one; none said, the view is drawn as before; a smaller view size shows the whole view smaller in a shader-scripted map's classic picture too, where it was cropped by its border
Labs: se-q3-world (`--view-box`, `--viewsize`; `tests/shooters_edge_screen_2d_test.cpp`, `tests/bsp_material_show_test.cpp`)

**Built (2026-12-22).** `GameScreen::view_box` (`client/module/game_screen.hpp`) answers a rectangle in the
window's pixels, which the window keeps in the picture (`look::Picture::view_box`); `picture_rect`
(`client/world/world_draw.hpp`) is where the view goes: the box, or the view size's rectangle. The world's
targets are made at that rectangle's size (made again when the size changes, never when it only
moves), so the lens has its proportions and a smaller view costs less; the classic picture is shown
in it (`ShowBox`, `kits/bsp/app/material_show.hpp`), black round it. A field of view across, where
a game counts one, is of the rectangle's shape.

Next: Return to Castle Wolfenstein's page for picking a side asks for its rectangle.
