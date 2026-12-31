// THE STREAM'S PICTURES (the GPU half of client/window/window_stream.hpp): the frame the window
// shows, made the stream's size on the GPU and read back a frame or two later without waiting for
// it, and THE LIGHT that says the window is live, drawn onto the frame after the picture was taken,
// so the player sees it and no viewer does.
//
// - `take` before `light`, both between the surface's acquire and its present.
// - Everything the window draws is in the picture (menus, console, chat); the light is not.
// - A picture still being read back when the GPU falls behind is left out, never waited for.
//
// ge:summary The shown frame read back at a stream's size, and the player's own LIVE light
// ge:keywords stream live picture readback letterbox live-light on-air
// ge:skill render replay
// ge:test tests/shooters_edge_window_stream_test.cpp
#pragma once

#include <cstdint>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/readback_ring.hpp"
#include "gpu/target.hpp"
#include "render/frame.hpp"
#include "render/ui_pass.hpp"
#include "shooters_edge/client/window/window_stream.hpp"
#include "ui/draw.hpp"

namespace shooters_edge::client {

// Where a `from`-sized frame lies within a `to`-sized picture: as large as fits, centred.
struct StreamFit {
  float x = 0, y = 0, width = 0, height = 0;
  int taps = 1;  // samples a side, each the blend of four pixels, that cover one of its pixels
};
StreamFit stream_fit(uint32_t from_w, uint32_t from_h, uint32_t to_w, uint32_t to_h);

// The light's marks at the top of a `width` x `height` window; nothing for no light.
void draw_stream_light(ge::ui::DrawList& list, const StreamLight& light, int width, int height,
                       double t);

class StreamPicture {
 public:
  StreamPicture() = default;
  ~StreamPicture();
  StreamPicture(const StreamPicture&) = delete;
  StreamPicture& operator=(const StreamPicture&) = delete;

  // The pictures that came back handed over, and `shown` taken when one is due.
  void take(ge::gpu::Device& device, WindowStream& stream, const ge::gpu::Target& shown,
            uint64_t now_ns);
  // The light onto `shown`, the frame about to be presented.
  void light(ge::gpu::Device& device, const WindowStream& stream, const ge::gpu::Target& shown,
             uint64_t now_ns);

  const ge::gpu::ReadbackRing& ring() const { return ring_; }

 private:
  bool build(ge::gpu::Device& device);
  bool build_light(ge::gpu::Device& device, wgpu::TextureFormat format);

  ge::gpu::Device* device_ = nullptr;
  ge::gpu::PipelineSet pipelines_;
  bool built_ = false, broken_ = false;
  wgpu::BindGroupLayout layout_;
  wgpu::Buffer uniform_;
  wgpu::Sampler sampler_;
  uint32_t p_scale_ = 0;
  wgpu::Texture kept_;  // the shown frame where a shader can read it
  uint32_t kept_w_ = 0, kept_h_ = 0;
  wgpu::TextureFormat kept_format_ = wgpu::TextureFormat::Undefined;
  ge::gpu::Target sized_;
  ge::gpu::ReadbackRing ring_{3};
  ge::gpu::Image back_;

  ge::gpu::PipelineSet light_pipelines_;
  ge::render::UiPass ui_;
  bool light_built_ = false;
  wgpu::TextureFormat light_format_ = wgpu::TextureFormat::Undefined;
  ge::render::FrameRecorder rec_;
  ge::ui::DrawList list_;
};

}  // namespace shooters_edge::client
