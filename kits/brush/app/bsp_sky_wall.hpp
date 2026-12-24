// A SKY FACE AS A WALL: what stands behind one is never seen, whatever draws it.
//
// The engine's sky fills the pixels nothing was drawn at (the cleared depth), so a frame gives a
// sky face's pixels that depth before its sky (`open_sky`). Left so, everything drawn later is
// tested against nothing there: an item in a room behind the sky's face, a flame, a pool, would
// all be drawn on the sky. So a frame
//
// - draws its solid things (figures, items) while the sky's faces still stand in the depth, then
//   opens the sky: `open_sky` marks the pixels where a sky face is still the nearest thing (its
//   depth met exactly, so a figure before the sky keeps its own) and clears those alone;
// - closes it when the sky, its land and its clouds are in (`close_sky`): the faces' depth put
//   back wherever nothing nearer stands, for all that is drawn after (flames, liquids, smoke,
//   particles, sprites).
//
//   const bool late = sky_opens_late(bsp);
//   encode_bsp(..., over, !late);
//   ... the figures ...
//   if (late) open_sky(bsp, pipelines, rec, encoder, targets, frame);
//   ... the sky, the clouds, encode_bsp_veil ...
//   close_sky(bsp, pipelines, rec, encoder, targets, frame);
//
// A second view (bsp_views.hpp's portal) opens its sky as it is drawn; `close_sky_view` puts its
// faces back before the figures are drawn into it.
//
// Each draws the sky's faces alone, a handful of triangles with no colour. Nothing at all where no
// sky face is in view or the map's faces show a sky of their own (their depth was never cleared).
//
// ge:summary Sky faces hide what stands behind them: the sky opened after the figures, closed again
// ge:keywords sky-face sky-wall open_sky close_sky sky_opens_late seen-through-the-sky occlusion
// ge:keywords item-in-the-sky depth-restore sky-pass sky-wall-pass sky-mask
// ge:skill brush render
#pragma once

#include "brush/app/bsp_draw.hpp"
#include "brush/app/bsp_views.hpp"

namespace ge::brush::app {

// Whether this frame's sky can be opened after the figures (`open_sky`); if not, `encode_bsp`
// opens it itself (its `open` true).
bool sky_opens_late(const BspDraw& draw);
// "bsp.sky": the pixels where a sky face is the nearest thing to the cleared depth.
void open_sky(const BspDraw& draw, const gpu::PipelineSet& pipelines, render::FrameRecorder& rec,
              wgpu::CommandEncoder& encoder, const render::FrameTargets& targets,
              const render::FrameGroup& frame);
// "bsp.sky.wall": the sky faces' depth put back where nothing nearer stands.
void close_sky(const BspDraw& draw, const gpu::PipelineSet& pipelines, render::FrameRecorder& rec,
               wgpu::CommandEncoder& encoder, const render::FrameTargets& targets,
               const render::FrameGroup& frame);
// The same in a view of its own (`encode_bsp_portal`).
void close_sky_view(const BspDraw& draw, const BspView& view, const gpu::PipelineSet& pipelines,
                    render::FrameRecorder& rec, wgpu::CommandEncoder& encoder);

}  // namespace ge::brush::app
