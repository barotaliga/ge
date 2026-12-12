// VIRTUAL TEXTURES (M105h; docs/rendering.md § Virtual textures): a texture far larger than the
// GPU holds, read through a page table into an atlas of the pages in memory, streamed by what the
// frame read. Any adapter runs it, the software one included: it is plain WGSL (a uint texture
// for the table, a float atlas, a storage buffer the fragments mark).
//
// The virtual texture is cut into pages of `page` texels a side at every mip, down to the mip that
// is one page. The atlas holds `atlas_tiles_x` x `atlas_tiles_y` tiles, each a page and a border
// of `border` texels of its neighbours (so the bilinear read never leaves the tile). The last mip's
// page is always in. A material's shader holds `wgsl(group)` and calls `vt_sample(uv)`.
//
// A frame: `begin` (the feedback cleared, before the passes that read), the passes, `end` (the
// feedback copied out, after them), the submit, `after_submit` (its map started). `update` (next
// frame, before the passes) takes every feedback read back since, streams in up to `max_uploads`
// pages it names that are not in, coarse mips first (each filled by the `Fill` the game gave:
// the texture cache's pages, a procedural recipe, an image's mips), evicts the pages read longest
// ago to make room, and writes the page table again where it changed: an entry not in points at
// its nearest ancestor that is. A frame never waits for its feedback; with every readback in
// flight a frame's is dropped (counted).
//
// ge:summary Virtual textures: a page table, an atlas of resident pages, feedback and streaming
// ge:keywords virtual-texture page-table atlas feedback streaming residency lru mip page border
// ge:keywords vt_sample vt_fill vt_image vt_layout megatexture sparse-texture
// ge:skill render gpu
// ge:test tests/render_virtual_texture_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"

namespace ge::render {

struct VirtualTextureDesc {
  uint32_t width = 0, height = 0;  // mip 0, texels: `page` times a power of two each way
  uint32_t page = 128;             // a page's texels a side
  uint32_t border = 4;             // the texels of its neighbours round each page in its tile
  uint32_t atlas_tiles_x = 16, atlas_tiles_y = 16;  // at most 1024 each way
  float lod_bias = 0.0f;                            // added to the mip each read asks
  bool wrap = false;                                // the uv repeats (else clamped to the edge)
  // The pages hold sRGB-encoded colour: the atlas is RGBA8 sRGB, so a read returns linear colour.
  bool srgb = false;
};

// Where every page sits: the mips, each mip's pages and where its feedback bits start.
struct VtLayout {
  uint32_t mips = 0;
  std::vector<uint32_t> pages_x, pages_y, first;  // per mip; first: its first page's number
  uint32_t pages = 0;                             // every mip's pages
  uint32_t tile = 0;                              // page + 2 border
};
// The layout of `desc`; mips 0 with `why` the reason where the desc is refused (a size not a
// power of two pages, more than 16 mips, an atlas past 1024 tiles a side or under 2 tiles).
VtLayout vt_layout(const VirtualTextureDesc& desc, std::string* why = nullptr);

// Fills one page's tile: `tile` x `tile` RGBA8 texels, row-major, the page and its border (texels
// past the mip's edge clamped to it, or wrapped where the texture repeats).
using VtFill = std::function<void(uint32_t mip, uint32_t px, uint32_t py, uint8_t* rgba)>;

// An RGBA8 image and its mips (each the 2x2 mean of the one above), for `vt_fill`.
struct VtImage {
  uint32_t width = 0, height = 0;
  std::vector<std::vector<uint8_t>> mips;
};
VtImage vt_image(uint32_t width, uint32_t height, std::vector<uint8_t> rgba);
// The pages of `image`, cut as `desc` cuts them.
VtFill vt_fill(std::shared_ptr<const VtImage> image, const VirtualTextureDesc& desc);

class VirtualTexture {
 public:
  // Made on `device`, the last mip's page filled; false with `why` where the desc is refused.
  bool create(gpu::Device& device, const VirtualTextureDesc& desc, VtFill fill,
              std::string_view label, std::string* why = nullptr);
  bool ready() const { return static_cast<bool>(group_); }

  // The shader text, its bindings at `group`, and what a pipeline layout takes there. With
  // `debug_view` the text also holds `vt_view_vs` and `vt_view_fs`: a window of the texture over
  // the whole target, its uv0 and uv1 (two vec2f) in a uniform at group 0, binding 0.
  std::string wgsl(uint32_t group, bool debug_view = false) const;
  const wgpu::BindGroupLayout& layout() const { return layout_; }
  const wgpu::BindGroup& group() const { return group_; }

  void begin(wgpu::CommandEncoder& encoder);                     // feedback cleared
  void end(gpu::Device& device, wgpu::CommandEncoder& encoder);  // feedback copied out
  void after_submit(gpu::Device& device);                        // its map started
  // Every feedback back since, read; up to `max_uploads` pages streamed in. Returns the pages
  // streamed. Never blocks.
  int update(gpu::Device& device, int max_uploads);
  // Labs and tests: block until every feedback in flight is back.
  void wait_feedback(gpu::Device& device);

  struct Stats {
    uint32_t resident = 0;   // pages in the atlas
    uint32_t requested = 0;  // pages the last feedback read asked
    uint32_t missing = 0;    // of those, pages not in after the last update
    int64_t uploads = 0, evictions = 0, dropped = 0;  // feedback dropped with every slot busy
  };
  const Stats& stats() const { return stats_; }
  const VtLayout& layout_of() const { return lay_; }
  // Whether page (mip, x, y) is in the atlas.
  bool resident(uint32_t mip, uint32_t x, uint32_t y) const;

 private:
  struct Slot {
    wgpu::Buffer buffer;
    wgpu::Future future{};
    int state = 0;  // 0 free, 1 copied, 2 mapping, 3 mapped, 4 failed
  };
  void upload(gpu::Device& device, uint32_t page, uint32_t tile);
  void write_table(gpu::Device& device);
  void read_slot(Slot& s);

  VirtualTextureDesc desc_;
  VtLayout lay_;
  VtFill fill_;
  wgpu::BindGroupLayout layout_;
  wgpu::BindGroup group_;
  wgpu::Buffer params_, feedback_;
  wgpu::Texture table_, atlas_;
  wgpu::Sampler sampler_;
  // Shared with a pending map's callback, which may run after the texture is gone (a frame's
  // readback still in flight when it is destroyed or made again).
  std::vector<std::shared_ptr<Slot>> slots_;
  size_t next_slot_ = 0;
  uint64_t feedback_bytes_ = 0;

  std::vector<uint32_t> tile_of_page_;  // kNone where not in
  std::vector<uint32_t> page_of_tile_;  // kNone where free
  std::vector<uint64_t> used_at_;       // per tile: the update that last saw it read
  std::vector<uint32_t> wanted_;        // the pages the latest feedback asked
  std::vector<uint8_t> asked_;          // per page: in wanted_
  std::vector<uint8_t> scratch_;
  uint64_t tick_ = 0;
  bool table_dirty_ = true;
  Stats stats_;
};

}  // namespace ge::render
