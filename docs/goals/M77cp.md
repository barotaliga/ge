Status: done
Milestone: **The place you stand in, named on the screen**: "You are near the Sea Wall door", for any shooter
Exit: `genres/shooter` answers which named place a player stands in, from brushes a map marks or from a list of points; the HUD line is a setting; the classic games' place names and Shooter's Edge's own maps feed it
Labs: the HUD labs of the games that show it

`genres/shooter/places.hpp`'s `place_here` answers from areas (the smallest one round the player) and then
from the nearest point. An area is a box, cut by slanted sides where it has them, and the question may be
asked for a whole body as well as a point. A map marks its own with `_place` on any entity (`classic/locs.hpp`'s
`map_places`), and the map compiler writes one for each `area` of a plan, so every map of ours names its
rooms. The line is the HUD's `place` element, off until `hud_element place show 1`. Moving Return to Castle Wolfenstein onto it is M77fz.
