// THE BINDLESS TEXTURE TABLE (M105g; docs/rendering.md § Bindless): every texture a frame may
// sample in one table a shader indexes (`getResource<texture_2d<f32>>(i)` under
// `enable chromium_experimental_resource_table;`), so a draw names its material's textures by
// number instead of by a bind group of its own, and many materials draw in one call.
//
// It stands on the device's `resource-table` tier (Dawn's experimental sampling resource table:
// Vulkan with descriptor indexing, Direct3D 12 through DXC, Metal). Where the tier is missing,
// `create` returns false with the reason, and a pass keeps its bind group per material
// (`r_bindless 0`'s path, which every pass keeps). A pipeline that indexes the table is made on a
// layout from `table_layout`, which takes one bind group slot (three are left), and its pass sets
// the table before it draws (`set_on`).
//
// Slots are handed out and taken back here: `add` gives the lowest free slot, `drop` frees it,
// `replace` swaps what a slot holds (a texture streamed in at a higher mip, M105h). A slot never
// filled, or freed, reads as the shader's synthesized default (black, alpha 0): a draw tests
// `hasResource` where a missing texture must look like something else.
//
// ge:summary Bindless texture table: one resource table of textures a shader indexes by slot
// ge:keywords gpu bindless texture-table resource-table getresource hasresource descriptor-indexing
// ge:keywords r_bindless slot-allocator pipeline-layout set_on table_layout
// ge:skill gpu
// ge:test tests/gpu_texture_table_test.cpp
#pragma once

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"

namespace ge::gpu {

class TextureTable {
 public:
  // A table of `size` slots on `device`; false (with `why` the reason a player reads) where the
  // device has no resource table.
  bool create(Device& device, uint32_t size, std::string_view label, std::string* why = nullptr);
#if defined(__EMSCRIPTEN__)
  bool ready() const { return false; }  // the browser's WebGPU has no resource table
#else
  bool ready() const { return static_cast<bool>(table_); }
#endif
  uint32_t size() const { return size_; }
  uint32_t used() const { return used_; }

  // The lowest free slot now holding `view` (a texture made with TextureBinding usage); kNone when
  // the table is full or not ready.
  static constexpr uint32_t kNone = 0xffffffffu;
  uint32_t add(const wgpu::TextureView& view);
  // What `slot` holds swapped for `view`; false for a slot not in use.
  bool replace(uint32_t slot, const wgpu::TextureView& view);
  // `slot` emptied and free again; false for a slot not in use.
  bool drop(uint32_t slot);

  void set_on(const wgpu::RenderPassEncoder& pass) const;
  void set_on(const wgpu::ComputePassEncoder& pass) const;

 private:
#if !defined(__EMSCRIPTEN__)
  wgpu::ResourceTable table_;
#endif
  std::vector<uint8_t> taken_;
  uint32_t size_ = 0, used_ = 0, lowest_free_ = 0;
};

// A pipeline layout whose pipelines may index a table: `groups` (at most three) and the table's.
wgpu::PipelineLayout table_layout(Device& device, std::string_view label,
                                  std::initializer_list<wgpu::BindGroupLayout> groups);

}  // namespace ge::gpu
