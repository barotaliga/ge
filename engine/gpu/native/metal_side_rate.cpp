// Rasterization rate maps on the Metal side path (M105l; metal_side.hpp § RASTERIZATION RATE
// MAPS): a map from the quality of each band of columns and rows, the physical image its passes
// render into, a mesh draw at its rates, and the resolve that spreads the physical image over the
// screen through the map's own coordinate mapping. Apple builds with metal-cpp only
// (metal_side.cpp holds the stubs).
//
// ge:summary Metal rasterization rate maps on the side path: the map, a rated draw, the resolve
// ge:keywords gpu native-side-path metal variable-rate-shading vrs rasterization-rate-map
// ge:keywords make_rate_map rate_map_size draw_mesh resolve metal_side
// ge:skill gpu
// ge:test tests/gpu_metal_side_test.cpp
#if defined(GE_GPU_NATIVE_METAL)

#include <algorithm>
#include <string>
#include <vector>

#include "gpu/native/metal_side_impl.hpp"

namespace ge::gpu {

namespace {

using metal::Image;
using metal::RateMap;

// A full-screen triangle whose fragments read the physical image where the map put each screen
// pixel, filtered between the coarse texels.
constexpr const char* kResolveMsl = R"(
#include <metal_stdlib>
using namespace metal;
struct ResolveVertex { float4 position [[position]]; };
vertex ResolveVertex resolve_vertex(uint id [[vertex_id]]) {
  const float2 corner = float2(float((id << 1) & 2), float(id & 2));
  ResolveVertex v;
  v.position = float4(corner * 2.0 - 1.0, 0.0, 1.0);
  return v;
}
fragment float4 resolve_fragment(ResolveVertex in [[stage_in]],
                                 texture2d<float> physical [[texture(0)]],
                                 constant rasterization_rate_map_data& data [[buffer(0)]]) {
  rasterization_rate_map_decoder map(data);
  const float2 at = map.map_screen_to_physical_coordinates(in.position.xy);
  constexpr sampler smooth(coord::pixel, address::clamp_to_edge, filter::linear);
  return physical.sample(smooth, at);
}
)";

std::string reason(NS::Error* error) {
  return error != nullptr ? error->localizedDescription()->utf8String() : "no reason given";
}

bool make_resolve(MetalSide::Impl& m, std::string* why) {
  NS::Error* error = nullptr;
  NS::SharedPtr<MTL::Library> lib = NS::TransferPtr(m.device->newLibrary(
      NS::String::string(kResolveMsl, NS::UTF8StringEncoding), nullptr, &error));
  if (!lib) {
    *why = "The Metal compiler refused the rate map's resolve: " + reason(error);
    return false;
  }
  NS::SharedPtr<MTL::Function> vs = NS::TransferPtr(
      lib->newFunction(NS::String::string("resolve_vertex", NS::UTF8StringEncoding)));
  NS::SharedPtr<MTL::Function> fs = NS::TransferPtr(
      lib->newFunction(NS::String::string("resolve_fragment", NS::UTF8StringEncoding)));
  NS::SharedPtr<MTL::RenderPipelineDescriptor> desc =
      NS::TransferPtr(MTL::RenderPipelineDescriptor::alloc()->init());
  desc->setVertexFunction(vs.get());
  desc->setFragmentFunction(fs.get());
  desc->colorAttachments()->object(0)->setPixelFormat(MTL::PixelFormatRGBA8Unorm);
  m.resolve_rate = NS::TransferPtr(m.device->newRenderPipelineState(desc.get(), &error));
  if (!m.resolve_rate) {
    *why = "Metal refused the rate map's resolve: " + reason(error);
    return false;
  }
  return true;
}

// The qualities of one axis, clamped into 0..1; an empty list is one band at full quality.
std::vector<float> bands(const std::vector<float>& q) {
  std::vector<float> out = q.empty() ? std::vector<float>{1.0f} : q;
  for (float& v : out) v = std::clamp(v, 0.0f, 1.0f);
  return out;
}

}  // namespace

MetalSide::RateMapId MetalSide::make_rate_map(const RateMapDesc& d, std::string* why) {
  Impl& m = *impl_;
  if (!m.caps.vrs_image) {
    *why = "This GPU has no rasterization rate maps.";
    return 0;
  }
  if (d.width == 0 || d.height == 0) {
    *why = "A rate map needs a screen of at least one pixel.";
    return 0;
  }
  if (!m.resolve_rate && !make_resolve(m, why)) return 0;
  NS::AutoreleasePool* pool = NS::AutoreleasePool::alloc()->init();
  const std::vector<float> columns = bands(d.columns);
  const std::vector<float> rows = bands(d.rows);
  NS::SharedPtr<MTL::RasterizationRateLayerDescriptor> layer =
      NS::TransferPtr(MTL::RasterizationRateLayerDescriptor::alloc()->init(
          MTL::Size(columns.size(), rows.size(), 0), columns.data(), rows.data()));
  MTL::RasterizationRateMapDescriptor* desc =
      MTL::RasterizationRateMapDescriptor::rasterizationRateMapDescriptor(
          MTL::Size(d.width, d.height, 0), layer.get());
  RateMap r;
  r.width = d.width;
  r.height = d.height;
  r.map = NS::TransferPtr(m.device->newRasterizationRateMap(desc));
  if (r.map) {
    const MTL::SizeAndAlign size = r.map->parameterBufferSizeAndAlign();
    r.params = NS::TransferPtr(
        m.device->newBuffer(std::max<NS::UInteger>(size.size, 16), MTL::ResourceStorageModeShared));
    if (r.params) r.map->copyParameterDataToBuffer(r.params.get(), 0);
    const MTL::Size phys = r.map->physicalSize(0);
    MTL::TextureDescriptor* td = MTL::TextureDescriptor::texture2DDescriptor(
        MTL::PixelFormatRGBA8Unorm, std::max<NS::UInteger>(phys.width, 1),
        std::max<NS::UInteger>(phys.height, 1), false);
    td->setUsage(MTL::TextureUsageRenderTarget | MTL::TextureUsageShaderRead);
    td->setStorageMode(MTL::StorageModePrivate);
    r.physical = NS::TransferPtr(m.device->newTexture(td));
  }
  pool->release();
  if (!r.map || !r.params || !r.physical) {
    *why = "Metal refused a rasterization rate map of these bands.";
    return 0;
  }
  m.rate_maps.push_back(std::move(r));
  return static_cast<RateMapId>(m.rate_maps.size());
}

void MetalSide::rate_map_size(RateMapId which, uint32_t* width, uint32_t* height) const {
  const Impl& m = *impl_;
  *width = 0;
  *height = 0;
  if (which == 0 || which > m.rate_maps.size()) return;
  const RateMap& r = m.rate_maps[which - 1];
  *width = static_cast<uint32_t>(r.physical->width());
  *height = static_cast<uint32_t>(r.physical->height());
}

bool MetalSide::Impl::draw_mesh_rated(Image& im, MTL::RenderPipelineState* state, uint32_t groups,
                                      const float clear_rgba[4], RateMap& rate, std::string* why) {
  return run(
      &im,
      [&](MTL::CommandBuffer* cb) {
        // The draw, at the map's rates, into the physical image.
        MTL::RenderPassDescriptor* rp = MTL::RenderPassDescriptor::renderPassDescriptor();
        MTL::RenderPassColorAttachmentDescriptor* c = rp->colorAttachments()->object(0);
        c->setTexture(rate.physical.get());
        c->setLoadAction(MTL::LoadActionClear);
        c->setStoreAction(MTL::StoreActionStore);
        c->setClearColor(
            MTL::ClearColor(clear_rgba[0], clear_rgba[1], clear_rgba[2], clear_rgba[3]));
        rp->setRasterizationRateMap(rate.map.get());
        MTL::RenderCommandEncoder* enc = cb->renderCommandEncoder(rp);
        enc->setRenderPipelineState(state);
        enc->drawMeshThreadgroups(MTL::Size(groups, 1, 1), MTL::Size(1, 1, 1),
                                  MTL::Size(kMeshThreads, 1, 1));
        enc->endEncoding();
        // The resolve: every screen pixel from where the map put it.
        MTL::RenderCommandEncoder* res = pass(cb, im, clear_rgba);
        res->setRenderPipelineState(resolve_rate.get());
        res->setFragmentTexture(rate.physical.get(), 0);
        res->setFragmentBuffer(rate.params.get(), 0, 0);
        res->drawPrimitives(MTL::PrimitiveTypeTriangle, NS::UInteger{0}, NS::UInteger{3});
        res->endEncoding();
      },
      why);
}

}  // namespace ge::gpu

#endif
