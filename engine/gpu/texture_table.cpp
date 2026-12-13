// The table's slots handed out and taken back over Dawn's resource table.
//
// ge:summary Bindless texture table: slots over Dawn's resource table, the layout that uses it
// ge:keywords gpu bindless texture-table resource-table slot-allocator
// ge:skill gpu
// ge:test tests/gpu_texture_table_test.cpp
#include "gpu/texture_table.hpp"

#include <string>
#include <vector>

namespace ge::gpu {

#if defined(__EMSCRIPTEN__)
// The browser's WebGPU has no resource table: the table is never ready, as on a native device
// without the feature, and a pipeline layout is the plain one.
bool TextureTable::create(Device&, uint32_t, std::string_view, std::string* why) {
  taken_.clear();
  size_ = used_ = lowest_free_ = 0;
  if (why) *why = "Bindless textures are not in the browser's WebGPU.";
  return false;
}
uint32_t TextureTable::add(const wgpu::TextureView&) { return kNone; }
bool TextureTable::replace(uint32_t, const wgpu::TextureView&) { return false; }
bool TextureTable::drop(uint32_t) { return false; }
void TextureTable::set_on(const wgpu::RenderPassEncoder&) const {}
void TextureTable::set_on(const wgpu::ComputePassEncoder&) const {}

wgpu::PipelineLayout table_layout(Device& device, std::string_view label,
                                  std::initializer_list<wgpu::BindGroupLayout> groups) {
  std::vector<wgpu::BindGroupLayout> list(groups.begin(), groups.end());
  wgpu::PipelineLayoutDescriptor desc{};
  desc.label = wgpu::StringView(label.data(), label.size());
  desc.bindGroupLayoutCount = list.size();
  desc.bindGroupLayouts = list.data();
  return device.device.CreatePipelineLayout(&desc);
}
#else
bool TextureTable::create(Device& device, uint32_t size, std::string_view label, std::string* why) {
  table_ = nullptr;
  taken_.clear();
  size_ = used_ = lowest_free_ = 0;
  if (!device.features.has(Feature::resource_table)) {
    if (why) *why = "Bindless textures need a GPU driver with descriptor indexing.";
    return false;
  }
  wgpu::ResourceTableDescriptor desc{};
  desc.label = wgpu::StringView(label.data(), label.size());
  desc.size = size;
  table_ = device.device.CreateResourceTable(&desc);
  if (!table_) {
    if (why) *why = "The GPU driver refused a table of " + std::to_string(size) + " textures.";
    return false;
  }
  size_ = size;
  taken_.assign(size, 0);
  return true;
}

uint32_t TextureTable::add(const wgpu::TextureView& view) {
  if (!table_) return kNone;
  uint32_t slot = lowest_free_;
  while (slot < size_ && taken_[slot]) ++slot;
  if (slot >= size_) return kNone;
  wgpu::BindingResource resource{};
  resource.textureView = view;
  if (table_.Update(slot, &resource) != wgpu::Status::Success) return kNone;
  taken_[slot] = 1;
  ++used_;
  lowest_free_ = slot + 1;
  return slot;
}

bool TextureTable::replace(uint32_t slot, const wgpu::TextureView& view) {
  if (!table_ || slot >= size_ || !taken_[slot]) return false;
  // A slot in use is emptied first: an update writes only an empty slot.
  if (table_.Remove(slot) != wgpu::Status::Success) return false;
  wgpu::BindingResource resource{};
  resource.textureView = view;
  if (table_.Update(slot, &resource) == wgpu::Status::Success) return true;
  taken_[slot] = 0;
  --used_;
  if (slot < lowest_free_) lowest_free_ = slot;
  return false;
}

bool TextureTable::drop(uint32_t slot) {
  if (!table_ || slot >= size_ || !taken_[slot]) return false;
  table_.Remove(slot);
  taken_[slot] = 0;
  --used_;
  if (slot < lowest_free_) lowest_free_ = slot;
  return true;
}

void TextureTable::set_on(const wgpu::RenderPassEncoder& pass) const {
  if (table_) pass.SetResourceTable(table_);
}

void TextureTable::set_on(const wgpu::ComputePassEncoder& pass) const {
  if (table_) pass.SetResourceTable(table_);
}

wgpu::PipelineLayout table_layout(Device& device, std::string_view label,
                                  std::initializer_list<wgpu::BindGroupLayout> groups) {
  std::vector<wgpu::BindGroupLayout> list(groups.begin(), groups.end());
  wgpu::PipelineLayoutResourceTable uses{};
  uses.usesResourceTable = true;
  wgpu::PipelineLayoutDescriptor desc{};
  desc.nextInChain = &uses;
  desc.label = wgpu::StringView(label.data(), label.size());
  desc.bindGroupLayoutCount = list.size();
  desc.bindGroupLayouts = list.data();
  return device.device.CreatePipelineLayout(&desc);
}
#endif

}  // namespace ge::gpu
