// The native side path's Vulkan device, its compute half (M105j): compute pipelines from SPIR-V
// and their dispatches, submitted to the compute queue apart from the drawing one where the GPU has
// it (async compute) and to the drawing queue where not, each returned from at once with a ticket
// that a fence ends; storage buffers read back.
//
// ge:summary Native Vulkan side device: compute pipelines and async dispatches with tickets
// ge:keywords gpu native-side-path vulkan async-compute compute-queue compute_pipeline dispatch
// ge:keywords ticket fence read_buffer vulkan_side
// ge:skill gpu
// ge:test tests/gpu_vulkan_side_compute_test.cpp
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include "gpu/native/vulkan_side.hpp"
#include "gpu/native/vulkan_side_impl.hpp"

namespace ge::gpu {

#if defined(GE_GPU_NATIVE_VULKAN) && !defined(_WIN32) && !defined(__APPLE__)

namespace {

constexpr uint32_t kMaxBuffers = 8;
constexpr uint32_t kMaxInFlight = 32;  // dispatches between two quiet moments of the queue

// The dispatch's buffers in a set from the compute pool, which is reset whenever no dispatch is in
// flight (so no set still in use is freed).
bool bind(VulkanSide::Impl& m, const vk_side::Pipeline& p,
          std::span<const VulkanSide::BufferId> buffers, VkDescriptorSet* set) {
  if (m.compute_sets == VK_NULL_HANDLE) {
    const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, kMaxBuffers * kMaxInFlight};
    VkDescriptorPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool.maxSets = kMaxInFlight;
    pool.poolSizeCount = 1;
    pool.pPoolSizes = &size;
    if (m.vkCreateDescriptorPool(m.device, &pool, nullptr, &m.compute_sets) != VK_SUCCESS)
      return false;
  }
  if (m.in_flight == 0) m.vkResetDescriptorPool(m.device, m.compute_sets, 0);
  VkDescriptorSetAllocateInfo alloc{};
  alloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
  alloc.descriptorPool = m.compute_sets;
  alloc.descriptorSetCount = 1;
  alloc.pSetLayouts = &p.set_layout;
  if (m.vkAllocateDescriptorSets(m.device, &alloc, set) != VK_SUCCESS) return false;
  m.write_buffers(*set, buffers);
  return true;
}

}  // namespace

bool VulkanSide::async_compute() const { return impl_->async; }

VulkanSide::PipelineId VulkanSide::compute_pipeline(std::span<const uint32_t> code,
                                                    std::string* why, MeshInputs inputs) {
  Impl& m = *impl_;
  if (inputs.storage_buffers > kMaxBuffers || inputs.push_bytes > 128 ||
      inputs.push_bytes % 4 != 0) {
    *why = "A compute pipeline takes at most 8 storage buffers and 128 bytes of push constants.";
    return 0;
  }
  vk_side::Pipeline made;
  made.buffers = inputs.storage_buffers;
  made.push_bytes = inputs.push_bytes;
  VkDescriptorSetLayoutBinding bindings[kMaxBuffers]{};
  for (uint32_t b = 0; b < inputs.storage_buffers; ++b) {
    bindings[b].binding = b;
    bindings[b].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    bindings[b].descriptorCount = 1;
    bindings[b].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
  }
  VkDescriptorSetLayoutCreateInfo set{};
  set.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  set.bindingCount = inputs.storage_buffers;
  set.pBindings = bindings;
  const VkPushConstantRange push{VK_SHADER_STAGE_COMPUTE_BIT, 0, inputs.push_bytes};
  VkPipelineLayoutCreateInfo pl{};
  pl.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  pl.setLayoutCount = 1;
  pl.pSetLayouts = &made.set_layout;
  pl.pushConstantRangeCount = inputs.push_bytes > 0 ? 1 : 0;
  pl.pPushConstantRanges = &push;
  if (m.vkCreateDescriptorSetLayout(m.device, &set, nullptr, &made.set_layout) != VK_SUCCESS ||
      m.vkCreatePipelineLayout(m.device, &pl, nullptr, &made.layout) != VK_SUCCESS) {
    if (made.set_layout != VK_NULL_HANDLE)
      m.vkDestroyDescriptorSetLayout(m.device, made.set_layout, nullptr);
    *why = "The Vulkan side path could not make a pipeline layout.";
    return 0;
  }
  VkShaderModuleCreateInfo module_info{};
  module_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
  module_info.codeSize = code.size_bytes();
  module_info.pCode = code.data();
  VkShaderModule module = VK_NULL_HANDLE;
  m.vkCreateShaderModule(m.device, &module_info, nullptr, &module);
  VkComputePipelineCreateInfo info{};
  info.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
  info.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
  info.stage.module = module;
  info.stage.pName = "main";
  info.layout = made.layout;
  const bool ok =
      module != VK_NULL_HANDLE && m.vkCreateComputePipelines(m.device, VK_NULL_HANDLE, 1, &info,
                                                             nullptr, &made.pipeline) == VK_SUCCESS;
  if (module != VK_NULL_HANDLE) m.vkDestroyShaderModule(m.device, module, nullptr);
  if (!ok) {
    m.vkDestroyPipelineLayout(m.device, made.layout, nullptr);
    m.vkDestroyDescriptorSetLayout(m.device, made.set_layout, nullptr);
    *why = "The GPU's Vulkan driver refused the compute pipeline.";
    return 0;
  }
  m.pipelines.push_back(made);
  return static_cast<PipelineId>(m.pipelines.size());
}

VulkanSide::Ticket VulkanSide::dispatch(PipelineId pipeline, const uint32_t groups[3],
                                        std::string* why, std::span<const BufferId> buffers,
                                        std::span<const uint8_t> push) {
  Impl& m = *impl_;
  if (pipeline == 0 || pipeline > m.pipelines.size()) {
    *why = "That pipeline is not the side path's.";
    return 0;
  }
  const vk_side::Pipeline& p = m.pipelines[pipeline - 1];
  if (buffers.size() != p.buffers || push.size() != p.push_bytes) {
    *why = "The dispatch's buffers or push constants do not match the compute pipeline's.";
    return 0;
  }
  for (const BufferId b : buffers) {
    if (b == 0 || b > m.buffers.size()) {
      *why = "That buffer is not the side path's.";
      return 0;
    }
  }
  if (m.in_flight >= kMaxInFlight) {
    *why = "Too many side dispatches are in flight; wait on one first.";
    return 0;
  }
  VkDescriptorSet set = VK_NULL_HANDLE;
  if (!buffers.empty() && !bind(m, p, buffers, &set)) {
    *why = "The Vulkan side path could not bind the dispatch's buffers.";
    return 0;
  }
  Impl::Dispatch d;
  VkCommandBufferAllocateInfo alloc{};
  alloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  alloc.commandPool = m.compute_pool;
  alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  alloc.commandBufferCount = 1;
  VkFenceCreateInfo fence{};
  fence.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
  if (m.vkAllocateCommandBuffers(m.device, &alloc, &d.cb) != VK_SUCCESS ||
      m.vkCreateFence(m.device, &fence, nullptr, &d.fence) != VK_SUCCESS) {
    if (d.cb != VK_NULL_HANDLE) m.vkFreeCommandBuffers(m.device, m.compute_pool, 1, &d.cb);
    *why = "The Vulkan side path could not record a dispatch.";
    return 0;
  }
  VkCommandBufferBeginInfo begin{};
  begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  m.vkBeginCommandBuffer(d.cb, &begin);
  m.vkCmdBindPipeline(d.cb, VK_PIPELINE_BIND_POINT_COMPUTE, p.pipeline);
  if (set != VK_NULL_HANDLE) {
    m.vkCmdBindDescriptorSets(d.cb, VK_PIPELINE_BIND_POINT_COMPUTE, p.layout, 0, 1, &set, 0,
                              nullptr);
  }
  if (!push.empty()) {
    m.vkCmdPushConstants(d.cb, p.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0,
                         static_cast<uint32_t>(push.size()), push.data());
  }
  m.vkCmdDispatch(d.cb, groups[0], groups[1], groups[2]);
  // The shader's writes made visible to the host, which reads the buffers after the wait.
  VkMemoryBarrier visible{};
  visible.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
  visible.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
  visible.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
  m.vkCmdPipelineBarrier(d.cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0,
                         1, &visible, 0, nullptr, 0, nullptr);
  m.vkEndCommandBuffer(d.cb);
  VkSubmitInfo submit{};
  submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  submit.commandBufferCount = 1;
  submit.pCommandBuffers = &d.cb;
  if (m.vkQueueSubmit(m.compute_queue, 1, &submit, d.fence) != VK_SUCCESS) {
    m.vkDestroyFence(m.device, d.fence, nullptr);
    m.vkFreeCommandBuffers(m.device, m.compute_pool, 1, &d.cb);
    *why = "The Vulkan side path's compute queue failed (the device may be lost).";
    return 0;
  }
  m.dispatches.push_back(d);
  ++m.in_flight;
  return static_cast<Ticket>(m.dispatches.size());
}

bool VulkanSide::finish(Ticket ticket, std::string* why) {
  Impl& m = *impl_;
  if (ticket == 0 || ticket > m.dispatches.size()) {
    *why = "That ticket is not one of the side path's dispatches.";
    return false;
  }
  Impl::Dispatch& d = m.dispatches[ticket - 1];
  if (d.fence == VK_NULL_HANDLE) return true;  // waited on before
  const bool ok = m.vkWaitForFences(m.device, 1, &d.fence, VK_TRUE, UINT64_MAX) == VK_SUCCESS;
  m.vkDestroyFence(m.device, d.fence, nullptr);
  m.vkFreeCommandBuffers(m.device, m.compute_pool, 1, &d.cb);
  d = {};
  --m.in_flight;
  if (!ok) *why = "The side dispatch never ended (the device may be lost).";
  return ok;
}

bool VulkanSide::read_buffer(BufferId buffer, std::vector<uint8_t>* bytes, std::string* why) {
  Impl& m = *impl_;
  if (buffer == 0 || buffer > m.buffers.size()) {
    *why = "That buffer is not the side path's.";
    return false;
  }
  const vk_side::Buffer& b = m.buffers[buffer - 1];
  void* mapped = nullptr;
  if (m.vkMapMemory(m.device, b.memory, 0, b.size, 0, &mapped) != VK_SUCCESS) {
    *why = "The side path could not map its buffer.";
    return false;
  }
  bytes->resize(b.size);
  std::memcpy(bytes->data(), mapped, b.size);
  m.vkUnmapMemory(m.device, b.memory);
  return true;
}

#else

bool VulkanSide::async_compute() const { return false; }
VulkanSide::PipelineId VulkanSide::compute_pipeline(std::span<const uint32_t>, std::string* why,
                                                    MeshInputs) {
  *why = "This build has no Vulkan side path.";
  return 0;
}
VulkanSide::Ticket VulkanSide::dispatch(PipelineId, const uint32_t*, std::string* why,
                                        std::span<const BufferId>, std::span<const uint8_t>) {
  *why = "This build has no Vulkan side path.";
  return 0;
}
bool VulkanSide::finish(Ticket, std::string* why) {
  *why = "This build has no Vulkan side path.";
  return false;
}
bool VulkanSide::read_buffer(BufferId, std::vector<uint8_t>*, std::string* why) {
  *why = "This build has no Vulkan side path.";
  return false;
}

#endif

}  // namespace ge::gpu
