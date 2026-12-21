// The native side path's Metal device (metal_side.hpp): the device, IOSurface images, the clear,
// the mesh pipeline and its draw, the read-back, and the exchange with Dawn through IOSurface
// shared texture memory and shared-event fences. Apple builds with metal-cpp only; elsewhere every
// call answers that this build has no Metal.
//
// ge:summary Native Metal device beside Dawn: IOSurface images, mesh draws, the fenced exchange
// ge:keywords gpu native-side-path metal metal-cpp iosurface shared-event mesh-shaders metal_side
// ge:skill gpu
// ge:test tests/gpu_metal_side_test.cpp
#include "gpu/native/metal_side.hpp"

#include <string>
#include <utility>
#include <vector>

#if defined(GE_GPU_NATIVE_METAL)
// metal-cpp's implementation (Foundation, Metal and MetalFX) is compiled here, once for the whole
// program; metal_side_fx.cpp includes the same headers without it.
#define NS_PRIVATE_IMPLEMENTATION
#define MTL_PRIVATE_IMPLEMENTATION
#define MTLFX_PRIVATE_IMPLEMENTATION
#include <CoreFoundation/CoreFoundation.h>

#include "gpu/native/metal_side_impl.hpp"
#endif

namespace ge::gpu {

#if defined(GE_GPU_NATIVE_METAL)

namespace {

using metal::Image;

// The IOSurface pixel format of each side format ('RGBA', 'RGhA', '2C0h'): the ones Dawn imports
// as RGBA8Unorm, RGBA16Float and RG16Float.
uint32_t surface_format(MetalSide::Format f) {
  switch (f) {
    case MetalSide::Format::rgba16f:
      return 0x52476841;
    case MetalSide::Format::rg16f:
      return 0x32433068;
    case MetalSide::Format::rgba8:
      break;
  }
  return 0x52474241;
}

// A dictionary entry of a 32-bit number, for the IOSurface's properties.
void put(CFMutableDictionaryRef dict, CFStringRef key, int32_t value) {
  CFNumberRef n = CFNumberCreate(kCFAllocatorDefault, kCFNumberSInt32Type, &value);
  CFDictionarySetValue(dict, key, n);
  CFRelease(n);
}

IOSurfaceRef make_surface(uint32_t width, uint32_t height, MetalSide::Format format) {
  CFMutableDictionaryRef props = CFDictionaryCreateMutable(
      kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
  put(props, kIOSurfaceWidth, static_cast<int32_t>(width));
  put(props, kIOSurfaceHeight, static_cast<int32_t>(height));
  put(props, kIOSurfaceBytesPerElement, static_cast<int32_t>(metal::bytes_per_pixel(format)));
  put(props, kIOSurfacePixelFormat, static_cast<int32_t>(surface_format(format)));
  IOSurfaceRef surface = IOSurfaceCreate(props);
  CFRelease(props);
  return surface;
}

}  // namespace

MTL::PixelFormat metal::pixel_format(MetalSide::Format f) {
  switch (f) {
    case MetalSide::Format::rgba16f:
      return MTL::PixelFormatRGBA16Float;
    case MetalSide::Format::rg16f:
      return MTL::PixelFormatRG16Float;
    case MetalSide::Format::rgba8:
      break;
  }
  return MTL::PixelFormatRGBA8Unorm;
}

uint32_t metal::bytes_per_pixel(MetalSide::Format f) {
  return f == MetalSide::Format::rgba16f ? 8 : 4;
}

NativeCaps probe_metal() {
  NativeCaps caps;
  NS::AutoreleasePool* pool = NS::AutoreleasePool::alloc()->init();
  MTL::Device* device = MTL::CreateSystemDefaultDevice();
  if (device == nullptr) {
    caps.why = "This machine has no Metal GPU.";
    pool->release();
    return caps;
  }
  caps.probed = true;
  caps.api = "metal";
  caps.device = device->name()->utf8String();
  // Mesh shaders: Metal 3 (Apple7 and later, Mac2).
  caps.mesh_shaders = device->supportsFamily(MTL::GPUFamilyMetal3);
  // Variable rate shading: Metal's rasterization rate map is a rate over the screen (an image).
  caps.vrs_image = device->supportsRasterizationRateMap(1);
  // A second command queue runs beside the first on every Metal GPU.
  caps.async_compute = true;
  caps.share_memory = true;      // IOSurface
  caps.share_semaphores = true;  // MTLSharedEvent
  caps.upscaler = metal::metalfx_on(device);
  caps.frame_gen = metal::frame_gen_on(device, &caps.frame_gen_why);
  device->release();
  pool->release();
  return caps;
}

MetalSide::MetalSide(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
MetalSide::~MetalSide() = default;

const NativeCaps& MetalSide::caps() const { return impl_->caps; }

// The device Dawn chose is the system's default on every Mac with one GPU; on a Mac with two,
// both Dawn (high performance) and the default take the discrete one.
std::unique_ptr<MetalSide> MetalSide::open(const Device& dawn, std::string* why) {
  if (dawn.report.backend != "metal") {
    *why = "The game's renderer does not draw with Metal here.";
    return nullptr;
  }
  auto impl = std::make_unique<Impl>();
  impl->caps = probe_metal();
  if (!impl->caps.probed) {
    *why = impl->caps.why;
    return nullptr;
  }
  impl->device = NS::TransferPtr(MTL::CreateSystemDefaultDevice());
  impl->queue = NS::TransferPtr(impl->device->newCommandQueue());
  impl->done = NS::TransferPtr(impl->device->newSharedEvent());
  if (!impl->queue || !impl->done) {
    *why = "The Metal side path could not make its queue.";
    return nullptr;
  }
  return std::unique_ptr<MetalSide>(new MetalSide(std::move(impl)));
}

bool MetalSide::can_share(const Device& dawn) const {
  return dawn.features.has(Feature::shared_texture) && dawn.features.has(Feature::shared_fence);
}

MetalSide::ImageId MetalSide::make_image(uint32_t width, uint32_t height, std::string* why,
                                         Format format) {
  Impl& m = *impl_;
  Image im;
  im.width = width;
  im.height = height;
  im.format = format;
  im.surface = make_surface(width, height, format);
  if (im.surface == nullptr) {
    *why = "The Metal side path could not make a shared surface.";
    return 0;
  }
  MTL::TextureDescriptor* td = MTL::TextureDescriptor::texture2DDescriptor(
      metal::pixel_format(format), width, height, false);
  // Written by a pass, a scaler's output (shader write) or read by one.
  td->setUsage(MTL::TextureUsageRenderTarget | MTL::TextureUsageShaderRead |
               MTL::TextureUsageShaderWrite);
  td->setStorageMode(metal::kSurfaceStorage);
  im.texture = NS::TransferPtr(m.device->newTexture(td, im.surface, 0));
  if (!im.texture) {
    CFRelease(im.surface);
    *why = "The Metal side path could not make a texture over its surface.";
    return 0;
  }
  m.images.push_back(std::move(im));
  return static_cast<ImageId>(m.images.size());
}

bool MetalSide::clear(ImageId which, const float rgba[4], std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(which);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to draw.";
    return false;
  }
  return m.run(im, [&](MTL::CommandBuffer* cb) { Impl::pass(cb, *im, rgba)->endEncoding(); }, why);
}

MetalSide::PipelineId MetalSide::mesh_pipeline(std::string_view msl, std::string* why) {
  Impl& m = *impl_;
  if (!m.caps.mesh_shaders) {
    *why = "This GPU has no mesh shaders.";
    return 0;
  }
  NS::AutoreleasePool* pool = NS::AutoreleasePool::alloc()->init();
  const std::string text(msl);
  NS::Error* error = nullptr;
  NS::SharedPtr<MTL::Library> lib = NS::TransferPtr(m.device->newLibrary(
      NS::String::string(text.c_str(), NS::UTF8StringEncoding), nullptr, &error));
  PipelineId made = 0;
  if (!lib) {
    *why = std::string("The Metal compiler refused the mesh shader: ") +
           (error != nullptr ? error->localizedDescription()->utf8String() : "no reason given");
  } else {
    NS::SharedPtr<MTL::Function> mesh =
        NS::TransferPtr(lib->newFunction(NS::String::string("side_mesh", NS::UTF8StringEncoding)));
    NS::SharedPtr<MTL::Function> frag = NS::TransferPtr(
        lib->newFunction(NS::String::string("side_fragment", NS::UTF8StringEncoding)));
    if (!mesh || !frag) {
      *why = "The mesh shader has no side_mesh or side_fragment function.";
    } else {
      NS::SharedPtr<MTL::MeshRenderPipelineDescriptor> desc =
          NS::TransferPtr(MTL::MeshRenderPipelineDescriptor::alloc()->init());
      desc->setMeshFunction(mesh.get());
      desc->setFragmentFunction(frag.get());
      desc->colorAttachments()->object(0)->setPixelFormat(MTL::PixelFormatRGBA8Unorm);
      NS::SharedPtr<MTL::RenderPipelineState> state = NS::TransferPtr(
          m.device->newRenderPipelineState(desc.get(), MTL::PipelineOptionNone, nullptr, &error));
      if (!state) {
        *why = std::string("Metal refused the mesh pipeline: ") +
               (error != nullptr ? error->localizedDescription()->utf8String() : "no reason given");
      } else {
        m.pipelines.push_back(std::move(state));
        made = static_cast<PipelineId>(m.pipelines.size());
      }
    }
  }
  pool->release();
  return made;
}

bool MetalSide::draw_mesh(ImageId which, PipelineId pipeline, uint32_t groups,
                          const float clear_rgba[4], std::string* why, RateMapId rate) {
  Impl& m = *impl_;
  Image* im = m.get(which);
  if (im == nullptr || im->handed_over || im->format != Format::rgba8 || pipeline == 0 ||
      pipeline > m.pipelines.size()) {
    *why = "That image or pipeline is not the side path's to draw with.";
    return false;
  }
  MTL::RenderPipelineState* state = m.pipelines[pipeline - 1].get();
  if (rate != 0) {
    metal::RateMap* map = rate <= m.rate_maps.size() ? &m.rate_maps[rate - 1] : nullptr;
    if (map == nullptr || map->width != im->width || map->height != im->height) {
      *why = "That rate map is not the side path's, or not made for this image's size.";
      return false;
    }
    return m.draw_mesh_rated(*im, state, groups, clear_rgba, *map, why);
  }
  return m.run(
      im,
      [&](MTL::CommandBuffer* cb) {
        MTL::RenderCommandEncoder* enc = Impl::pass(cb, *im, clear_rgba);
        enc->setRenderPipelineState(state);
        enc->drawMeshThreadgroups(MTL::Size(groups, 1, 1), MTL::Size(1, 1, 1),
                                  MTL::Size(kMeshThreads, 1, 1));
        enc->endEncoding();
      },
      why);
}

bool MetalSide::read_back(ImageId which, std::vector<uint8_t>* rgba, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(which);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to read.";
    return false;
  }
  const NS::UInteger row = NS::UInteger{im->width} * metal::bytes_per_pixel(im->format);
  const NS::UInteger size = row * im->height;
  NS::SharedPtr<MTL::Buffer> buffer =
      NS::TransferPtr(m.device->newBuffer(size, MTL::ResourceStorageModeShared));
  if (!buffer) {
    *why = "The Metal side path could not make a read-back buffer.";
    return false;
  }
  const bool ok = m.run(
      im,
      [&](MTL::CommandBuffer* cb) {
        MTL::BlitCommandEncoder* blit = cb->blitCommandEncoder();
        blit->copyFromTexture(im->texture.get(), 0, 0, MTL::Origin(0, 0, 0),
                              MTL::Size(im->width, im->height, 1), buffer.get(), 0, row, size);
        blit->endEncoding();
      },
      why, /*wait=*/true);
  if (!ok) return false;
  const auto* p = static_cast<const uint8_t*>(buffer->contents());
  rgba->assign(p, p + size);
  return true;
}

wgpu::Texture MetalSide::share(ImageId which, Device& dawn, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(which);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to share.";
    return {};
  }
  if (!can_share(dawn)) {
    *why = "The game's renderer cannot import surfaces from the side path on this GPU.";
    return {};
  }
  const uint32_t errors = dawn.errors.load();
  if (m.fence_device != dawn.device.Get()) {  // `done` imported once per Dawn device
    wgpu::SharedFenceMTLSharedEventDescriptor event{};
    event.sharedEvent = m.done.get();
    wgpu::SharedFenceDescriptor fd{};
    fd.nextInChain = &event;
    fd.label = "ge.native.fence";
    m.done_fence = dawn.device.ImportSharedFence(&fd);
    m.fence_device = dawn.device.Get();
  }
  if (!im->shared) {  // the first share: Dawn imports the surface
    wgpu::SharedTextureMemoryIOSurfaceDescriptor io{};
    io.ioSurface = im->surface;
    wgpu::SharedTextureMemoryDescriptor desc{};
    desc.nextInChain = &io;
    desc.label = "ge.native.shared";
    im->shared = dawn.device.ImportSharedTextureMemory(&desc);
    im->dawn_texture = im->shared ? im->shared.CreateTexture() : wgpu::Texture{};
  }
  wgpu::SharedTextureMemoryBeginAccessDescriptor begin{};
  begin.initialized = true;
  const uint64_t signalled = m.done_value;
  if (m.done_fence) {
    begin.fenceCount = 1;
    begin.fences = &m.done_fence;
    begin.signaledValueCount = 1;
    begin.signaledValues = &signalled;
  }
  GE_ZONE("metal.begin_access");
  if (!m.done_fence || !im->dawn_texture ||
      im->shared.BeginAccess(im->dawn_texture, &begin) != wgpu::Status::Success ||
      dawn.errors.load() != errors) {
    *why = "The game's renderer refused the side path's image.";
    return {};
  }
  im->handed_over = true;
  return im->dawn_texture;
}

bool MetalSide::give_back(ImageId which, Device& dawn, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(which);
  if (im == nullptr || !im->handed_over) {
    *why = "That image is not Dawn's to give back.";
    return false;
  }
  wgpu::SharedTextureMemoryEndAccessState state{};
  {
    GE_ZONE("metal.end_access");
    if (im->shared.EndAccess(im->dawn_texture, &state) != wgpu::Status::Success) {
      *why = "The game's renderer would not end its use of the side path's image.";
      return false;
    }
  }
  bool ok = true;
  for (size_t i = 0; i < state.fenceCount; ++i) {
    wgpu::SharedFenceMTLSharedEventExportInfo event{};
    wgpu::SharedFenceExportInfo info{};
    info.nextInChain = &event;
    state.fences[i].ExportInfo(&info);
    if (info.type != wgpu::SharedFenceType::MTLSharedEvent || event.sharedEvent == nullptr) {
      ok = false;
      continue;
    }
    im->waits.emplace_back(NS::RetainPtr(static_cast<MTL::SharedEvent*>(event.sharedEvent)),
                           state.signaledValues[i]);
  }
  if (!ok) {
    // A fence the side path cannot wait on: keep off the image until Dawn's queue is idle.
    GE_ZONE("metal.give_back_idle");
    wait(dawn, dawn.queue.OnSubmittedWorkDone(wgpu::CallbackMode::WaitAnyOnly,
                                              [](wgpu::QueueWorkDoneStatus, wgpu::StringView) {}));
  }
  im->handed_over = false;
  return true;
}

void MetalSide::take_gpu_time(double* ms, uint32_t* buffers) {
  *ms = static_cast<double>(impl_->gpu_time->ns.exchange(0, std::memory_order_relaxed)) / 1e6;
  *buffers = impl_->gpu_time->buffers.exchange(0, std::memory_order_relaxed);
}

#else  // no Metal in this build

struct MetalSide::Impl {
  NativeCaps caps;
};

NativeCaps probe_metal() {
  NativeCaps caps;
  caps.why = "This build has no Metal side path.";
  return caps;
}

MetalSide::MetalSide(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
MetalSide::~MetalSide() = default;
const NativeCaps& MetalSide::caps() const { return impl_->caps; }
std::unique_ptr<MetalSide> MetalSide::open(const Device&, std::string* why) {
  *why = "This build has no Metal side path.";
  return nullptr;
}
bool MetalSide::can_share(const Device&) const { return false; }
MetalSide::ImageId MetalSide::make_image(uint32_t, uint32_t, std::string* why, Format) {
  *why = "This build has no Metal side path.";
  return 0;
}
MetalSide::ScalerId MetalSide::make_scaler(const ScalerDesc&, std::string* why) {
  *why = "This build has no Metal side path.";
  return 0;
}
bool MetalSide::upscale(ScalerId, const UpscaleFrame&, std::string* why) {
  *why = "This build has no Metal side path.";
  return false;
}
MetalSide::InterpolatorId MetalSide::make_interpolator(const InterpolatorDesc&, std::string* why) {
  *why = "This build has no Metal side path.";
  return 0;
}
bool MetalSide::interpolate(InterpolatorId, const InterpolateFrame&, std::string* why) {
  *why = "This build has no Metal side path.";
  return false;
}
bool MetalSide::clear(ImageId, const float*, std::string*) { return false; }
MetalSide::PipelineId MetalSide::mesh_pipeline(std::string_view, std::string*) { return 0; }
bool MetalSide::draw_mesh(ImageId, PipelineId, uint32_t, const float*, std::string*, RateMapId) {
  return false;
}
MetalSide::RateMapId MetalSide::make_rate_map(const RateMapDesc&, std::string* why) {
  *why = "This build has no Metal side path.";
  return 0;
}
void MetalSide::rate_map_size(RateMapId, uint32_t* width, uint32_t* height) const {
  *width = 0;
  *height = 0;
}
bool MetalSide::read_back(ImageId, std::vector<uint8_t>*, std::string*) { return false; }
wgpu::Texture MetalSide::share(ImageId, Device&, std::string*) { return {}; }
bool MetalSide::give_back(ImageId, Device&, std::string*) { return false; }
void MetalSide::take_gpu_time(double* ms, uint32_t* buffers) {
  *ms = 0;
  *buffers = 0;
}

#endif

}  // namespace ge::gpu
