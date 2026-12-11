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
constexpr uint32_t kMaxImages = 4;
constexpr uint32_t kMaxInFlight = 32;  // dispatches between two quiet moments of the queue

// A compute image's view for the dispatches that write it, made at its first dispatch.
VkImageView storage_view(VulkanSide::Impl& m, vk_side::Image& im) {
  if (im.storage_view != VK_NULL_HANDLE) return im.storage_view;
  VkImageViewCreateInfo vi{};
  vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  vi.image = im.image;
  vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
  vi.format = VK_FORMAT_R8G8B8A8_UNORM;
  vi.subresourceRange = vk_side::kWhole;
  if (m.vkCreateImageView(m.device, &vi, nullptr, &im.storage_view) != VK_SUCCESS)
    im.storage_view = VK_NULL_HANDLE;
  return im.storage_view;
}

// The dispatch's buffers and images in a set from the compute pool, which is reset whenever no
// dispatch is in flight (so no set still in use is freed).
bool bind(VulkanSide::Impl& m, const vk_side::Pipeline& p,
          std::span<const VulkanSide::BufferId> buffers,
          std::span<const VulkanSide::ImageId> images, VkDescriptorSet* set) {
  if (m.compute_sets == VK_NULL_HANDLE) {
    const VkDescriptorPoolSize sizes[3] = {
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, kMaxBuffers * kMaxInFlight},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, kMaxBuffers * kMaxInFlight},
        {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, kMaxImages * kMaxInFlight}};
    VkDescriptorPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool.maxSets = kMaxInFlight;
    pool.poolSizeCount = 3;
    pool.pPoolSizes = sizes;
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
  m.write_buffers(*set, buffers, p.uniform_mask);
  VkDescriptorImageInfo infos[kMaxImages]{};
  VkWriteDescriptorSet writes[kMaxImages]{};
  for (size_t i = 0; i < images.size(); ++i) {
    const VkImageView view = storage_view(m, *m.get(images[i]));
    if (view == VK_NULL_HANDLE) return false;
    infos[i] = {VK_NULL_HANDLE, view, VK_IMAGE_LAYOUT_GENERAL};
    writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[i].dstSet = *set;
    writes[i].dstBinding = p.buffers + static_cast<uint32_t>(i);
    writes[i].descriptorCount = 1;
    writes[i].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    writes[i].pImageInfo = &infos[i];
  }
  m.vkUpdateDescriptorSets(m.device, static_cast<uint32_t>(images.size()), writes, 0, nullptr);
  return true;
}

// Why a dispatch may not write this image ("" when it may).
const char* refuse_image(vk_side::Image* im) {
  if (im == nullptr) return "That image is not the side path's.";
  if (!im->storage) return "That image was not made for compute (SideImageUse::compute).";
  if (im->handed_over)
    return "Dawn holds that image now; give it back before a dispatch writes it.";
  if (im->from_dawn) return "Dawn gave that image back; clear it on the side before a dispatch.";
  return "";
}

}  // namespace

bool VulkanSide::async_compute() const { return impl_->async; }

VulkanSide::PipelineId VulkanSide::compute_pipeline(std::span<const uint32_t> code,
                                                    std::string* why, MeshInputs inputs,
                                                    const char* entry) {
  Impl& m = *impl_;
  if (inputs.storage_buffers > kMaxBuffers || inputs.storage_images > kMaxImages ||
      inputs.push_bytes > 128 || inputs.push_bytes % 4 != 0) {
    *why =
        "A compute pipeline takes at most 8 storage buffers, 4 storage images and 128 bytes of "
        "push "
        "constants.";
    return 0;
  }
  vk_side::Pipeline made;
  made.buffers = inputs.storage_buffers;
  made.images = inputs.storage_images;
  made.uniform_mask = inputs.uniform_mask;
  made.push_bytes = inputs.push_bytes;
  const uint32_t count = inputs.storage_buffers + inputs.storage_images;
  VkDescriptorSetLayoutBinding bindings[kMaxBuffers + kMaxImages]{};
  for (uint32_t b = 0; b < count; ++b) {
    bindings[b].binding = b;
    VkDescriptorType type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    if (b < inputs.storage_buffers) {
      type = (inputs.uniform_mask >> b) & 1u ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER
                                             : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    }
    bindings[b].descriptorType = type;
    bindings[b].descriptorCount = 1;
    bindings[b].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
  }
  VkDescriptorSetLayoutCreateInfo set{};
  set.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  set.bindingCount = count;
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
  info.stage.pName = entry;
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
                                        std::span<const uint8_t> push,
                                        std::span<const ImageId> images) {
  Impl& m = *impl_;
  if (pipeline == 0 || pipeline > m.pipelines.size()) {
    *why = "That pipeline is not the side path's.";
    return 0;
  }
  const vk_side::Pipeline& p = m.pipelines[pipeline - 1];
  if (buffers.size() != p.buffers || images.size() != p.images || push.size() != p.push_bytes) {
    *why = "The dispatch's buffers, images or push constants do not match the compute pipeline's.";
    return 0;
  }
  for (const BufferId b : buffers) {
    if (b == 0 || b > m.buffers.size()) {
      *why = "That buffer is not the side path's.";
      return 0;
    }
  }
  for (const ImageId i : images) {
    const char* refused = refuse_image(m.get(i));
    if (*refused != '\0') {
      *why = refused;
      return 0;
    }
  }
  if (m.in_flight >= kMaxInFlight) {
    *why = "Too many side dispatches are in flight; wait on one first.";
    return 0;
  }
  VkDescriptorSet set = VK_NULL_HANDLE;
  if ((!buffers.empty() || !images.empty()) && !bind(m, p, buffers, images, &set)) {
    *why = "The Vulkan side path could not bind the dispatch's buffers and images.";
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
  // Each image in the layout storage writes take; what drew it last ended before (`run` waits).
  for (const ImageId i : images) {
    m.barrier(d.cb, *m.get(i), VK_IMAGE_LAYOUT_GENERAL, 0, VK_ACCESS_SHADER_WRITE_BIT,
              VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
  }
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
  // The shader's writes made visible to the host, which reads the buffers after the wait, and
  // available to the copies and draws that read the images after it.
  VkMemoryBarrier visible{};
  visible.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
  visible.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
  visible.dstAccessMask = VK_ACCESS_HOST_READ_BIT | VK_ACCESS_MEMORY_READ_BIT;
  m.vkCmdPipelineBarrier(d.cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
                         VK_PIPELINE_STAGE_HOST_BIT | VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 1,
                         &visible, 0, nullptr, 0, nullptr);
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

bool VulkanSide::write_buffer(BufferId buffer, std::span<const uint8_t> bytes, std::string* why) {
  Impl& m = *impl_;
  if (buffer == 0 || buffer > m.buffers.size() || bytes.size() > m.buffers[buffer - 1].size) {
    *why = "That buffer is not the side path's, or the bytes do not fit it.";
    return false;
  }
  const vk_side::Buffer& b = m.buffers[buffer - 1];
  void* mapped = nullptr;
  if (m.vkMapMemory(m.device, b.memory, 0, b.size, 0, &mapped) != VK_SUCCESS) {
    *why = "The side path could not map its buffer.";
    return false;
  }
  if (!bytes.empty()) std::memcpy(mapped, bytes.data(), bytes.size());
  m.vkUnmapMemory(m.device, b.memory);
  return true;
}

#else

bool VulkanSide::async_compute() const { return false; }
VulkanSide::PipelineId VulkanSide::compute_pipeline(std::span<const uint32_t>, std::string* why,
                                                    MeshInputs, const char*) {
  *why = "This build has no Vulkan side path.";
  return 0;
}
VulkanSide::Ticket VulkanSide::dispatch(PipelineId, const uint32_t*, std::string* why,
                                        std::span<const BufferId>, std::span<const uint8_t>,
                                        std::span<const ImageId>) {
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
bool VulkanSide::write_buffer(BufferId, std::span<const uint8_t>, std::string* why) {
  *why = "This build has no Vulkan side path.";
  return false;
}

#endif

}  // namespace ge::gpu
