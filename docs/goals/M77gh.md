Status: open
Milestone: **Return to Castle Wolfenstein's things in Quake II and Quake III Arena**: `cr_items rtcw` there too
Exit: each game's full install played with its weapons and items by role, its slots tested
Labs: `se-client --remix-items=1`

Needs M77gg. Both games' rules name their things in code and wear another game's by name (`sv_wear`), so each
needs a table of names from the lent records (`classic/lent_things.hpp`) rather than Quake's arsenal rows; and
Quake's bar and its pickup words still say the Quake weapon's name under any `cr_items`, which this row puts
right for every pair.
