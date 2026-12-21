Status: in progress
Milestone: **The scene behind the sky in the 46 family's classic picture**: a small model of the far land somewhere in a map, drawn from its own point under every frame, in a fog of its own
Exit: `brush/app/distance_fog.hpp` (`SkyScene`, `FrameFog::scene`, `view_fog`); drawn by `material_draw` in the frame, a portal's view and all; a frame without one costs and draws as before
Labs: `q3-look` (`--sky-scene`, `--scene-fog`)

**Built (2026-12-21).** The scene is one more view of the classic picture's frame, drawn first: the
world's own surfaces from the scene's point, turned as the player's eye is, every area open and
nothing placed, moving or lit by a moving light in it. The depth starts again and the frame's own
view goes over it. The sky is drawn in that first view alone; the frame starts as the colour of the
scene's own fog, which stands there in place of the air's, and with none nothing there is fogged.
The buffers grow by a view's room on the first frame that has a scene, so a map without one keeps
its size. Test: `tests/brush_distance_fog_test.cpp`.

Next: Return to Castle Wolfenstein's module names the scene of a map that has one (the port's side).
The modern look draws none yet.
