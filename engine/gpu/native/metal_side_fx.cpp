// MetalFX on the Metal side path (M105f, M105i; metal_side.hpp § METALFX, § FRAME GENERATION):
// the scalers made for a pair of sizes and formats, refused where the GPU or MetalFX will not take
// them, and one frame through a scaler over side images, after the packed depth is written into
// the depth texture a temporal scaler reads; the frame interpolator, which makes the frame between
// two drawn ones the same way. Apple builds with metal-cpp only (metal_side.cpp holds the stubs).
//
// ge:summary MetalFX scalers and frame interpolator over the Metal side path's shared images
// ge:keywords gpu native-side-path metal metalfx upscale temporal-scaler spatial-scaler
// ge:keywords make_scaler unpack-depth jitter motion-vectors metal_side frame-generation
// ge:keywords frame-interpolator make_interpolator interpolate
// ge:skill gpu
// ge:test tests/gpu_metal_side_test.cpp
#if defined(GE_GPU_NATIVE_METAL)

#include <algorithm>
#include <string>

#include "gpu/native/metal_side_impl.hpp"

namespace ge::gpu {

namespace {

using metal::Image;
using metal::Scaler;

// A full-screen triangle whose fragments write the depth packed four bytes to a pixel (low byte
// in red), as a Dawn pass wrote it into an RGBA8 image: each byte read back exactly from its
// unorm value.
constexpr const char* kUnpackDepthMsl = R"(
#include <metal_stdlib>
using namespace metal;
struct UnpackVertex { float4 position [[position]]; };
vertex UnpackVertex unpack_vertex(uint id [[vertex_id]]) {
  const float2 corner = float2(float((id << 1) & 2), float(id & 2));
  UnpackVertex v;
  v.position = float4(corner * 2.0 - 1.0, 0.0, 1.0);
  return v;
}
struct UnpackDepth { float depth [[depth(any)]]; };
fragment UnpackDepth unpack_fragment(UnpackVertex in [[stage_in]],
                                     texture2d<float, access::read> packed [[texture(0)]]) {
  const uint4 b = uint4(round(packed.read(uint2(in.position.xy)) * 255.0));
  UnpackDepth out;
  out.depth = as_type<float>(b.x | (b.y << 8) | (b.z << 16) | (b.w << 24));
  return out;
}
)";

std::string reason(NS::Error* error) {
  return error != nullptr ? error->localizedDescription()->utf8String() : "no reason given";
}

// The unpacking pipeline and its depth state (always pass, write), made at the first temporal
// scaler.
bool make_unpack(MetalSide::Impl& m, std::string* why) {
  NS::Error* error = nullptr;
  NS::SharedPtr<MTL::Library> lib = NS::TransferPtr(m.device->newLibrary(
      NS::String::string(kUnpackDepthMsl, NS::UTF8StringEncoding), nullptr, &error));
  if (!lib) {
    *why = "The Metal compiler refused the depth unpacking pass: " + reason(error);
    return false;
  }
  NS::SharedPtr<MTL::Function> vs = NS::TransferPtr(
      lib->newFunction(NS::String::string("unpack_vertex", NS::UTF8StringEncoding)));
  NS::SharedPtr<MTL::Function> fs = NS::TransferPtr(
      lib->newFunction(NS::String::string("unpack_fragment", NS::UTF8StringEncoding)));
  NS::SharedPtr<MTL::RenderPipelineDescriptor> desc =
      NS::TransferPtr(MTL::RenderPipelineDescriptor::alloc()->init());
  desc->setVertexFunction(vs.get());
  desc->setFragmentFunction(fs.get());
  desc->setDepthAttachmentPixelFormat(MTL::PixelFormatDepth32Float);
  m.unpack_depth = NS::TransferPtr(m.device->newRenderPipelineState(desc.get(), &error));
  if (!m.unpack_depth) {
    *why = "Metal refused the depth unpacking pass: " + reason(error);
    return false;
  }
  NS::SharedPtr<MTL::DepthStencilDescriptor> dd =
      NS::TransferPtr(MTL::DepthStencilDescriptor::alloc()->init());
  dd->setDepthCompareFunction(MTL::CompareFunctionAlways);
  dd->setDepthWriteEnabled(true);
  m.unpack_state = NS::TransferPtr(m.device->newDepthStencilState(dd.get()));
  if (!m.unpack_state) {
    *why = "Metal refused the depth unpacking pass's depth state.";
    return false;
  }
  return true;
}

// Write the packed depth image into the depth texture MetalFX reads.
void encode_unpack(MetalSide::Impl& m, MTL::CommandBuffer* cb, MTL::Texture* depth,
                   MTL::Texture* packed) {
  MTL::RenderPassDescriptor* rp = MTL::RenderPassDescriptor::renderPassDescriptor();
  MTL::RenderPassDepthAttachmentDescriptor* da = rp->depthAttachment();
  da->setTexture(depth);
  da->setLoadAction(MTL::LoadActionDontCare);
  da->setStoreAction(MTL::StoreActionStore);
  MTL::RenderCommandEncoder* enc = cb->renderCommandEncoder(rp);
  enc->setRenderPipelineState(m.unpack_depth.get());
  enc->setDepthStencilState(m.unpack_state.get());
  enc->setFragmentTexture(packed, 0);
  enc->drawPrimitives(MTL::PrimitiveTypeTriangle, NS::UInteger{0}, NS::UInteger{3});
  enc->endEncoding();
}

// A private Depth32Float texture MetalFX reads, written by the unpacking pass.
NS::SharedPtr<MTL::Texture> make_depth(MTL::Device* device, uint32_t width, uint32_t height,
                                       MTL::TextureUsage usage) {
  MTL::TextureDescriptor* td = MTL::TextureDescriptor::texture2DDescriptor(
      MTL::PixelFormatDepth32Float, width, height, false);
  td->setUsage(MTL::TextureUsageRenderTarget | usage);
  td->setStorageMode(MTL::StorageModePrivate);
  return NS::TransferPtr(device->newTexture(td));
}

}  // namespace

std::string metal::frame_gen_on(MTL::Device* device, std::string* why) {
  // The class is looked up at run time: before macOS 26 it is missing.
  if (_MTLFX_PRIVATE_CLS(MTLFXFrameInterpolatorDescriptor) == nullptr) {
    *why = kFrameGenTooOld;
    return {};
  }
  if (MTLFX::FrameInterpolatorDescriptor::supportsDevice(device)) return "metalfx";
  // The device check can answer no where a trial interpolator is made: the trial decides.
  NS::AutoreleasePool* pool = NS::AutoreleasePool::alloc()->init();
  NS::SharedPtr<MTLFX::FrameInterpolatorDescriptor> desc =
      NS::TransferPtr(MTLFX::FrameInterpolatorDescriptor::alloc()->init());
  desc->setColorTextureFormat(MTL::PixelFormatRGBA8Unorm);
  desc->setOutputTextureFormat(MTL::PixelFormatRGBA8Unorm);
  desc->setDepthTextureFormat(MTL::PixelFormatDepth32Float);
  desc->setMotionTextureFormat(MTL::PixelFormatRG16Float);
  desc->setInputWidth(64);
  desc->setInputHeight(64);
  desc->setOutputWidth(64);
  desc->setOutputHeight(64);
  const NS::SharedPtr<MTLFX::FrameInterpolator> trial =
      NS::TransferPtr(desc->newFrameInterpolator(device));
  pool->release();
  if (trial) return "metalfx";
  *why = kFrameGenRefused;
  return {};
}

std::string metal::metalfx_on(MTL::Device* device) {
  if (MTLFX::TemporalScalerDescriptor::supportsDevice(device)) return "metalfx";
  if (MTLFX::SpatialScalerDescriptor::supportsDevice(device)) return "metalfx-spatial";
  return {};
}

MetalSide::ScalerId MetalSide::make_scaler(const ScalerDesc& d, std::string* why) {
  Impl& m = *impl_;
  if (d.colour == Format::rg16f || d.output == Format::rg16f || d.in_width == 0 ||
      d.in_height == 0 || d.out_width < d.in_width || d.out_height < d.in_height) {
    *why = "A MetalFX scaler takes RGBA colour and an output at least as large as its input.";
    return 0;
  }
  const bool have = d.temporal ? m.caps.upscaler == "metalfx" : !m.caps.upscaler.empty();
  if (!have) {
    *why = d.temporal ? "This GPU has no MetalFX temporal scaler." : "This GPU has no MetalFX.";
    return 0;
  }
  NS::AutoreleasePool* pool = NS::AutoreleasePool::alloc()->init();
  Scaler s;
  s.desc = d;
  if (d.temporal) {
    const float scale =
        std::max(static_cast<float>(d.out_width) / static_cast<float>(d.in_width),
                 static_cast<float>(d.out_height) / static_cast<float>(d.in_height));
    const float most =
        MTLFX::TemporalScalerDescriptor::supportedInputContentMaxScale(m.device.get());
    if (scale > most + 1e-3f) {
      *why = "MetalFX scales at most " + std::to_string(most) + " times on this GPU; the render " +
             "size is too small for the output.";
      pool->release();
      return 0;
    }
    NS::SharedPtr<MTLFX::TemporalScalerDescriptor> desc =
        NS::TransferPtr(MTLFX::TemporalScalerDescriptor::alloc()->init());
    desc->setColorTextureFormat(metal::pixel_format(d.colour));
    desc->setDepthTextureFormat(MTL::PixelFormatDepth32Float);
    desc->setMotionTextureFormat(MTL::PixelFormatRG16Float);
    desc->setOutputTextureFormat(metal::pixel_format(d.output));
    desc->setInputWidth(d.in_width);
    desc->setInputHeight(d.in_height);
    desc->setOutputWidth(d.out_width);
    desc->setOutputHeight(d.out_height);
    // Linear light varies over the frame by orders of magnitude: MetalFX finds the exposure.
    desc->setAutoExposureEnabled(d.colour == Format::rgba16f);
    s.temporal = NS::TransferPtr(desc->newTemporalScaler(m.device.get()));
    if (s.temporal) {
      s.temporal->setDepthReversed(d.depth_reversed);
      s.depth =
          make_depth(m.device.get(), d.in_width, d.in_height, s.temporal->depthTextureUsage());
    }
  } else {
    NS::SharedPtr<MTLFX::SpatialScalerDescriptor> desc =
        NS::TransferPtr(MTLFX::SpatialScalerDescriptor::alloc()->init());
    desc->setColorTextureFormat(metal::pixel_format(d.colour));
    desc->setOutputTextureFormat(metal::pixel_format(d.output));
    desc->setInputWidth(d.in_width);
    desc->setInputHeight(d.in_height);
    desc->setOutputWidth(d.out_width);
    desc->setOutputHeight(d.out_height);
    desc->setColorProcessingMode(d.colour == Format::rgba16f
                                     ? MTLFX::SpatialScalerColorProcessingModeHDR
                                     : MTLFX::SpatialScalerColorProcessingModePerceptual);
    s.spatial = NS::TransferPtr(desc->newSpatialScaler(m.device.get()));
  }
  pool->release();
  if ((d.temporal && (!s.temporal || !s.depth)) || (!d.temporal && !s.spatial)) {
    *why = "MetalFX refused a scaler for these sizes and formats.";
    return 0;
  }
  m.scalers.push_back(std::move(s));
  return static_cast<ScalerId>(m.scalers.size());
}

bool MetalSide::upscale(ScalerId which, const UpscaleFrame& f, std::string* why) {
  Impl& m = *impl_;
  if (which == 0 || which > m.scalers.size()) {
    *why = "That scaler is not the side path's.";
    return false;
  }
  Scaler& s = m.scalers[which - 1];
  const ScalerDesc& d = s.desc;
  Image* colour = m.get(f.colour);
  Image* output = m.get(f.output);
  Image* depth = d.temporal ? m.get(f.depth) : nullptr;
  Image* motion = d.temporal ? m.get(f.motion) : nullptr;
  const auto ours = [](const Image* im, uint32_t w, uint32_t h, Format format) {
    return im != nullptr && !im->handed_over && im->width == w && im->height == h &&
           im->format == format;
  };
  if (!ours(colour, d.in_width, d.in_height, d.colour) ||
      !ours(output, d.out_width, d.out_height, d.output) ||
      (d.temporal && (!ours(depth, d.in_width, d.in_height, Format::rgba8) ||
                      !ours(motion, d.in_width, d.in_height, Format::rg16f)))) {
    *why = "The scaler's images are not the side path's, or not its sizes and formats.";
    return false;
  }
  if (d.temporal && (!m.unpack_depth || !m.unpack_state) && !make_unpack(m, why)) return false;
  return m.run(
      {colour, output, depth, motion},
      [&](MTL::CommandBuffer* cb) {
        if (!d.temporal) {
          s.spatial->setColorTexture(colour->texture.get());
          s.spatial->setOutputTexture(output->texture.get());
          s.spatial->setInputContentWidth(d.in_width);
          s.spatial->setInputContentHeight(d.in_height);
          s.spatial->encodeToCommandBuffer(cb);
          return;
        }
        encode_unpack(m, cb, s.depth.get(), depth->texture.get());
        MTLFX::TemporalScaler* t = s.temporal.get();
        t->setColorTexture(colour->texture.get());
        t->setDepthTexture(s.depth.get());
        t->setMotionTexture(motion->texture.get());
        t->setOutputTexture(output->texture.get());
        t->setInputContentWidth(d.in_width);
        t->setInputContentHeight(d.in_height);
        t->setJitterOffsetX(f.jitter_x);
        t->setJitterOffsetY(f.jitter_y);
        t->setMotionVectorScaleX(f.motion_scale_x);
        t->setMotionVectorScaleY(f.motion_scale_y);
        t->setReset(f.reset);
        t->encodeToCommandBuffer(cb);
      },
      why);
}

MetalSide::InterpolatorId MetalSide::make_interpolator(const InterpolatorDesc& d,
                                                       std::string* why) {
  Impl& m = *impl_;
  if (d.colour == Format::rg16f || d.output == Format::rg16f || d.width == 0 || d.height == 0) {
    *why = "A MetalFX frame interpolator takes RGBA frames of a size.";
    return 0;
  }
  if (m.caps.frame_gen != "metalfx") {
    *why = m.caps.frame_gen_why.empty() ? kFrameGenTooOld : m.caps.frame_gen_why;
    return 0;
  }
  NS::AutoreleasePool* pool = NS::AutoreleasePool::alloc()->init();
  metal::Interpolator in;
  in.desc = d;
  NS::SharedPtr<MTLFX::FrameInterpolatorDescriptor> desc =
      NS::TransferPtr(MTLFX::FrameInterpolatorDescriptor::alloc()->init());
  desc->setColorTextureFormat(metal::pixel_format(d.colour));
  desc->setOutputTextureFormat(metal::pixel_format(d.output));
  desc->setDepthTextureFormat(MTL::PixelFormatDepth32Float);
  desc->setMotionTextureFormat(MTL::PixelFormatRG16Float);
  desc->setInputWidth(d.width);
  desc->setInputHeight(d.height);
  desc->setOutputWidth(d.width);
  desc->setOutputHeight(d.height);
  in.fi = NS::TransferPtr(desc->newFrameInterpolator(m.device.get()));
  if (in.fi) {
    in.fi->setDepthReversed(d.depth_reversed);
    in.depth = make_depth(m.device.get(), d.width, d.height, in.fi->depthTextureUsage());
  }
  pool->release();
  if (!in.fi || !in.depth) {
    *why = "MetalFX refused a frame interpolator for this size and these formats.";
    return 0;
  }
  m.interpolators.push_back(std::move(in));
  return static_cast<InterpolatorId>(m.interpolators.size());
}

bool MetalSide::interpolate(InterpolatorId which, const InterpolateFrame& f, std::string* why) {
  Impl& m = *impl_;
  if (which == 0 || which > m.interpolators.size()) {
    *why = "That frame interpolator is not the side path's.";
    return false;
  }
  metal::Interpolator& in = m.interpolators[which - 1];
  const InterpolatorDesc& d = in.desc;
  Image* previous = m.get(f.previous);
  Image* colour = m.get(f.colour);
  Image* depth = m.get(f.depth);
  Image* motion = m.get(f.motion);
  Image* output = m.get(f.output);
  const auto ours = [&](const Image* im, Format format) {
    return im != nullptr && !im->handed_over && im->width == d.width && im->height == d.height &&
           im->format == format;
  };
  if (!ours(previous, d.colour) || !ours(colour, d.colour) || !ours(depth, Format::rgba8) ||
      !ours(motion, Format::rg16f) || !ours(output, d.output) || output == colour ||
      output == previous) {
    *why = "The interpolator's images are not the side path's, or not its size and formats.";
    return false;
  }
  if ((!m.unpack_depth || !m.unpack_state) && !make_unpack(m, why)) return false;
  return m.run(
      {previous, colour, depth, motion, output},
      [&](MTL::CommandBuffer* cb) {
        encode_unpack(m, cb, in.depth.get(), depth->texture.get());
        MTLFX::FrameInterpolator* fi = in.fi.get();
        fi->setPrevColorTexture(previous->texture.get());
        fi->setColorTexture(colour->texture.get());
        fi->setDepthTexture(in.depth.get());
        fi->setMotionTexture(motion->texture.get());
        fi->setOutputTexture(output->texture.get());
        fi->setMotionVectorScaleX(f.motion_scale_x);
        fi->setMotionVectorScaleY(f.motion_scale_y);
        fi->setJitterOffsetX(f.jitter_x);
        fi->setJitterOffsetY(f.jitter_y);
        fi->setDeltaTime(f.delta_time);
        fi->setNearPlane(f.near_plane);
        fi->setFarPlane(f.far_plane);
        fi->setFieldOfView(f.fov_y_degrees);
        fi->setAspectRatio(f.aspect);
        fi->setShouldResetHistory(f.reset);
        fi->encodeToCommandBuffer(cb);
      },
      why);
}

}  // namespace ge::gpu

#endif
