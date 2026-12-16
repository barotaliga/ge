// The native side path's Direct3D 12 device (d3d12_side.hpp): the device on Dawn's adapter, its
// direct queue and shared fence, textures in a shared heap, the clear, the read-back, the
// exchange with Dawn through DXGI shared handles (the texture's and the fence's), and the
// vendors' upscalers opened on the device. Windows builds only; elsewhere every call answers that
// this build has no Direct3D 12.
//
// ge:summary Native Direct3D 12 device beside Dawn: shared textures, the clear, the fenced exchange
// ge:keywords gpu native-side-path d3d12 direct3d-12 dxgi-shared-handle shared-fence d3d12_side
// ge:keywords probe_d3d12 mesh-shader-tier variable-shading-rate-tier windows vendor-upscaler
// ge:skill gpu
// ge:test tests/gpu_d3d12_side_test.cpp
#include "gpu/native/d3d12_side.hpp"

#include <initializer_list>

#include <algorithm>
#include <climits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#if defined(GE_GPU_NATIVE_D3D12)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <d3d12.h>
#include <d3dcompiler.h>
#include <dxgi1_4.h>
#include <windows.h>
#include <wrl/client.h>

#include "gpu/native/vendor_upscaler.hpp"
#endif

namespace ge::gpu {

#if defined(GE_GPU_NATIVE_D3D12)

namespace {

using Microsoft::WRL::ComPtr;

// The two option blocks the probe reads, laid out as the D3D12 headers lay them out (some SDKs'
// headers lack them): shading rates (options 6) and mesh shaders (options 7).
constexpr int kFeatureOptions6 = 30;
constexpr int kFeatureOptions7 = 32;
struct Options6 {
  BOOL additional_shading_rates = FALSE;
  BOOL per_primitive_rate_with_viewport_index = FALSE;
  int shading_rate_tier = 0;  // 0 none, 1 per draw, 2 per primitive and from an image
  UINT rate_image_tile = 0;
  BOOL background_processing = FALSE;
};
struct Options7 {
  int mesh_shader_tier = 0;  // 0 none, 10 tier 1
  int sampler_feedback_tier = 0;
};

// The DXGI adapter Dawn draws on, matched by its PCI ids (0, 0: the first).
ComPtr<IDXGIAdapter1> find_adapter(uint32_t vendor_id, uint32_t device_id, std::string* name,
                                   uint32_t* vendor) {
  ComPtr<IDXGIFactory4> factory;
  if (FAILED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) return {};
  ComPtr<IDXGIAdapter1> adapter;
  for (UINT i = 0; factory->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
    DXGI_ADAPTER_DESC1 desc{};
    adapter->GetDesc1(&desc);
    if ((vendor_id == 0 && device_id == 0) ||
        (desc.VendorId == vendor_id && desc.DeviceId == device_id)) {
      *vendor = desc.VendorId;
      name->clear();
      for (const wchar_t* c = desc.Description; *c != 0; ++c)
        name->push_back(*c < 128 ? static_cast<char>(*c) : '?');
      return adapter;
    }
  }
  return {};
}

ComPtr<ID3D12Device> make_device(uint32_t vendor_id, uint32_t device_id, std::string* name,
                                 uint32_t* vendor, std::string* why) {
  ComPtr<IDXGIAdapter1> adapter = find_adapter(vendor_id, device_id, name, vendor);
  if (!adapter) {
    *why = "The GPU the game draws on was not found through DXGI.";
    return {};
  }
  ComPtr<ID3D12Device> device;
  if (FAILED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)))) {
    *why = "This GPU has no Direct3D 12.";
    return {};
  }
  return device;
}

// One option block as the device answers it; all zero (no tier) where the device does not know it.
template <class Block>
Block option(ID3D12Device* device, int which) {
  Block block{};
  if (FAILED(device->CheckFeatureSupport(static_cast<D3D12_FEATURE>(which), &block, sizeof block)))
    block = Block{};
  return block;
}

NativeCaps read_caps(ID3D12Device* device, const std::string& name, uint32_t vendor) {
  const int rate_tier = option<Options6>(device, kFeatureOptions6).shading_rate_tier;
  const int mesh_tier = option<Options7>(device, kFeatureOptions7).mesh_shader_tier;
  // Every Direct3D 12 device has compute queues of their own and shares textures and fences by
  // handle; the tiers say the rest.
  NativeCaps caps{.probed = true,
                  .api = "d3d12",
                  .why = {},
                  .device = name,
                  .mesh_shaders = mesh_tier >= 10,
                  .vrs_draw = rate_tier >= 1,
                  .vrs_primitive = rate_tier >= 2,
                  .vrs_image = rate_tier >= 2,
                  .async_compute = true,
                  .share_memory = true,
                  .share_semaphores = true,
                  .latency = {}};
  // The vendors' latency marks on D3D12 come through their own SDKs (NVIDIA's Reflex, AMD's
  // Anti-Lag 2), whose drivers take them on every GPU of that vendor Direct3D 12 runs on.
  if (vendor == 0x10DE) caps.latency = "reflex";
  if (vendor == 0x1002) caps.latency = "anti-lag";
  return caps;
}

D3D12_RESOURCE_BARRIER transition(ID3D12Resource* r, D3D12_RESOURCE_STATES from,
                                  D3D12_RESOURCE_STATES to) {
  D3D12_RESOURCE_BARRIER b{};
  b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
  b.Transition.pResource = r;
  b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
  b.Transition.StateBefore = from;
  b.Transition.StateAfter = to;
  return b;
}

struct Image {
  uint32_t width = 0;
  uint32_t height = 0;
  SideImageUse use = SideImageUse::draw;
  DXGI_FORMAT format = DXGI_FORMAT_R8G8B8A8_UNORM;
  ComPtr<ID3D12Resource> texture;  // COMMON at rest, so Dawn may take it
  ComPtr<ID3D12DescriptorHeap> rtv;
  HANDLE handle = nullptr;  // the texture's DXGI shared handle (owned here)
  bool handed_over = false;
  wgpu::SharedTextureMemory shared;  // Dawn's import of the handle (the first share)
  wgpu::Texture dawn_texture;        // and its texture, the same every frame
  // Dawn's end-of-access fences: the next submit on the image waits on each.
  std::vector<std::pair<ComPtr<ID3D12Fence>, uint64_t>> waits;
};

struct Pipeline {
  ComPtr<ID3D12RootSignature> root;
  ComPtr<ID3D12PipelineState> state;
};

// A tier-2 rate image: one R8_UINT texel a tile, in the shading-rate-source state.
struct RateImage {
  uint32_t width = 0;  // the screen it is for
  uint32_t height = 0;
  ComPtr<ID3D12Resource> texture;
};

// The state a rate image is read in (D3D12_RESOURCE_STATE_SHADING_RATE_SOURCE).
constexpr D3D12_RESOURCE_STATES kShadingRateSource = static_cast<D3D12_RESOURCE_STATES>(0x1000000);

// D3D12's shading rate for `side` pixels a side (log2 of each axis, x in bits 2-3).
int rate_code(uint32_t side) {
  const int l = side >= 4 ? 2 : side >= 2 ? 1 : 0;
  return (l << 2) | l;
}

bool is_side(uint32_t side) { return side == 1 || side == 2 || side == 4; }

DXGI_FORMAT format_of(SideImageUse use) {
  switch (use) {
    case SideImageUse::hdr:
      return DXGI_FORMAT_R16G16B16A16_FLOAT;
    case SideImageUse::depth:
      return DXGI_FORMAT_R32_FLOAT;
    case SideImageUse::motion:
      return DXGI_FORMAT_R16G16_FLOAT;
    default:
      return DXGI_FORMAT_R8G8B8A8_UNORM;
  }
}

uint32_t texel_bytes(SideImageUse use) { return use == SideImageUse::hdr ? 8 : 4; }

// What is wrong with an upscale's images, or empty: each the side path's, of its use, the three
// inputs one size and the output no smaller.
std::string check_upscale(const Image* colour, const Image* depth, const Image* motion,
                          const Image* output) {
  if (colour == nullptr || depth == nullptr || motion == nullptr || output == nullptr)
    return "An upscale needs a colour, a depth, a motion and an output image.";
  for (const Image* im : {colour, depth, motion, output})
    if (im->handed_over) return "Dawn still holds an image of the upscale: give it back first.";
  if (colour->use != SideImageUse::draw && colour->use != SideImageUse::hdr)
    return "The upscale's colour must be a drawn or HDR image.";
  if (depth->use != SideImageUse::depth) return "The upscale's depth must be a depth image.";
  if (motion->use != SideImageUse::motion) return "The upscale's motion must be a motion image.";
  if (output->use != SideImageUse::hdr && output->use != SideImageUse::compute)
    return "The upscale's output must be an HDR or compute image (one storage writes reach).";
  if (colour->width != depth->width || colour->height != depth->height ||
      colour->width != motion->width || colour->height != motion->height)
    return "The upscale's colour, depth and motion must be the same size.";
  if (output->width < colour->width || output->height < colour->height)
    return "The upscale's output must be at least the size of its colour.";
  return {};
}

}  // namespace

struct D3D12Side::Impl {
  NativeCaps caps;
  ComPtr<ID3D12Device> device;
  ComPtr<ID3D12CommandQueue> queue;
  ComPtr<ID3D12CommandAllocator> allocator;
  ComPtr<ID3D12GraphicsCommandList> list;
  // Signalled by every submit, one value higher each time: the fence Dawn's access to an image
  // begins behind, shared with Dawn by its handle.
  ComPtr<ID3D12Fence> done;
  uint64_t done_value = 0;
  HANDLE done_handle = nullptr;
  HANDLE done_event = nullptr;
  wgpu::SharedFence done_fence;  // `done` imported into Dawn's device (the first share)
  WGPUDevice fence_device = nullptr;
  std::vector<Image> images;
  std::vector<Pipeline> pipelines;
  std::vector<RateImage> rate_images;
  uint32_t rate_tile = 0;      // the rate image's tile (tier 2), 0 without it
  HMODULE compiler = nullptr;  // d3dcompiler_47.dll, loaded at the first pipeline
  pD3DCompile compile = nullptr;
  std::vector<const VendorUpscalerD3D12*> vendors;  // the vendors' upscalers opened here

  ~Impl() {
    for (const VendorUpscalerD3D12* v : vendors) v->close(device.Get());
    if (compiler != nullptr) FreeLibrary(compiler);
    for (Image& im : images)
      if (im.handle != nullptr) CloseHandle(im.handle);
    if (done_handle != nullptr) CloseHandle(done_handle);
    if (done_event != nullptr) CloseHandle(done_event);
  }

  Image* get(ImageId which) {
    return which == 0 || which > images.size() ? nullptr : &images[which - 1];
  }

  // One submit: wait on the images' fences, record, signal `done`, and wait for it on the CPU.
  template <class Record>
  bool run(Image* im, Record&& record, std::string* why) {
    return run_on({im}, std::forward<Record>(record), why);
  }
  template <class Record>
  bool run_on(std::initializer_list<Image*> ims, Record&& record, std::string* why) {
    if (FAILED(allocator->Reset()) || FAILED(list->Reset(allocator.Get(), nullptr))) {
      *why = "The Direct3D 12 side path could not start its commands.";
      return false;
    }
    record(list.Get());
    if (FAILED(list->Close())) {
      *why = "The Direct3D 12 side path's commands were refused.";
      return false;
    }
    for (Image* im : ims) {
      if (im == nullptr) continue;
      for (const auto& [fence, value] : im->waits) queue->Wait(fence.Get(), value);
      im->waits.clear();
    }
    ID3D12CommandList* lists[] = {list.Get()};
    queue->ExecuteCommandLists(1, lists);
    const uint64_t value = ++done_value;
    if (FAILED(queue->Signal(done.Get(), value)) ||
        FAILED(done->SetEventOnCompletion(value, done_event))) {
      *why = "The Direct3D 12 side path lost its GPU.";
      return false;
    }
    WaitForSingleObject(done_event, INFINITE);
    if (FAILED(device->GetDeviceRemovedReason())) {
      *why = "The Direct3D 12 side path's commands failed on the GPU.";
      return false;
    }
    return true;
  }
};

NativeCaps probe_d3d12(uint32_t vendor_id, uint32_t device_id) {
  std::string name;
  std::string why;
  uint32_t vendor = 0;
  ComPtr<ID3D12Device> device = make_device(vendor_id, device_id, &name, &vendor, &why);
  if (!device) {
    NativeCaps caps;
    caps.api = "d3d12";
    caps.why = why;
    return caps;
  }
  return read_caps(device.Get(), name, vendor);
}

D3D12Side::D3D12Side(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
D3D12Side::~D3D12Side() = default;
const NativeCaps& D3D12Side::caps() const { return impl_->caps; }

std::unique_ptr<D3D12Side> D3D12Side::open(const Device& dawn, std::string* why) {
  if (dawn.report.backend != "d3d12") {
    *why = "The game's renderer does not draw with Direct3D 12 here.";
    return nullptr;
  }
  auto impl = std::make_unique<Impl>();
  std::string name;
  uint32_t vendor = 0;
  impl->device = make_device(dawn.report.vendor_id, dawn.report.device_id, &name, &vendor, why);
  if (!impl->device) return nullptr;
  impl->caps = read_caps(impl->device.Get(), name, vendor);
  if (impl->caps.vrs_image)
    impl->rate_tile = option<Options6>(impl->device.Get(), kFeatureOptions6).rate_image_tile;
  D3D12_COMMAND_QUEUE_DESC qd{};
  qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
  ID3D12Device* dev = impl->device.Get();
  if (FAILED(dev->CreateCommandQueue(&qd, IID_PPV_ARGS(&impl->queue))) ||
      FAILED(dev->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                                         IID_PPV_ARGS(&impl->allocator))) ||
      FAILED(dev->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, impl->allocator.Get(),
                                    nullptr, IID_PPV_ARGS(&impl->list))) ||
      FAILED(impl->list->Close()) ||
      FAILED(dev->CreateFence(0, D3D12_FENCE_FLAG_SHARED, IID_PPV_ARGS(&impl->done))) ||
      FAILED(dev->CreateSharedHandle(impl->done.Get(), nullptr, GENERIC_ALL, nullptr,
                                     &impl->done_handle))) {
    *why = "The Direct3D 12 side path could not make its queue and fence.";
    return nullptr;
  }
  impl->done_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  if (impl->done_event == nullptr) {
    *why = "The Direct3D 12 side path could not make its wait event.";
    return nullptr;
  }
  // The vendors' upscalers linked into this program, each opened on the device (or why not).
  for (const VendorUpscalerD3D12* u : vendor_upscalers_d3d12()) {
    std::string said;
    if (u->open(dev, said)) {
      impl->vendors.push_back(u);
      impl->caps.vendor_upscalers +=
          (impl->caps.vendor_upscalers.empty() ? "" : " ") + std::string(u->name);
    } else {
      impl->caps.vendor_why +=
          (impl->caps.vendor_why.empty() ? "" : "; ") + std::string(u->name) + ": " + said;
    }
  }
  return std::unique_ptr<D3D12Side>(new D3D12Side(std::move(impl)));
}

bool D3D12Side::can_share(const Device& dawn) const {
  return dawn.features.has(Feature::shared_texture) && dawn.features.has(Feature::shared_fence);
}

D3D12Side::ImageId D3D12Side::make_image(uint32_t width, uint32_t height, std::string* why,
                                         SideImageUse use) {
  Impl& m = *impl_;
  D3D12_HEAP_PROPERTIES heap{};
  heap.Type = D3D12_HEAP_TYPE_DEFAULT;
  D3D12_RESOURCE_DESC rd{};
  rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  rd.Width = width;
  rd.Height = height;
  rd.DepthOrArraySize = 1;
  rd.MipLevels = 1;
  rd.Format = format_of(use);
  rd.SampleDesc.Count = 1;
  rd.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
  rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
  if (use == SideImageUse::compute || use == SideImageUse::hdr)
    rd.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
  Image im;
  im.width = width;
  im.height = height;
  im.use = use;
  im.format = rd.Format;
  D3D12_DESCRIPTOR_HEAP_DESC hd{};
  hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
  hd.NumDescriptors = 1;
  if (FAILED(m.device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_SHARED, &rd,
                                               D3D12_RESOURCE_STATE_COMMON, nullptr,
                                               IID_PPV_ARGS(&im.texture))) ||
      FAILED(m.device->CreateSharedHandle(im.texture.Get(), nullptr, GENERIC_ALL, nullptr,
                                          &im.handle)) ||
      FAILED(m.device->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&im.rtv)))) {
    if (im.handle != nullptr) CloseHandle(im.handle);
    *why = "The Direct3D 12 side path could not make a shared texture.";
    return 0;
  }
  m.device->CreateRenderTargetView(im.texture.Get(), nullptr,
                                   im.rtv->GetCPUDescriptorHandleForHeapStart());
  m.images.push_back(std::move(im));
  return static_cast<ImageId>(m.images.size());
}

bool D3D12Side::clear(ImageId which, const float rgba[4], std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(which);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to draw.";
    return false;
  }
  return m.run(
      im,
      [&](ID3D12GraphicsCommandList* cl) {
        D3D12_RESOURCE_BARRIER b = transition(im->texture.Get(), D3D12_RESOURCE_STATE_COMMON,
                                              D3D12_RESOURCE_STATE_RENDER_TARGET);
        cl->ResourceBarrier(1, &b);
        cl->ClearRenderTargetView(im->rtv->GetCPUDescriptorHandleForHeapStart(), rgba, 0, nullptr);
        b = transition(im->texture.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET,
                       D3D12_RESOURCE_STATE_COMMON);
        cl->ResourceBarrier(1, &b);
      },
      why);
}

bool D3D12Side::read_back(ImageId which, std::vector<uint8_t>* rgba, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(which);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to read.";
    return false;
  }
  const D3D12_RESOURCE_DESC td = im->texture->GetDesc();
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
  UINT64 size = 0;
  m.device->GetCopyableFootprints(&td, 0, 1, 0, &footprint, nullptr, nullptr, &size);
  D3D12_HEAP_PROPERTIES heap{};
  heap.Type = D3D12_HEAP_TYPE_READBACK;
  D3D12_RESOURCE_DESC bd{};
  bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  bd.Width = size;
  bd.Height = 1;
  bd.DepthOrArraySize = 1;
  bd.MipLevels = 1;
  bd.SampleDesc.Count = 1;
  bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  ComPtr<ID3D12Resource> buffer;
  if (FAILED(m.device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &bd,
                                               D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                               IID_PPV_ARGS(&buffer)))) {
    *why = "The Direct3D 12 side path could not make a read-back buffer.";
    return false;
  }
  const bool ok = m.run(
      im,
      [&](ID3D12GraphicsCommandList* cl) {
        D3D12_RESOURCE_BARRIER b = transition(im->texture.Get(), D3D12_RESOURCE_STATE_COMMON,
                                              D3D12_RESOURCE_STATE_COPY_SOURCE);
        cl->ResourceBarrier(1, &b);
        D3D12_TEXTURE_COPY_LOCATION src{};
        src.pResource = im->texture.Get();
        src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src.SubresourceIndex = 0;
        D3D12_TEXTURE_COPY_LOCATION dst{};
        dst.pResource = buffer.Get();
        dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst.PlacedFootprint = footprint;
        cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        b = transition(im->texture.Get(), D3D12_RESOURCE_STATE_COPY_SOURCE,
                       D3D12_RESOURCE_STATE_COMMON);
        cl->ResourceBarrier(1, &b);
      },
      why);
  if (!ok) return false;
  void* mapped = nullptr;
  if (FAILED(buffer->Map(0, nullptr, &mapped))) {
    *why = "The Direct3D 12 side path could not map its read-back buffer.";
    return false;
  }
  const size_t row = size_t{im->width} * texel_bytes(im->use);
  rgba->resize(row * im->height);
  const auto* p = static_cast<const uint8_t*>(mapped);
  for (uint32_t y = 0; y < im->height; ++y)
    std::copy_n(p + size_t{y} * footprint.Footprint.RowPitch, row, rgba->data() + row * y);
  D3D12_RANGE none{0, 0};
  buffer->Unmap(0, &none);
  return true;
}

// The system's shader compiler, loaded once (it ships with Windows 10 and later).
static pD3DCompile shader_compiler(D3D12Side::Impl& m, std::string* why) {
  if (m.compile == nullptr) {
    m.compiler = LoadLibraryW(L"d3dcompiler_47.dll");
    if (m.compiler != nullptr)
      m.compile = reinterpret_cast<pD3DCompile>(
          reinterpret_cast<void*>(GetProcAddress(m.compiler, "D3DCompile")));
    if (m.compile == nullptr) *why = "This Windows has no Direct3D shader compiler.";
  }
  return m.compile;
}

static ComPtr<ID3DBlob> compile_stage(pD3DCompile compile, std::string_view hlsl, const char* entry,
                                      const char* target, std::string* why) {
  ComPtr<ID3DBlob> code;
  ComPtr<ID3DBlob> errors;
  if (FAILED(compile(hlsl.data(), hlsl.size(), "side_path.hlsl", nullptr, nullptr, entry, target,
                     D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors))) {
    *why = std::string("The side path's shader did not compile (") + entry + "): " +
           (errors ? std::string(static_cast<const char*>(errors->GetBufferPointer()),
                                 errors->GetBufferSize())
                   : std::string("no reason given"));
    return {};
  }
  return code;
}

D3D12Side::PipelineId D3D12Side::pipeline(std::string_view hlsl, std::string* why) {
  Impl& m = *impl_;
  const pD3DCompile compile = shader_compiler(m, why);
  if (compile == nullptr) return 0;
  const ComPtr<ID3DBlob> vs = compile_stage(compile, hlsl, "vs_main", "vs_5_1", why);
  if (!vs) return 0;
  const ComPtr<ID3DBlob> ps = compile_stage(compile, hlsl, "ps_main", "ps_5_1", why);
  if (!ps) return 0;
  D3D12_ROOT_SIGNATURE_DESC rs{};  // no resources
  ComPtr<ID3DBlob> rs_blob;
  Pipeline p;
  if (FAILED(D3D12SerializeRootSignature(&rs, D3D_ROOT_SIGNATURE_VERSION_1, &rs_blob, nullptr)) ||
      FAILED(m.device->CreateRootSignature(0, rs_blob->GetBufferPointer(), rs_blob->GetBufferSize(),
                                           IID_PPV_ARGS(&p.root)))) {
    *why = "The Direct3D 12 side path could not make a root signature.";
    return 0;
  }
  D3D12_GRAPHICS_PIPELINE_STATE_DESC pd{};
  pd.pRootSignature = p.root.Get();
  pd.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
  pd.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
  pd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
  pd.SampleMask = UINT_MAX;
  pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
  pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
  pd.RasterizerState.DepthClipEnable = TRUE;
  pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
  pd.NumRenderTargets = 1;
  pd.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
  pd.SampleDesc.Count = 1;
  if (FAILED(m.device->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&p.state)))) {
    *why = "Direct3D 12 refused the side path's pipeline.";
    return 0;
  }
  m.pipelines.push_back(std::move(p));
  return static_cast<PipelineId>(m.pipelines.size());
}

uint32_t D3D12Side::rate_tile() const { return impl_->rate_tile; }

D3D12Side::RateImageId D3D12Side::make_rate_image(uint32_t width, uint32_t height,
                                                  const std::vector<uint8_t>& sides,
                                                  std::string* why) {
  Impl& m = *impl_;
  if (!m.caps.vrs_image || m.rate_tile == 0) {
    *why = "This GPU has no shading rate images.";
    return 0;
  }
  const uint32_t tw = (width + m.rate_tile - 1) / m.rate_tile;
  const uint32_t th = (height + m.rate_tile - 1) / m.rate_tile;
  if (width == 0 || height == 0 || sides.size() != size_t{tw} * th) {
    *why = "A rate image needs one side for each tile of the screen.";
    return 0;
  }
  for (const uint8_t side : sides) {
    if (!is_side(side)) {
      *why = "A shading rate is 1, 2 or 4 pixels a side.";
      return 0;
    }
  }
  D3D12_HEAP_PROPERTIES heap{};
  heap.Type = D3D12_HEAP_TYPE_DEFAULT;
  D3D12_RESOURCE_DESC rd{};
  rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
  rd.Width = tw;
  rd.Height = th;
  rd.DepthOrArraySize = 1;
  rd.MipLevels = 1;
  rd.Format = DXGI_FORMAT_R8_UINT;
  rd.SampleDesc.Count = 1;
  RateImage r;
  r.width = width;
  r.height = height;
  D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
  UINT64 size = 0;
  m.device->GetCopyableFootprints(&rd, 0, 1, 0, &footprint, nullptr, nullptr, &size);
  D3D12_HEAP_PROPERTIES up{};
  up.Type = D3D12_HEAP_TYPE_UPLOAD;
  D3D12_RESOURCE_DESC bd{};
  bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
  bd.Width = size;
  bd.Height = 1;
  bd.DepthOrArraySize = 1;
  bd.MipLevels = 1;
  bd.SampleDesc.Count = 1;
  bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
  ComPtr<ID3D12Resource> upload;
  void* mapped = nullptr;
  if (FAILED(m.device->CreateCommittedResource(&heap, D3D12_HEAP_FLAG_NONE, &rd,
                                               D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                               IID_PPV_ARGS(&r.texture))) ||
      FAILED(m.device->CreateCommittedResource(&up, D3D12_HEAP_FLAG_NONE, &bd,
                                               D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                               IID_PPV_ARGS(&upload))) ||
      FAILED(upload->Map(0, nullptr, &mapped))) {
    *why = "The Direct3D 12 side path could not make a rate image.";
    return 0;
  }
  auto* p = static_cast<uint8_t*>(mapped);
  for (uint32_t y = 0; y < th; ++y) {
    for (uint32_t x = 0; x < tw; ++x) {
      p[size_t{y} * footprint.Footprint.RowPitch + x] =
          static_cast<uint8_t>(rate_code(sides[size_t{y} * tw + x]));
    }
  }
  upload->Unmap(0, nullptr);
  const bool ok = m.run(
      nullptr,
      [&](ID3D12GraphicsCommandList* cl) {
        D3D12_TEXTURE_COPY_LOCATION src{};
        src.pResource = upload.Get();
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint = footprint;
        D3D12_TEXTURE_COPY_LOCATION dst{};
        dst.pResource = r.texture.Get();
        dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        D3D12_RESOURCE_BARRIER b =
            transition(r.texture.Get(), D3D12_RESOURCE_STATE_COPY_DEST, kShadingRateSource);
        cl->ResourceBarrier(1, &b);
      },
      why);
  if (!ok) return 0;
  m.rate_images.push_back(std::move(r));
  return static_cast<RateImageId>(m.rate_images.size());
}

bool D3D12Side::draw(ImageId which, PipelineId pipeline, uint32_t vertices,
                     const float clear_rgba[4], const Rate& rate, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(which);
  if (im == nullptr || im->handed_over || pipeline == 0 || pipeline > m.pipelines.size()) {
    *why = "That image or pipeline is not the side path's to draw.";
    return false;
  }
  if (!is_side(rate.side)) {
    *why = "A shading rate is 1, 2 or 4 pixels a side.";
    return false;
  }
  const RateImage* image = nullptr;
  if (rate.image != 0) {
    image = rate.image <= m.rate_images.size() ? &m.rate_images[rate.image - 1] : nullptr;
    if (image == nullptr || image->width != im->width || image->height != im->height) {
      *why = "That rate image is not the side path's, or not made for this image's size.";
      return false;
    }
  }
  const bool rated = rate.side > 1 || image != nullptr;
  if (rate.side > 1 && !m.caps.vrs_draw) {
    *why = "This GPU has no shading rate for a whole draw.";
    return false;
  }
#if defined(__ID3D12GraphicsCommandList5_INTERFACE_DEFINED__)
  ComPtr<ID3D12GraphicsCommandList5> rates;
  if (rated && FAILED(m.list.As(&rates))) {
    *why = "This Direct3D 12 runtime has no shading rates.";
    return false;
  }
#else
  if (rated) {
    *why = "This build's Direct3D 12 headers have no shading rates.";
    return false;
  }
#endif
  const Pipeline& p = m.pipelines[pipeline - 1];
  return m.run(
      im,
      [&](ID3D12GraphicsCommandList* cl) {
        D3D12_RESOURCE_BARRIER b = transition(im->texture.Get(), D3D12_RESOURCE_STATE_COMMON,
                                              D3D12_RESOURCE_STATE_RENDER_TARGET);
        cl->ResourceBarrier(1, &b);
        const D3D12_CPU_DESCRIPTOR_HANDLE rtv = im->rtv->GetCPUDescriptorHandleForHeapStart();
        cl->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
        cl->ClearRenderTargetView(rtv, clear_rgba, 0, nullptr);
        const D3D12_VIEWPORT vp{
            0.0f, 0.0f, static_cast<float>(im->width), static_cast<float>(im->height), 0.0f, 1.0f};
        const D3D12_RECT scissor{0, 0, static_cast<LONG>(im->width), static_cast<LONG>(im->height)};
        cl->RSSetViewports(1, &vp);
        cl->RSSetScissorRects(1, &scissor);
        cl->SetGraphicsRootSignature(p.root.Get());
        cl->SetPipelineState(p.state.Get());
        cl->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
#if defined(__ID3D12GraphicsCommandList5_INTERFACE_DEFINED__)
        if (rated) {
          // The draw's rate, then the image's over it where there is one.
          const D3D12_SHADING_RATE_COMBINER combine[2] = {
              D3D12_SHADING_RATE_COMBINER_PASSTHROUGH,
              image != nullptr ? D3D12_SHADING_RATE_COMBINER_OVERRIDE
                               : D3D12_SHADING_RATE_COMBINER_PASSTHROUGH};
          rates->RSSetShadingRate(static_cast<D3D12_SHADING_RATE>(rate_code(rate.side)), combine);
          rates->RSSetShadingRateImage(image != nullptr ? image->texture.Get() : nullptr);
        }
#endif
        cl->DrawInstanced(vertices, 1, 0, 0);
#if defined(__ID3D12GraphicsCommandList5_INTERFACE_DEFINED__)
        if (rated) {
          rates->RSSetShadingRate(D3D12_SHADING_RATE_1X1, nullptr);
          rates->RSSetShadingRateImage(nullptr);
        }
#endif
        b = transition(im->texture.Get(), D3D12_RESOURCE_STATE_RENDER_TARGET,
                       D3D12_RESOURCE_STATE_COMMON);
        cl->ResourceBarrier(1, &b);
      },
      why);
}

bool D3D12Side::upscale(std::string_view vendor, const SideUpscale& job, std::string* why) {
  Impl& m = *impl_;
  const VendorUpscalerD3D12* u = nullptr;
  for (const VendorUpscalerD3D12* v : m.vendors)
    if (vendor == v->name) u = v;
  if (u == nullptr) {
    *why = "The upscaler \"" + std::string(vendor) + "\" is not running on this GPU" +
           (m.caps.vendor_why.empty() ? "." : " (" + m.caps.vendor_why + ").");
    return false;
  }
  Image* colour = m.get(job.colour);
  Image* depth = m.get(job.depth);
  Image* motion = m.get(job.motion);
  Image* output = m.get(job.output);
  if (std::string bad = check_upscale(colour, depth, motion, output); !bad.empty()) {
    *why = std::move(bad);
    return false;
  }
  auto as_vendor = [](const Image* im) {
    return VendorImageD3D12{im->texture.Get(), static_cast<uint32_t>(im->format), im->width,
                            im->height};
  };
  VendorFrameD3D12 frame;
  frame.colour = as_vendor(colour);
  frame.depth = as_vendor(depth);
  frame.motion = as_vendor(motion);
  frame.output = as_vendor(output);
  frame.jitter[0] = job.jitter[0];
  frame.jitter[1] = job.jitter[1];
  frame.motion_scale[0] = job.motion_scale[0];
  frame.motion_scale[1] = job.motion_scale[1];
  frame.reset = job.reset;
  frame.hdr = colour->use == SideImageUse::hdr;
  frame.depth_inverted = job.depth_inverted;
  std::string said;
  bool evaluated = false;
  const bool ran = m.run_on(
      {colour, depth, motion, output},
      [&](ID3D12GraphicsCommandList* cl) {
        // The inputs read by the vendor's compute passes, the output written by them; all back to
        // COMMON after, where Dawn may take them.
        D3D12_RESOURCE_BARRIER to[4] = {
            transition(colour->texture.Get(), D3D12_RESOURCE_STATE_COMMON,
                       D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE),
            transition(depth->texture.Get(), D3D12_RESOURCE_STATE_COMMON,
                       D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE),
            transition(motion->texture.Get(), D3D12_RESOURCE_STATE_COMMON,
                       D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE),
            transition(output->texture.Get(), D3D12_RESOURCE_STATE_COMMON,
                       D3D12_RESOURCE_STATE_UNORDERED_ACCESS)};
        cl->ResourceBarrier(4, to);
        evaluated = u->evaluate(m.device.Get(), cl, frame, said);
        D3D12_RESOURCE_BARRIER back[4];
        for (int i = 0; i < 4; ++i) {
          back[i] = to[i];
          std::swap(back[i].Transition.StateBefore, back[i].Transition.StateAfter);
        }
        cl->ResourceBarrier(4, back);
      },
      why);
  if (!ran) return false;
  if (!evaluated) {
    *why = said.empty() ? "The upscaler refused the frame." : said;
    return false;
  }
  return true;
}

wgpu::Texture D3D12Side::share(ImageId which, Device& dawn, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(which);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to share.";
    return {};
  }
  if (!can_share(dawn)) {
    *why = "The game's renderer cannot import textures from the side path on this GPU.";
    return {};
  }
  const uint32_t errors = dawn.errors.load();
  if (m.fence_device != dawn.device.Get()) {  // `done` imported once per Dawn device
    wgpu::SharedFenceDXGISharedHandleDescriptor handle{};
    handle.handle = m.done_handle;
    wgpu::SharedFenceDescriptor fd{};
    fd.nextInChain = &handle;
    fd.label = "ge.native.fence";
    m.done_fence = dawn.device.ImportSharedFence(&fd);
    m.fence_device = dawn.device.Get();
  }
  if (!im->shared) {  // the first share: Dawn opens the texture's handle
    wgpu::SharedTextureMemoryDXGISharedHandleDescriptor handle{};
    handle.handle = im->handle;
    handle.useKeyedMutex = false;
    wgpu::SharedTextureMemoryDescriptor desc{};
    desc.nextInChain = &handle;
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
  if (!m.done_fence || !im->dawn_texture ||
      im->shared.BeginAccess(im->dawn_texture, &begin) != wgpu::Status::Success ||
      dawn.errors.load() != errors) {
    *why = "The game's renderer refused the side path's texture.";
    return {};
  }
  im->handed_over = true;
  return im->dawn_texture;
}

bool D3D12Side::give_back(ImageId which, Device& dawn, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(which);
  if (im == nullptr || !im->handed_over) {
    *why = "That image is not Dawn's to give back.";
    return false;
  }
  wgpu::SharedTextureMemoryEndAccessState state{};
  if (im->shared.EndAccess(im->dawn_texture, &state) != wgpu::Status::Success) {
    *why = "The game's renderer would not end its use of the side path's texture.";
    return false;
  }
  bool ok = true;
  for (size_t i = 0; i < state.fenceCount; ++i) {
    wgpu::SharedFenceDXGISharedHandleExportInfo handle{};
    wgpu::SharedFenceExportInfo info{};
    info.nextInChain = &handle;
    state.fences[i].ExportInfo(&info);
    ComPtr<ID3D12Fence> fence;
    if (info.type != wgpu::SharedFenceType::DXGISharedHandle || handle.handle == nullptr ||
        FAILED(
            m.device->OpenSharedHandle(static_cast<HANDLE>(handle.handle), IID_PPV_ARGS(&fence)))) {
      ok = false;
      continue;
    }
    im->waits.emplace_back(std::move(fence), state.signaledValues[i]);
  }
  if (!ok) {
    // A fence the side path cannot wait on: keep off the texture until Dawn's queue is idle.
    wait(dawn, dawn.queue.OnSubmittedWorkDone(wgpu::CallbackMode::WaitAnyOnly,
                                              [](wgpu::QueueWorkDoneStatus, wgpu::StringView) {}));
  }
  im->handed_over = false;
  return true;
}

#else  // no Direct3D 12 in this build

struct D3D12Side::Impl {
  NativeCaps caps;
};

NativeCaps probe_d3d12(uint32_t, uint32_t) {
  NativeCaps caps;
  caps.api = "d3d12";
  caps.why = "This build has no Direct3D 12 side path.";
  return caps;
}

D3D12Side::D3D12Side(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
D3D12Side::~D3D12Side() = default;
const NativeCaps& D3D12Side::caps() const { return impl_->caps; }
std::unique_ptr<D3D12Side> D3D12Side::open(const Device&, std::string* why) {
  *why = "This build has no Direct3D 12 side path.";
  return nullptr;
}
bool D3D12Side::can_share(const Device&) const { return false; }
D3D12Side::ImageId D3D12Side::make_image(uint32_t, uint32_t, std::string* why, SideImageUse) {
  *why = "This build has no Direct3D 12 side path.";
  return 0;
}
bool D3D12Side::clear(ImageId, const float*, std::string*) { return false; }
D3D12Side::PipelineId D3D12Side::pipeline(std::string_view, std::string* why) {
  *why = "This build has no Direct3D 12 side path.";
  return 0;
}
uint32_t D3D12Side::rate_tile() const { return 0; }
D3D12Side::RateImageId D3D12Side::make_rate_image(uint32_t, uint32_t, const std::vector<uint8_t>&,
                                                  std::string* why) {
  *why = "This build has no Direct3D 12 side path.";
  return 0;
}
bool D3D12Side::draw(ImageId, PipelineId, uint32_t, const float*, const Rate&, std::string* why) {
  *why = "This build has no Direct3D 12 side path.";
  return false;
}
bool D3D12Side::read_back(ImageId, std::vector<uint8_t>*, std::string*) { return false; }
bool D3D12Side::upscale(std::string_view, const SideUpscale&, std::string* why) {
  *why = "This build has no Direct3D 12 side path.";
  return false;
}
wgpu::Texture D3D12Side::share(ImageId, Device&, std::string*) { return {}; }
bool D3D12Side::give_back(ImageId, Device&, std::string*) { return false; }

#endif

}  // namespace ge::gpu
