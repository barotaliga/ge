Status: done
Milestone: **Every classic game's HUD held to pictures of the original**: a lab lays each state beside the original's and scores the difference
Exit: the comparison in Return to Castle Wolfenstein's HUD lab (`--original=<folder>`: side by side, mean difference) is a helper of `engine/lab` that the HUD labs of Quake, Quake II and Quake III Arena use
Labs: `se-hud`, `se-q2-hud`, `se-q3-hud`

One command a game: `games/shooters_edge/labs/original_hud.sh --game=q1|q2|q3 --install=<folder>`. It
stages each moment in the original (27 in all), keeps its frame, the same frame bare and the player's
state, and runs the game's HUD lab with `--original`, which draws ours over the bare frame and scores it.
The whole-frame difference and its picture are `engine/lab/diff.hpp`'s `diff_pictures`, which was there
already: no engine code was needed. What the three labs share beyond it (the moments read, the HUD's own
pixels scored, the table) is `games/shooters_edge/labs/hud_original.hpp` and `hud_fit.hpp`; Return to
Castle Wolfenstein's lab can move onto them in a session of its licence.

The HUD's own pixels within 4 levels of the original's (software look, 640x480):

| Game | Moments | Within 4 levels |
| --- | --- | --- |
| Quake | 12 | 100 % in every one |
| Quake II | 8 | 100 % in every one |
| Quake III Arena | 7 | 100 % watching; 80 to 86 % playing |

Faults it found, fixed: Quake's ammunition counts stood 4 art pixels left and had a shadow; the
pentagram's 666 was not red; under `vid_ref soft` a power's or a blow's tint left the bar out (Quake,
Quake II); Quake II's selected item stayed on a powerup used up or thrown.

Left in Quake III Arena: the head, the ammunition box and the armour turned as models are lit too hard and
drawn too sharp (row M77cs2); the head looks about at random, so it never matches whole. On purpose: the
team band over parts of the view past white, and the last pixel of the flags' boxes.
