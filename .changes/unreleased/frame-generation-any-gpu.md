---
type: Added
title: Frame generation on every GPU, not only Apple's
---

`vid_framegen` makes the frame between two drawn ones on any GPU: `create_frame_gen` picks MetalFX's
interpolator where the GPU has it and the engine's own maker (`engine/render/frame_interp.hpp`,
WGSL compute) everywhere else; `frame_gen_maker` names it. `gpu::Modern`'s `Support::not_built` is
now `Support::not_used`, with the reason a feature is left alone.
