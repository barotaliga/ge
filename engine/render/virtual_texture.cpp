// Virtual textures (render/virtual_texture.hpp): the layout of the pages, an image's pages, the
// page table and the atlas, the feedback read back and the pages streamed in.
//
// ge:summary Virtual textures: the page layout, the atlas and table, feedback and streaming
// ge:keywords virtual-texture page-table atlas feedback streaming residency lru eviction
// ge:skill render gpu
// ge:test tests/render_virtual_texture_test.cpp
#include "render/virtual_texture.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <utility>

#include "core/size.hpp"
#include "render/virtual_texture.wgsl.hpp"

namespace ge::render {

namespace {

constexpr uint32_t kNone = 0xffffffffu;
constexpr uint64_t kPinned = ~uint64_t{0};
constexpr uint32_t kMaxMips = 16;
constexpr int kFeedbackSlots = 3;

bool pow2(uint32_t v) { return v != 0 && (v & (v - 1)) == 0; }

uint32_t log2u(uint32_t v) {
  uint32_t r = 0;
  while (v > 1) {
    v >>= 1;
    ++r;
  }
  return r;
}

// virtual_texture.wgsl's `VtParams`.
struct Params {
  float size[2];
  float page, border;
  float atlas_inv[2];
  float tile, lod_bias;
  uint32_t mips, wrap, pad0, pad1;
  uint32_t bits_at[16];
  uint32_t pages_x[16];
  uint32_t pages_y[16];
};
static_assert(sizeof(Params) == 240, "VtParams in virtual_texture.wgsl is 240 bytes");

uint32_t entry(uint32_t tile_x, uint32_t tile_y, uint32_t mip) {
  return tile_x | (tile_y << 10) | (mip << 20) | (1u << 31);
}

}  // namespace

VtLayout vt_layout(const VirtualTextureDesc& d, std::string* why) {
  VtLayout l;
  auto refuse = [&](const std::string& reason) {
    if (why) *why = reason;
    return VtLayout{};
  };
  if (d.page == 0 || d.width == 0 || d.height == 0 || d.width % d.page || d.height % d.page)
    return refuse("a virtual texture's size must be a whole number of pages each way");
  const uint32_t px = d.width / d.page, py = d.height / d.page;
  if (!pow2(px) || !pow2(py))
    return refuse("a virtual texture's pages each way must be a power of two");
  if (d.atlas_tiles_x == 0 || d.atlas_tiles_y == 0 || d.atlas_tiles_x > 1024 ||
      d.atlas_tiles_y > 1024 || d.atlas_tiles_x * d.atlas_tiles_y < 2)
    return refuse("a virtual texture's atlas holds 2 to 1024 x 1024 tiles");
  l.mips = 1 + log2u(std::max(px, py));
  if (l.mips > kMaxMips) return refuse("a virtual texture has at most 16 mips of pages");
  l.tile = d.page + 2 * d.border;
  for (uint32_t m = 0; m < l.mips; ++m) {
    l.pages_x.push_back(std::max(1u, px >> m));
    l.pages_y.push_back(std::max(1u, py >> m));
    l.first.push_back(l.pages);
    l.pages += l.pages_x.back() * l.pages_y.back();
  }
  return l;
}

VtImage vt_image(uint32_t width, uint32_t height, std::vector<uint8_t> rgba) {
  VtImage img;
  img.width = width;
  img.height = height;
  img.mips.push_back(std::move(rgba));
  uint32_t w = width, h = height;
  while (w > 1 || h > 1) {
    const uint32_t nw = std::max(1u, w / 2), nh = std::max(1u, h / 2);
    const std::vector<uint8_t>& src = img.mips.back();
    std::vector<uint8_t> dst(size_t{nw} * nh * 4);
    for (uint32_t y = 0; y < nh; ++y) {
      for (uint32_t x = 0; x < nw; ++x) {
        for (uint32_t c = 0; c < 4; ++c) {
          uint32_t sum = 0;
          for (uint32_t k = 0; k < 4; ++k) {
            const uint32_t sx = std::min(x * 2 + (k & 1), w - 1);
            const uint32_t sy = std::min(y * 2 + (k >> 1), h - 1);
            sum += src[(size_t{sy} * w + sx) * 4 + c];
          }
          dst[(size_t{y} * nw + x) * 4 + c] = static_cast<uint8_t>((sum + 2) / 4);
        }
      }
    }
    img.mips.push_back(std::move(dst));
    w = nw;
    h = nh;
  }
  return img;
}

VtFill vt_fill(std::shared_ptr<const VtImage> image, const VirtualTextureDesc& desc) {
  const uint32_t page = desc.page, border = desc.border, tile = page + 2 * border;
  const bool wrap = desc.wrap;
  return [image = std::move(image), page, border, tile, wrap](uint32_t mip, uint32_t px,
                                                              uint32_t py, uint8_t* rgba) {
    const uint32_t m = std::min<uint32_t>(mip, static_cast<uint32_t>(image->mips.size()) - 1);
    const int64_t w = std::max<int64_t>(1, image->width >> m);
    const int64_t h = std::max<int64_t>(1, image->height >> m);
    const std::vector<uint8_t>& src = image->mips[m];
    auto fold = [wrap](int64_t v, int64_t n) {
      return wrap ? ((v % n) + n) % n : std::clamp<int64_t>(v, 0, n - 1);
    };
    for (uint32_t j = 0; j < tile; ++j) {
      const int64_t sy = fold(int64_t{py} * page + j - border, h);
      for (uint32_t i = 0; i < tile; ++i) {
        const int64_t sx = fold(int64_t{px} * page + i - border, w);
        std::memcpy(rgba + (size_t{j} * tile + i) * 4, &src[static_cast<size_t>(sy * w + sx) * 4],
                    4);
      }
    }
  };
}

bool VirtualTexture::create(gpu::Device& device, const VirtualTextureDesc& desc, VtFill fill,
                            std::string_view label, std::string* why) {
  lay_ = vt_layout(desc, why);
  if (lay_.mips == 0) return false;
  if (!fill) {
    if (why) *why = "a virtual texture needs a fill for its pages";
    return false;
  }
  desc_ = desc;
  fill_ = std::move(fill);
  const std::string name(label);
  const wgpu::ShaderStage stages = wgpu::ShaderStage::Fragment | wgpu::ShaderStage::Compute;

  wgpu::BindGroupLayoutEntry e[5]{};
  for (uint32_t i = 0; i < 5; ++i) {
    e[i].binding = i;
    e[i].visibility = stages;
  }
  e[0].buffer.type = wgpu::BufferBindingType::Uniform;
  e[1].texture.sampleType = wgpu::TextureSampleType::Uint;
  e[1].texture.viewDimension = wgpu::TextureViewDimension::e2D;
  e[2].texture.sampleType = wgpu::TextureSampleType::Float;
  e[2].texture.viewDimension = wgpu::TextureViewDimension::e2D;
  e[3].sampler.type = wgpu::SamplerBindingType::Filtering;
  e[4].buffer.type = wgpu::BufferBindingType::Storage;
  wgpu::BindGroupLayoutDescriptor ld{};
  const std::string layout_label = name + ".layout";
  ld.label = layout_label.c_str();
  ld.entryCount = 5;
  ld.entries = e;
  layout_ = device.device.CreateBindGroupLayout(&ld);

  Params p{};
  p.size[0] = static_cast<float>(desc.width);
  p.size[1] = static_cast<float>(desc.height);
  p.page = static_cast<float>(desc.page);
  p.border = static_cast<float>(desc.border);
  p.atlas_inv[0] = 1.0f / static_cast<float>(desc.atlas_tiles_x * lay_.tile);
  p.atlas_inv[1] = 1.0f / static_cast<float>(desc.atlas_tiles_y * lay_.tile);
  p.tile = static_cast<float>(lay_.tile);
  p.lod_bias = desc.lod_bias;
  p.mips = lay_.mips;
  p.wrap = desc.wrap ? 1 : 0;
  for (uint32_t m = 0; m < lay_.mips; ++m) {
    p.bits_at[m] = lay_.first[m];
    p.pages_x[m] = lay_.pages_x[m];
    p.pages_y[m] = lay_.pages_y[m];
  }
  wgpu::BufferDescriptor bd{};
  const std::string params_label = name + ".params";
  bd.label = params_label.c_str();
  bd.size = sizeof p;
  bd.usage = wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
  params_ = device.device.CreateBuffer(&bd);
  device.queue.WriteBuffer(params_, 0, &p, sizeof p);

  feedback_bytes_ = std::max<uint64_t>(4, uint64_t{(lay_.pages + 31) / 32} * 4);
  const std::string feedback_label = name + ".feedback";
  bd.label = feedback_label.c_str();
  bd.size = feedback_bytes_;
  bd.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc | wgpu::BufferUsage::CopyDst;
  feedback_ = device.device.CreateBuffer(&bd);
  slots_.clear();
  const std::string read_label = name + ".feedback.read";
  for (int i = 0; i < kFeedbackSlots; ++i) {
    auto s = std::make_shared<Slot>();
    bd.label = read_label.c_str();
    bd.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
    s->buffer = device.device.CreateBuffer(&bd);
    slots_.push_back(std::move(s));
  }

  wgpu::TextureDescriptor td{};
  const std::string table_label = name + ".table";
  td.label = table_label.c_str();
  td.size = {lay_.pages_x[0], lay_.pages_y[0], 1};
  td.mipLevelCount = lay_.mips;
  td.format = wgpu::TextureFormat::R32Uint;
  td.usage = wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
  table_ = device.device.CreateTexture(&td);
  const std::string atlas_label = name + ".atlas";
  td.label = atlas_label.c_str();
  td.size = {desc.atlas_tiles_x * lay_.tile, desc.atlas_tiles_y * lay_.tile, 1};
  td.mipLevelCount = 1;
  td.format = desc.srgb ? wgpu::TextureFormat::RGBA8UnormSrgb : wgpu::TextureFormat::RGBA8Unorm;
  atlas_ = device.device.CreateTexture(&td);

  wgpu::SamplerDescriptor sd{};
  sd.magFilter = wgpu::FilterMode::Linear;
  sd.minFilter = wgpu::FilterMode::Linear;
  sd.addressModeU = wgpu::AddressMode::ClampToEdge;
  sd.addressModeV = wgpu::AddressMode::ClampToEdge;
  sampler_ = device.device.CreateSampler(&sd);

  wgpu::BindGroupEntry g[5]{};
  for (uint32_t i = 0; i < 5; ++i) g[i].binding = i;
  g[0].buffer = params_;
  g[1].textureView = table_.CreateView();
  g[2].textureView = atlas_.CreateView();
  g[3].sampler = sampler_;
  g[4].buffer = feedback_;
  wgpu::BindGroupDescriptor gd{};
  const std::string group_label = name + ".group";
  gd.label = group_label.c_str();
  gd.layout = layout_;
  gd.entryCount = 5;
  gd.entries = g;
  group_ = device.device.CreateBindGroup(&gd);

  const uint32_t tiles = desc.atlas_tiles_x * desc.atlas_tiles_y;
  tile_of_page_.assign(lay_.pages, kNone);
  page_of_tile_.assign(tiles, kNone);
  used_at_.assign(tiles, 0);
  asked_.assign(lay_.pages, 0);
  wanted_.clear();
  scratch_.assign(size_t{lay_.tile} * lay_.tile * 4, 0);
  stats_ = {};
  tick_ = 0;
  // The last mip's page, always in: what every read falls back to.
  upload(device, lay_.first[lay_.mips - 1], 0);
  used_at_[0] = kPinned;
  write_table(device);
  return true;
}

std::string VirtualTexture::wgsl(uint32_t group, bool debug_view) const {
  std::string text(ge::wgsl::virtual_texture);
  const size_t view = text.find("// ── vt debug view ──");
  if (!debug_view && view != std::string::npos) text.resize(view);
  const std::string from = "@group(1)", to = "@group(" + std::to_string(group) + ")";
  for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
    text.replace(at, from.size(), to);
  return text;
}

void VirtualTexture::begin(wgpu::CommandEncoder& encoder) {
  if (feedback_) encoder.ClearBuffer(feedback_, 0, feedback_bytes_);
}

void VirtualTexture::end(gpu::Device&, wgpu::CommandEncoder& encoder) {
  if (!feedback_) return;
  Slot& s = *slots_[next_slot_];
  if (s.state != 0) {  // every readback still in flight: this frame's feedback is dropped
    stats_.dropped++;
    return;
  }
  encoder.CopyBufferToBuffer(feedback_, 0, s.buffer, 0, feedback_bytes_);
  s.state = 1;
  next_slot_ = (next_slot_ + 1) % slots_.size();
}

void VirtualTexture::after_submit(gpu::Device&) {
  for (const std::shared_ptr<Slot>& s : slots_) {
    if (s->state != 1) continue;
    s->state = 2;
    s->future = s->buffer.MapAsync(wgpu::MapMode::Read, 0, core::to_size(feedback_bytes_),
                                   wgpu::CallbackMode::AllowProcessEvents,
                                   [s](wgpu::MapAsyncStatus status, wgpu::StringView) {
                                     s->state = status == wgpu::MapAsyncStatus::Success ? 3 : 4;
                                   });
  }
}

void VirtualTexture::wait_feedback(gpu::Device& device) {
  for (auto& s : slots_)
    if (s->state == 2) gpu::wait(device, s->future);
}

void VirtualTexture::read_slot(Slot& s) {
  const auto* words =
      static_cast<const uint32_t*>(s.buffer.GetConstMappedRange(0, core::to_size(feedback_bytes_)));
  if (words) {
    for (uint32_t w = 0; w < feedback_bytes_ / 4; ++w) {
      uint32_t bits = words[w];
      while (bits) {
        const uint32_t b = static_cast<uint32_t>(std::countr_zero(bits));
        bits &= bits - 1;
        const uint32_t page = w * 32 + b;
        if (page < lay_.pages && !asked_[page]) {
          asked_[page] = 1;
          wanted_.push_back(page);
        }
      }
    }
  }
  s.buffer.Unmap();
  s.state = 0;
}

int VirtualTexture::update(gpu::Device& device, int max_uploads) {
  if (!ready()) return 0;
  bool any = false;
  for (auto& s : slots_) any = any || s->state >= 2;
  if (any) device.instance.ProcessEvents();
  bool fresh = false;
  for (auto& s : slots_) {
    if (s->state == 4) {  // the map failed (the device said why): the slot is free again
      s->state = 0;
      continue;
    }
    if (s->state != 3) continue;
    if (!fresh) {  // a new read replaces what the last one asked
      for (const uint32_t page : wanted_) asked_[page] = 0;
      wanted_.clear();
      fresh = true;
    }
    read_slot(*s);
  }
  ++tick_;
  std::vector<uint32_t> missing;
  for (const uint32_t page : wanted_) {
    const uint32_t tile = tile_of_page_[page];
    if (tile == kNone) {
      missing.push_back(page);
    } else if (used_at_[tile] != kPinned) {
      used_at_[tile] = tick_;
    }
  }
  // Coarse mips first: they stand in for the most pages below them. A page's number grows with
  // its mip, so the larger number first.
  std::sort(missing.begin(), missing.end(), std::greater<>());
  int uploads = 0;
  for (const uint32_t page : missing) {
    if (uploads >= max_uploads) break;
    uint32_t best = kNone;
    for (uint32_t t = 0; t < page_of_tile_.size(); ++t) {
      if (page_of_tile_[t] == kNone) {
        best = t;
        break;
      }
      if (used_at_[t] < tick_ && (best == kNone || used_at_[t] < used_at_[best])) best = t;
    }
    if (best == kNone) break;  // every tile holds a page this frame read
    if (page_of_tile_[best] != kNone) {
      tile_of_page_[page_of_tile_[best]] = kNone;
      stats_.evictions++;
    }
    upload(device, page, best);
    used_at_[best] = tick_;
    ++uploads;
  }
  stats_.requested = static_cast<uint32_t>(wanted_.size());
  stats_.missing = 0;
  for (const uint32_t page : wanted_) stats_.missing += tile_of_page_[page] == kNone ? 1 : 0;
  if (table_dirty_) write_table(device);
  return uploads;
}

bool VirtualTexture::resident(uint32_t mip, uint32_t x, uint32_t y) const {
  if (mip >= lay_.mips || x >= lay_.pages_x[mip] || y >= lay_.pages_y[mip]) return false;
  return tile_of_page_[lay_.first[mip] + y * lay_.pages_x[mip] + x] != kNone;
}

void VirtualTexture::upload(gpu::Device& device, uint32_t page, uint32_t tile) {
  uint32_t mip = lay_.mips - 1;
  while (mip > 0 && lay_.first[mip] > page) --mip;
  const uint32_t local = page - lay_.first[mip];
  const uint32_t px = local % lay_.pages_x[mip], py = local / lay_.pages_x[mip];
  fill_(mip, px, py, scratch_.data());
  wgpu::TexelCopyTextureInfo dst{};
  dst.texture = atlas_;
  dst.origin = {(tile % desc_.atlas_tiles_x) * lay_.tile, (tile / desc_.atlas_tiles_x) * lay_.tile,
                0};
  wgpu::TexelCopyBufferLayout layout{};
  layout.bytesPerRow = lay_.tile * 4;
  layout.rowsPerImage = lay_.tile;
  const wgpu::Extent3D size{lay_.tile, lay_.tile, 1};
  device.queue.WriteTexture(&dst, scratch_.data(), scratch_.size(), &layout, &size);
  tile_of_page_[page] = tile;
  page_of_tile_[tile] = page;
  stats_.uploads++;
  stats_.resident = 0;
  for (const uint32_t p : page_of_tile_) stats_.resident += p != kNone ? 1 : 0;
  table_dirty_ = true;
}

void VirtualTexture::write_table(gpu::Device& device) {
  std::vector<uint32_t> above, here;
  for (uint32_t m = lay_.mips; m-- > 0;) {
    const uint32_t pxm = lay_.pages_x[m], pym = lay_.pages_y[m];
    here.assign(size_t{pxm} * pym, 0);
    for (uint32_t y = 0; y < pym; ++y) {
      for (uint32_t x = 0; x < pxm; ++x) {
        const uint32_t tile = tile_of_page_[lay_.first[m] + y * pxm + x];
        if (tile != kNone) {
          here[size_t{y} * pxm + x] =
              entry(tile % desc_.atlas_tiles_x, tile / desc_.atlas_tiles_x, m);
        } else if (m + 1 < lay_.mips) {  // the nearest ancestor that is in
          const uint32_t ux = std::min(x >> 1, lay_.pages_x[m + 1] - 1);
          const uint32_t uy = std::min(y >> 1, lay_.pages_y[m + 1] - 1);
          here[size_t{y} * pxm + x] = above[size_t{uy} * lay_.pages_x[m + 1] + ux];
        }
      }
    }
    wgpu::TexelCopyTextureInfo dst{};
    dst.texture = table_;
    dst.mipLevel = m;
    wgpu::TexelCopyBufferLayout layout{};
    layout.bytesPerRow = pxm * 4;
    layout.rowsPerImage = pym;
    const wgpu::Extent3D size{pxm, pym, 1};
    device.queue.WriteTexture(&dst, here.data(), here.size() * 4, &layout, &size);
    std::swap(above, here);
  }
  table_dirty_ = false;
}

}  // namespace ge::render
