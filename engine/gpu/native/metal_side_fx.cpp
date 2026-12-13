// MetalFX's scalers on the Metal side path (M105f; metal_side.hpp § METALFX): the scalers made for
// a pair of sizes and formats, refused where the GPU or MetalFX will not take them, and one frame
// through a scaler over side images, after the packed depth is written into the depth texture a
// temporal scaler reads. Apple builds with metal-cpp only (metal_side.cpp holds the stubs).
//
// ge:summary MetalFX spatial and temporal scalers over the Metal side path's shared images
// ge:keywords gpu native-side-path metal metalfx upscale temporal-scaler spatial-scaler
// ge:keywords make_scaler unpack-depth jitter motion-vectors metal_side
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

}  // namespace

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
      MTL::TextureDescriptor* td = MTL::TextureDescriptor::texture2DDescriptor(
          MTL::PixelFormatDepth32Float, d.in_width, d.in_height, false);
      td->setUsage(MTL::TextureUsageRenderTarget | s.temporal->depthTextureUsage());
      td->setStorageMode(MTL::StorageModePrivate);
      s.depth = NS::TransferPtr(m.device->newTexture(td));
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
        MTL::RenderPassDescriptor* rp = MTL::RenderPassDescriptor::renderPassDescriptor();
        MTL::RenderPassDepthAttachmentDescriptor* da = rp->depthAttachment();
        da->setTexture(s.depth.get());
        da->setLoadAction(MTL::LoadActionDontCare);
        da->setStoreAction(MTL::StoreActionStore);
        MTL::RenderCommandEncoder* enc = cb->renderCommandEncoder(rp);
        enc->setRenderPipelineState(m.unpack_depth.get());
        enc->setDepthStencilState(m.unpack_state.get());
        enc->setFragmentTexture(depth->texture.get(), 0);
        enc->drawPrimitives(MTL::PrimitiveTypeTriangle, NS::UInteger{0}, NS::UInteger{3});
        enc->endEncoding();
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

}  // namespace ge::gpu

#endif
