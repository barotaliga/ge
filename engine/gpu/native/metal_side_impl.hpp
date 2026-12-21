// The Metal side path's state, shared by its files (metal_side.cpp: the device, images, mesh draws
// and the exchange with Dawn; metal_side_fx.cpp: MetalFX's scalers). Apple builds only: included
// after metal-cpp's headers, and nothing outside engine/gpu/native includes it.
//
// ge:summary The Metal side path's device, images, scalers and interpolators, shared by its files
// ge:keywords gpu native-side-path metal metal-cpp metalfx metal_side impl
// ge:skill gpu
// ge:test tests/gpu_metal_side_test.cpp
#pragma once

#if defined(GE_GPU_NATIVE_METAL)

#include <IOSurface/IOSurfaceRef.h>

#include <Foundation/Foundation.hpp>
#include <Metal/Metal.hpp>
#include <MetalFX/MetalFX.hpp>
#include <atomic>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "gpu/native/metal_side.hpp"
#include "prof/zones.hpp"

namespace ge::gpu::metal {

// IOSurface textures are managed on macOS (CPU and GPU copies kept in step by the driver) and
// shared on iOS, as Dawn creates its own over the same surface.
#if TARGET_OS_OSX
constexpr MTL::StorageMode kSurfaceStorage = MTL::StorageModeManaged;
#else
constexpr MTL::StorageMode kSurfaceStorage = MTL::StorageModeShared;
#endif

// The Metal pixel format of a side image's format, and its bytes a pixel.
MTL::PixelFormat pixel_format(MetalSide::Format f);
uint32_t bytes_per_pixel(MetalSide::Format f);
// The MetalFX scalers the device runs, as `NativeCaps::upscaler` names them (metal_side_fx.cpp).
std::string metalfx_on(MTL::Device* device);
// The frame generation the device runs, as `NativeCaps::frame_gen` names it (metal_side_fx.cpp).
std::string frame_gen_on(MTL::Device* device, std::string* why);

struct Image {
  uint32_t width = 0;
  uint32_t height = 0;
  MetalSide::Format format = MetalSide::Format::rgba8;
  IOSurfaceRef surface = nullptr;
  NS::SharedPtr<MTL::Texture> texture;
  bool handed_over = false;
  wgpu::SharedTextureMemory shared;  // Dawn's import of the surface (the first share)
  wgpu::Texture dawn_texture;        // and its texture, the same every frame
  // Dawn's end-of-access events: the next command buffer on the image waits on each.
  std::vector<std::pair<NS::SharedPtr<MTL::SharedEvent>, uint64_t>> waits;
};

// A MetalFX scaler (metal_side_fx.cpp): one of the two, and for a temporal one the depth texture
// the packed depth image is unpacked into each frame.
struct Scaler {
  MetalSide::ScalerDesc desc;
  NS::SharedPtr<MTLFX::SpatialScaler> spatial;
  NS::SharedPtr<MTLFX::TemporalScaler> temporal;
  NS::SharedPtr<MTL::Texture> depth;  // Depth32Float at the render size
};

// A MetalFX frame interpolator (metal_side_fx.cpp) and the depth texture the packed depth image is
// unpacked into each frame.
struct Interpolator {
  MetalSide::InterpolatorDesc desc;
  NS::SharedPtr<MTLFX::FrameInterpolator> fi;
  NS::SharedPtr<MTL::Texture> depth;  // Depth32Float at the frame's size
};

// A rasterization rate map (metal_side_rate.cpp): the map, its parameters for the resolve, and the
// physical image its passes render into.
struct RateMap {
  uint32_t width = 0, height = 0;  // the screen
  NS::SharedPtr<MTL::RasterizationRateMap> map;
  NS::SharedPtr<MTL::Buffer> params;
  NS::SharedPtr<MTL::Texture> physical;  // RGBA8 at the map's physical size
};

}  // namespace ge::gpu::metal

namespace ge::gpu {

struct MetalSide::Impl {
  NativeCaps caps;
  NS::SharedPtr<MTL::Device> device;
  NS::SharedPtr<MTL::CommandQueue> queue;
  // Signalled by every command buffer the side path commits, one value higher each time: the
  // fence Dawn's access to an image begins behind.
  NS::SharedPtr<MTL::SharedEvent> done;
  uint64_t done_value = 0;
  wgpu::SharedFence done_fence;  // `done` imported into Dawn's device (the first share)
  WGPUDevice fence_device = nullptr;
  std::vector<metal::Image> images;
  std::vector<NS::SharedPtr<MTL::RenderPipelineState>> pipelines;
  std::vector<metal::Scaler> scalers;
  std::vector<metal::Interpolator> interpolators;
  // The pass that writes a temporal scaler's depth from a packed depth image (made at the first).
  NS::SharedPtr<MTL::RenderPipelineState> unpack_depth;
  NS::SharedPtr<MTL::DepthStencilState> unpack_state;  // always passes, writes
  std::vector<metal::RateMap> rate_maps;
  // The pass that spreads a rate map's physical image over the screen (made at the first map).
  NS::SharedPtr<MTL::RenderPipelineState> resolve_rate;

  // A mesh draw at a rate map's rates, resolved into the image (metal_side_rate.cpp).
  bool draw_mesh_rated(metal::Image& im, MTL::RenderPipelineState* state, uint32_t groups,
                       const float clear_rgba[4], metal::RateMap& rate, std::string* why);

  ~Impl() {
    if (last) last->waitUntilCompleted();  // the GPU done with the images before they go
    for (metal::Image& im : images) {
      if (im.surface != nullptr) CFRelease(im.surface);
    }
  }

  metal::Image* get(ImageId which) {
    return which == 0 || which > images.size() ? nullptr : &images[which - 1];
  }

  // The GPU time of the side path's command buffers finished since the last take_gpu_time, in
  // ns and buffers, added by each buffer's completed handler (on Metal's own thread; shared, so a
  // handler that runs after the side is gone still has it).
  struct GpuTime {
    std::atomic<uint64_t> ns{0};
    std::atomic<uint32_t> buffers{0};
  };
  std::shared_ptr<GpuTime> gpu_time = std::make_shared<GpuTime>();

  // The last command buffer committed, kept to read its status at the next one (and waited on
  // before the images go).
  NS::SharedPtr<MTL::CommandBuffer> last;

  // Whether the last command buffer failed on the GPU; it does not wait for one still running.
  bool last_failed(std::string* why) {
    if (!last || last->status() != MTL::CommandBufferStatusError) return false;
    last.reset();
    *why = "The Metal side path's commands failed on the GPU.";
    return true;
  }

  // One command buffer: wait on the images' events, record, signal `done` and commit. The CPU
  // waits for the GPU only when `wait` asks (a read-back); otherwise Dawn's access to the images
  // begins behind `done`, so the GPU keeps the order and the CPU goes on to the next frame. A
  // failure of a command buffer that was not waited on is reported by the next call.
  template <class Record>
  bool run(std::initializer_list<metal::Image*> ims, Record&& record, std::string* why,
           bool wait = false) {
    GE_ZONE("metal.run");
    if (last_failed(why)) return false;
    NS::AutoreleasePool* pool = NS::AutoreleasePool::alloc()->init();
    MTL::CommandBuffer* cb = queue->commandBuffer();
    for (metal::Image* im : ims) {
      if (im == nullptr) continue;
      for (const auto& [event, value] : im->waits) cb->encodeWait(event.get(), value);
      im->waits.clear();
    }
    {
      GE_ZONE("metal.record");
      record(cb);
    }
    cb->encodeSignalEvent(done.get(), ++done_value);
    cb->addCompletedHandler([time = gpu_time](MTL::CommandBuffer* done_cb) {
      const double s = done_cb->GPUEndTime() - done_cb->GPUStartTime();
      if (s > 0) time->ns.fetch_add(static_cast<uint64_t>(s * 1e9), std::memory_order_relaxed);
      time->buffers.fetch_add(1, std::memory_order_relaxed);
    });
    {
      GE_ZONE("metal.commit");
      cb->commit();
    }
    last = NS::RetainPtr(cb);
    bool ok = true;
    if (wait) {
      cb->waitUntilCompleted();
      ok = cb->status() == MTL::CommandBufferStatusCompleted;
    }
    pool->release();
    if (!ok) *why = "The Metal side path's commands failed on the GPU.";
    return ok;
  }
  template <class Record>
  bool run(metal::Image* im, Record&& record, std::string* why, bool wait = false) {
    return run({im}, std::forward<Record>(record), why, wait);
  }

  // A render pass over the image's texture, cleared to `rgba`.
  static MTL::RenderCommandEncoder* pass(MTL::CommandBuffer* cb, metal::Image& im,
                                         const float rgba[4]) {
    MTL::RenderPassDescriptor* rp = MTL::RenderPassDescriptor::renderPassDescriptor();
    MTL::RenderPassColorAttachmentDescriptor* c = rp->colorAttachments()->object(0);
    c->setTexture(im.texture.get());
    c->setLoadAction(MTL::LoadActionClear);
    c->setStoreAction(MTL::StoreActionStore);
    c->setClearColor(MTL::ClearColor(rgba[0], rgba[1], rgba[2], rgba[3]));
    return cb->renderCommandEncoder(rp);
  }
};

}  // namespace ge::gpu

#endif
