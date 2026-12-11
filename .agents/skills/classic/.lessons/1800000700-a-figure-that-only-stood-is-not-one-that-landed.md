---
title: A figure that has only stood keeps its torso level; make the original's figure act before a frame is compared
date: 2026-12-03
scope: games/shooters_edge/q3/labs/gpu_q3_figure_stage.cpp
concepts: [q3-figure, torso-pitch, swing, slack, land, pixel-match, third-person, q3-look]
---

A Quake III figure's torso follows three quarters of its view's pitch only once something has
set it swinging: any animation of legs or torso other than standing forces the swing, and it
then stays where it swung to while the view holds still. A figure that has done nothing but
stand since it entered keeps its torso level while the pitch is within the swing's slack (15
degrees). Both are the game's own behaviour (`q3_pose_figure` gives either), so a still frame of
"a standing figure looking down ten degrees" has two right answers.

Which one the original's frame shows depends on how the player got there: placed a hair into
the floor or above it, the player comes down and lands, and its torso tips. A close view tipped
ten degrees scored 70 to 89% of pixels within 4 levels with every part of the figure a few
pixels off, which looked like a fault in the level of detail or the tags and was neither.

**The rule:** stage the history as well as the pose. The lab's stand lands first
(`stage_figure`), and the original's frames are taken after the figure has hopped once, long
before the shot (`porting/parity/q3-look/shots.sh`, the `figure` modes). The same view then
holds 99.90%.

**How to tell:** a whole part displaced by a rotation about the hips, with the legs matching,
is the pose's history; a level of detail or a tag gone wrong moves outlines without turning them.
