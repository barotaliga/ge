// FRAME GENERATION IN THE WINDOW (vid_framegen, M105i): a frame made between every two the game
// draws, by MetalFX's interpolator or the engine's own maker, so the window shows twice the frames
// it draws (render/frame_gen.hpp makes them; this is the window's half).
//
// - AT START (`open_frame_gen`): with vid_framegen on, outside classic mode, on an SDR surface
// shown
//   by Dawn's own swap chain (not vid_hdr's float one, not vid_sidepresent's), the interpolator's
//   side device and the show pass are made. Every world is then made for `world_format` (RGBA8,
//   the interpolator's colour) instead of the surface's. Where it cannot run (no Metal side path,
//   an older macOS, a GPU that cannot share) one log line says why and nothing changes.
// - EACH FRAME the world draws (world_draw.cpp, `set_world_frame_gen`): the post pass writes into
//   `frame_gen_target` (one of the two shared images); `frame_gen_pack` hands the frame's depth and
//   motion over in the same encoder when the frame is drawn at the window's size (no r_scale
//   under 1); after the submit `frame_gen_show` makes the frame between the last drawn one and
//   this one, or none (the first frame, a new world or size, a menu or the console up, an unpaced
//   timedemo, vid_framegen 0, or a window that already draws at the display's refresh:
//   `frame_gen_worth`).
// - THE IMAGES COME LAST: while frames may be made (vid_framegen on, paced, nothing over the
//   world), the window's acquire hands out a stand-in (`frame_gen_stand_in`) instead of the
//   surface's image, so the frame's scene is encoded and submitted before any image is asked
//   for. `frame_gen_show` then acquires, shows and presents the made frame, then acquires, shows
//   and presents the drawn one, back to back, and the window's own present is skipped
//   (`frame_gen_presented`). Asked for earlier, an image would wait on the display while the
//   two last frames are still up, and the scene would start a refresh or two late. The cost: the
//   drawn frame reaches the screen one made frame later (about half a frame). The stand-in keeps
//   the drawn frame for a screenshot (`shown_target`).
//
// ge:summary The window's frame generation: vid_framegen, the shared target, two presents a frame
// ge:keywords vid_framegen frame-generation frame_gen metalfx interpolator open_frame_gen
// ge:keywords world_format frame_gen_target frame_gen_pack frame_gen_show frame_gen_stand_in
// ge:keywords late-acquire shown_target frame_gen_presented
// ge:skill render shooter
#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/surface.hpp"
#include "gpu/target.hpp"
#include "render/frame.hpp"
#include "render/frame_gen.hpp"
#include "render/view.hpp"

namespace shooters_edge::client {

struct WindowFrameGen {
  ge::render::FrameGen fg;
  ge::gpu::PipelineSet pipelines;     // the pack and the show (no world's: one for every world)
  ge::gpu::Target plain;              // where a frame goes while the shared images are not there
  bool images = false;                // the shared images made at fg.width x fg.height
  uint32_t tried_w = 0, tried_h = 0;  // the size last asked for (a refused one not asked again)
  bool want = false;                  // vid_framegen now (0: each drawn frame shown alone)
  bool allowed = false;   // this frame may make one (the window: paced, no menu or console)
  bool packed = false;    // this frame's depth and motion were handed over
  bool on_plain = false;  // this frame went into `plain`
  bool said = false;      // a failure logged once
  WGPUTextureView bound = nullptr;  // the world depth target the pack reads
  uint64_t shown_ns = 0;            // when the last drawn frame was shown
  double interval_s = 1.0 / 60.0;   // between two drawn frames, smoothed
  // ONLY WHERE IT PAYS (`frame_gen_worth`): frames are made only while they show more frames
  // than drawing alone, by the display's refresh (the window sets `refresh_hz`; 0 unknown) and
  // the interpolator's GPU time.
  double refresh_hz = 0;
  double alone_s = 0;       // between two drawn frames shown alone, smoothed (0: none yet)
  bool made_last = false;   // the last drawn frame had a made frame before it
  uint64_t decided_ns = 0;  // when making frames began, or the rate was last learnt again
  int retest = 0;           // frames left to show alone while the rate is learnt again
  // THE IMAGES COME LAST: the window sets the two hooks once; `timed` is the frame's first
  // acquire (the one the pacing times).
  std::function<wgpu::TextureView(bool timed)> acquire;
  std::function<void()> present;
  ge::gpu::Target stand;      // the stand-in handed out by the acquire; then the drawn frame
  bool late = false;          // this frame's image is the stand-in
  bool shown_inside = false;  // `frame_gen_show` presented this frame (the window skips its own)
  bool stand_shown = false;   // the last frame shown is in `stand` (the surface's was presented)
};

// vid_framegen at start, after the surface's first `configure` and vid_sidepresent: the side
// device and the passes, the show pass writing `surface_format` (`hdr`: the surface's float
// format, which the interpolator's 8-bit frames cannot fill). Null where it is off or cannot run
// (one log line saying why). `maker` is vid_framegen's value: 0 off, 1 the best maker here, 2 the
// engine's own even where MetalFX runs; the log names the one that opened.
std::unique_ptr<WindowFrameGen> open_frame_gen(ge::gpu::Device& device, int maker, bool classic,
                                               bool side_present, bool hdr,
                                               wgpu::TextureFormat surface_format);
// The format every world's last passes write: RGBA8 with frame generation, else the surface's.
wgpu::TextureFormat world_format(const WindowFrameGen* fg, wgpu::TextureFormat surface);

// Where this frame's post pass draws (`targets` the world's, `width` x `height` the window's):
// one of the shared images, made again for a new size; a new world's targets start a new run.
const wgpu::TextureView& frame_gen_target(ge::gpu::Device& device, WindowFrameGen& g,
                                          const ge::render::FrameTargets& targets, uint32_t width,
                                          uint32_t height);
// The frame's depth and motion handed over in its encoder, when the world drew at the window's
// size (`targets`) into the shared image.
void frame_gen_pack(ge::gpu::Device& device, WindowFrameGen& g,
                    const ge::render::FrameTargets& targets, ge::render::FrameRecorder& rec,
                    wgpu::CommandEncoder& encoder);
// Whether this drawn frame gets a made frame before it: only while making frames shows a quarter
// more frames than drawing alone (`frame_gen_pays`, with the interpolator's GPU time from the
// side path, `FrameGen::side_gpu_ms`), learnt again every few seconds of made frames by a short
// run shown alone. `gap_s` is the time since the last drawn
// frame was shown; always true where the refresh is unknown.
bool frame_gen_worth(WindowFrameGen& g, double gap_s, uint64_t now_ns);
// The rule behind it: frames drawn alone `alone_s` apart show min(1 / alone_s, refresh) a
// second; with a made frame between each two, each drawn frame also waits the interpolator's
// `side_s`, so min(2 / (alone_s + side_s), refresh). Worth it when the second beats the first
// by a quarter (`refresh_hz` 0: no cap).
bool frame_gen_pays(double alone_s, double side_s, double refresh_hz);
// The window's acquire, first: while frames may be made (`want` and `allowed`, the hooks set),
// the stand-in (`width` x `height` in `format`) and no image asked for; else an empty view and the
// window acquires its image itself.
wgpu::TextureView frame_gen_stand_in(ge::gpu::Device& device, WindowFrameGen& g, uint32_t width,
                                     uint32_t height, wgpu::TextureFormat format);
// After the world's frame was submitted: the frame between the last drawn one and this one made
// (when the frame's image is the stand-in and the frame was packed). With the stand-in, the made
// frame and the drawn one each shown in an image from `acquire` and given to `present`; else the
// drawn frame shown in `target` (the surface's image), which the window presents.
void frame_gen_show(ge::gpu::Device& device, WindowFrameGen& g, const ge::render::FrameView& view,
                    const wgpu::TextureView& target);
// The window's present: whether this frame was already presented by `frame_gen_show` (cleared).
bool frame_gen_presented(WindowFrameGen* g);
// What a screenshot of the frame just shown copies: the stand-in when the surface's images were
// presented inside the frame, else the surface's image.
ge::gpu::Target shown_target(const WindowFrameGen* g, const ge::gpu::Surface& surface);

}  // namespace shooters_edge::client
