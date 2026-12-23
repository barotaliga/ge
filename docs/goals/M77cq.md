Status: done
Milestone: **Scopes and binoculars for any shooter**: a lens's widest and narrowest view, its steps, its drift, the mouse slowed by how far it looks
Exit: `genres/shooter` holds the lens as data and its step; Shooter's Edge's own rifle uses one when M126f makes it; the classic games' zoom key keeps its feel
Labs: none (`tests/shooter_lens_test.cpp`)

`genres/shooter/lens.hpp` holds a lens as data (widest and narrowest view, steps, sway) with its view,
its mouse, its ease and its sway; the zoom key looks through one. `+zoom` narrows to 35 degrees and slows
the mouse as before; `zoom_in` and `zoom_out` step closer while it is held. A weapon with a scope sets
`Controls::scope` while it is in hand and the key looks through that instead.

Shooter's Edge has no rifle yet: its scoped rifle is one of M126f's twelve weapons, and takes its lens
from here. Moving Return to Castle Wolfenstein onto it is M77fz.
