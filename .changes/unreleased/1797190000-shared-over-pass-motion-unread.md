---
type: Changed
title: A game can drop the motion target when nothing reads it, and draws can share one pass
---
`FrameTargets::motion_read` (default true) says whether anything reads the motion target this
frame; when a game sets it false, every pass that draws into it clears and discards it, so a tile
GPU never loads or stores it. `open_over_pass` opens one pass over the picture, motion and depth
targets, and `draw_morph`, `draw_sprites` and `draw_particles` draw into a pass the game opened, so
models and sprites can share one pass instead of one each.
