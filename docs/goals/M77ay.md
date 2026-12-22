Status: in progress
Milestone: **Materials named with backslashes** found as they are written, under the second third-family generation's look-up rules
Exit: a definition `a\b\c` is found by `a\b\C.tga` and not by `a/b/c`, in both of that game's rule sets
Labs: none (`tests/brush_material_rtcw_test.cpp`)

**Built (2026-12-22).** A definition whose name holds `\` was counted as one no name reaches, so a
model that names its material so was drawn as the stand-in. It is now looked up like any other path:
as it is written, without case, cut at the first `.`, the two slashes apart.

Next: the tram's barrel looked at in the game.
