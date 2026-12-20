// FRAME GENERATION IN THE WINDOW (vid_framegen, M105i): on Apple GPUs with MetalFX's frame
// interpolator, a frame made between every two the game draws, so the window shows twice the
// frames it draws (render/frame_gen.hpp makes them; this is the window's half).
//
// - AT START (`open_frame_gen`): with vid_framegen 1, outside classic mode, on an SDR surface shown
//   by Dawn's own swap chain (not vid_hdr's float one, not vid_sidepresent's), the interpolator's
//   side device and the show pass are made. Every world is then made for `world_format` (RGBA8,
//   the interpolator's colour) instead of the surface's. Where it cannot run (no Metal side path,
//   an older macOS, a GPU that cannot share) one log line says why and nothing changes.
// - EACH FRAME the world draws (world_draw.cpp, `set_world_frame_gen`): the post pass writes into
//   `frame_gen_target` (one of the two shared images); `frame_gen_pack` hands the frame's depth and
//   motion over in the same encoder when the frame is drawn at the window's size (no r_scale
//   under 1); after the submit `frame_gen_show` makes the frame between the last drawn one and
//   this one and shows the made frame in the surface's image, or the drawn one when none was made
//   (the first frame, a new world or size, a menu or the console up, an unpaced timedemo,
//   vid_framegen 0, or a window that already draws at the display's refresh: `frame_gen_worth`).
// - THE SECOND PRESENT (`frame_gen_second`, in the window's acquire): the next frame's input,
//   step and 2D are made while the made frame is on the screen; then, before that frame acquires
//   its own image, the drawn frame is shown in one and presented. No time is spent waiting: the
//   next frame's work spaces the two presents. The cost: the drawn frame reaches the screen that
//   much later (about half a frame when the CPU's part and the GPU's are alike).
//
// ge:summary The window's frame generation: vid_framegen, the shared target, two presents a frame
// ge:keywords vid_framegen frame-generation frame_gen metalfx interpolator open_frame_gen
// ge:keywords world_format frame_gen_target frame_gen_pack frame_gen_show frame_gen_second
// ge:skill render shooter
#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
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
  bool pending = false;   // a made frame was shown: the drawn one waits for the second present
  bool on_plain = false;  // this frame went into `plain`
  bool said = false;      // a failure logged once
  WGPUTextureView bound = nullptr;  // the world depth target the pack reads
  uint64_t shown_ns = 0;            // when the last drawn frame was shown
  double interval_s = 1.0 / 60.0;   // between two drawn frames, smoothed
  // NOT ABOVE THE DISPLAY'S RATE (`frame_gen_worth`): frames are made only while the frames
  // drawn alone come slower than the display's refresh (the window sets `refresh_hz`; 0 unknown).
  double refresh_hz = 0;
  double alone_s = 0;       // between two drawn frames shown alone, smoothed (0: none yet)
  bool made_last = false;   // the last drawn frame had a made frame before it
  uint64_t decided_ns = 0;  // when making frames began, or the rate was last learnt again
  int retest = 0;           // frames left to show alone while the rate is learnt again
};

// vid_framegen at start, after the surface's first `configure` and vid_sidepresent: the side
// device and the passes, the show pass writing `surface_format` (`hdr`: the surface's float
// format, which the interpolator's 8-bit frames cannot fill). Null where it is off or cannot run
// (one log line saying why).
std::unique_ptr<WindowFrameGen> open_frame_gen(ge::gpu::Device& device, bool on, bool classic,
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
// Whether this drawn frame gets a made frame before it, by the display's refresh: only while the
// frames drawn alone come more than a quarter slower than the refresh, learnt again every few
// seconds of made frames by a short run shown alone. `gap_s` is the time since the last drawn
// frame was shown; always true where the refresh is unknown.
bool frame_gen_worth(WindowFrameGen& g, double gap_s, uint64_t now_ns);
// After the world's frame was submitted: the frame between the last drawn one and this one made
// (when allowed and packed) and the made frame, else the drawn one, drawn into `target` (the
// surface's image) and submitted.
void frame_gen_show(ge::gpu::Device& device, WindowFrameGen& g, const ge::render::FrameView& view,
                    const wgpu::TextureView& target);
// In the window's acquire, before the frame's own image: with a made frame shown last frame, the
// drawn frame shown in an image from `acquire` and given to `present`.
void frame_gen_second(ge::gpu::Device& device, WindowFrameGen& g,
                      const std::function<wgpu::TextureView()>& acquire,
                      const std::function<void()>& present);

}  // namespace shooters_edge::client
