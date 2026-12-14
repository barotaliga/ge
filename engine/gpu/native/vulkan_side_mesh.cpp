// The native side path's Vulkan device, its mesh half: the colour pass (and the one with depth),
// mesh-shader pipelines from SPIR-V and their draws into a side image.
//
// ge:summary Native Vulkan side device: mesh-shader pipelines and their draws into side images
// ge:keywords gpu native-side-path vulkan mesh-shaders mesh_pipeline draw_mesh vulkan_side
// ge:skill gpu
// ge:test tests/gpu_vulkan_side_test.cpp
#include <cstring>
#include <span>
#include <string>
#include <vector>

#include "gpu/native/vulkan_side.hpp"
#include "gpu/native/vulkan_side_impl.hpp"

namespace ge::gpu {

#if defined(GE_GPU_NATIVE_VULKAN) && !defined(_WIN32) && !defined(__APPLE__)

using vk_side::Image;
using vk_side::kWhole;

namespace {

constexpr uint32_t kMaxBuffers = 8;

// The draw's buffers written into a descriptor set from the pool (reset first: every draw waits
// for the queue to go idle, so no earlier set is still in use).
bool bind_buffers(VulkanSide::Impl& m, const vk_side::Pipeline& p,
                  std::span<const VulkanSide::BufferId> buffers, VkDescriptorSet* set) {
  if (m.descriptors == VK_NULL_HANDLE) {
    const VkDescriptorPoolSize size{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, kMaxBuffers};
    VkDescriptorPoolCreateInfo pool{};
    pool.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pool.maxSets = 1;
    pool.poolSizeCount = 1;
    pool.pPoolSizes = &size;
    if (m.vkCreateDescriptorPool(m.device, &pool, nullptr, &m.descriptors) != VK_SUCCESS)
      return false;
  }
  m.vkResetDescriptorPool(m.device, m.descriptors, 0);
  VkDescriptorSetAllocateInfo alloc{};
  alloc.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
  alloc.descriptorPool = m.descriptors;
  alloc.descriptorSetCount = 1;
  alloc.pSetLayouts = &p.set_layout;
  if (m.vkAllocateDescriptorSets(m.device, &alloc, set) != VK_SUCCESS) return false;
  m.write_buffers(*set, buffers);
  return true;
}

// The pass with depth: the RGBA8 colour, the R32F depth written out (both kept, drawn over in the
// layout their barriers leave them in) and the D32F depth tested (cleared, never kept).
bool make_depth_pass(VulkanSide::Impl& m) {
  if (m.depth_pass != VK_NULL_HANDLE) return true;
  VkAttachmentDescription a[3]{};
  for (VkAttachmentDescription& d : a) {
    d.samples = VK_SAMPLE_COUNT_1_BIT;
    d.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    d.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    d.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    d.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    d.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    d.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  }
  a[0].format = VK_FORMAT_R8G8B8A8_UNORM;
  a[1].format = vk_side::kDepthOutFormat;
  a[2].format = vk_side::kDepthFormat;
  a[2].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
  a[2].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  a[2].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
  const VkAttachmentReference colours[2] = {{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},
                                            {1, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}};
  const VkAttachmentReference depth{2, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
  VkSubpassDescription sub{};
  sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
  sub.colorAttachmentCount = 2;
  sub.pColorAttachments = colours;
  sub.pDepthStencilAttachment = &depth;
  // The last draw's depth tests finished before this one clears the same depth image.
  VkSubpassDependency after{};
  after.srcSubpass = VK_SUBPASS_EXTERNAL;
  after.dstSubpass = 0;
  after.srcStageMask =
      VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
  after.dstStageMask = after.srcStageMask;
  after.srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
  after.dstAccessMask =
      VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
  VkRenderPassCreateInfo rp{};
  rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
  rp.attachmentCount = 3;
  rp.pAttachments = a;
  rp.subpassCount = 1;
  rp.pSubpasses = &sub;
  rp.dependencyCount = 1;
  rp.pDependencies = &after;
  return m.vkCreateRenderPass(m.device, &rp, nullptr, &m.depth_pass) == VK_SUCCESS;
}

// The D32F depth a pass with depth tests against, made again when the draw's size changes.
bool depth_target(VulkanSide::Impl& m, uint32_t width, uint32_t height) {
  vk_side::DepthTarget& t = m.depth_target;
  if (t.view != VK_NULL_HANDLE && t.width == width && t.height == height) return true;
  if (t.view != VK_NULL_HANDLE) m.vkDestroyImageView(m.device, t.view, nullptr);
  if (t.image != VK_NULL_HANDLE) m.vkDestroyImage(m.device, t.image, nullptr);
  if (t.memory != VK_NULL_HANDLE) m.vkFreeMemory(m.device, t.memory, nullptr);
  t = {};
  VkImageCreateInfo ic{};
  ic.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  ic.imageType = VK_IMAGE_TYPE_2D;
  ic.format = vk_side::kDepthFormat;
  ic.extent = {width, height, 1};
  ic.mipLevels = 1;
  ic.arrayLayers = 1;
  ic.samples = VK_SAMPLE_COUNT_1_BIT;
  ic.tiling = VK_IMAGE_TILING_OPTIMAL;
  ic.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
  ic.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  if (m.vkCreateImage(m.device, &ic, nullptr, &t.image) != VK_SUCCESS) return false;
  VkMemoryRequirements req{};
  m.vkGetImageMemoryRequirements(m.device, t.image, &req);
  const int type = m.find_memory(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  VkMemoryAllocateInfo ma{};
  ma.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
  ma.allocationSize = req.size;
  ma.memoryTypeIndex = static_cast<uint32_t>(type);
  VkImageViewCreateInfo vi{};
  vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  vi.image = t.image;
  vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
  vi.format = vk_side::kDepthFormat;
  vi.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 1};
  if (type < 0 || m.vkAllocateMemory(m.device, &ma, nullptr, &t.memory) != VK_SUCCESS ||
      m.vkBindImageMemory(m.device, t.image, t.memory, 0) != VK_SUCCESS ||
      m.vkCreateImageView(m.device, &vi, nullptr, &t.view) != VK_SUCCESS) {
    return false;
  }
  t.width = width;
  t.height = height;
  return true;
}

}  // namespace

VulkanSide::BufferId VulkanSide::make_buffer(std::span<const uint8_t> bytes, std::string* why) {
  Impl& m = *impl_;
  vk_side::Buffer b;
  b.size = bytes.empty() ? 4 : bytes.size();
  VkBufferCreateInfo bc{};
  bc.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
  bc.size = b.size;
  bc.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
  // With a compute queue apart, both queues use the buffer without handing it over.
  const uint32_t families[2] = {m.family, m.compute_family};
  bc.sharingMode = m.async ? VK_SHARING_MODE_CONCURRENT : VK_SHARING_MODE_EXCLUSIVE;
  bc.queueFamilyIndexCount = m.async ? 2 : 0;
  bc.pQueueFamilyIndices = families;
  if (m.vkCreateBuffer(m.device, &bc, nullptr, &b.buffer) != VK_SUCCESS) {
    *why = "The Vulkan side path could not make a buffer.";
    return 0;
  }
  VkMemoryRequirements req{};
  m.vkGetBufferMemoryRequirements(m.device, b.buffer, &req);
  const int type = m.find_memory(req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                         VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
  VkMemoryAllocateInfo ma{};
  ma.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
  ma.allocationSize = req.size;
  ma.memoryTypeIndex = static_cast<uint32_t>(type);
  void* mapped = nullptr;
  if (type < 0 || m.vkAllocateMemory(m.device, &ma, nullptr, &b.memory) != VK_SUCCESS ||
      m.vkBindBufferMemory(m.device, b.buffer, b.memory, 0) != VK_SUCCESS ||
      m.vkMapMemory(m.device, b.memory, 0, b.size, 0, &mapped) != VK_SUCCESS) {
    m.vkDestroyBuffer(m.device, b.buffer, nullptr);
    if (b.memory != VK_NULL_HANDLE) m.vkFreeMemory(m.device, b.memory, nullptr);
    *why = "The GPU has no memory for the side path's buffer.";
    return 0;
  }
  if (!bytes.empty()) std::memcpy(mapped, bytes.data(), bytes.size());
  m.vkUnmapMemory(m.device, b.memory);
  m.buffers.push_back(b);
  return static_cast<BufferId>(m.buffers.size());
}

VulkanSide::PipelineId VulkanSide::mesh_pipeline(std::span<const uint32_t> mesh,
                                                 std::span<const uint32_t> fragment,
                                                 std::string* why, MeshInputs inputs) {
  Impl& m = *impl_;
  if (!m.caps.mesh_shaders || m.vkCmdDrawMeshTasksEXT == nullptr) {
    *why = "This GPU has no mesh shaders.";
    return 0;
  }
  if (inputs.storage_buffers > kMaxBuffers || inputs.push_bytes > 128 ||
      inputs.push_bytes % 4 != 0) {
    *why = "A mesh pipeline takes at most 8 storage buffers and 128 bytes of push constants.";
    return 0;
  }
  const uint32_t r = inputs.shading_rate;
  if (r != 1 && r != 2 && r != 4) {
    *why = "A shading rate is 1, 2 or 4 pixels a side.";
    return 0;
  }
  if (r > 1 && !m.caps.vrs_draw) {
    *why = "This GPU cannot shade coarser than a pixel per draw.";
    return 0;
  }
  if (m.pass == VK_NULL_HANDLE) {
    VkAttachmentDescription colour{};
    colour.format = VK_FORMAT_R8G8B8A8_UNORM;
    colour.samples = VK_SAMPLE_COUNT_1_BIT;
    colour.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colour.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colour.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colour.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colour.initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    colour.finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    const VkAttachmentReference ref{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &ref;
    VkRenderPassCreateInfo rp{};
    rp.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rp.attachmentCount = 1;
    rp.pAttachments = &colour;
    rp.subpassCount = 1;
    rp.pSubpasses = &sub;
    if (m.vkCreateRenderPass(m.device, &rp, nullptr, &m.pass) != VK_SUCCESS) {
      *why = "The Vulkan side path could not make its colour pass.";
      return 0;
    }
  }
  if (inputs.depth && !make_depth_pass(m)) {
    *why = "The Vulkan side path could not make its pass with depth.";
    return 0;
  }
  // The layout: the storage buffers at set 0 and the mesh stage's push constants.
  vk_side::Pipeline made;
  made.depth = inputs.depth;
  made.buffers = inputs.storage_buffers;
  made.push_bytes = inputs.push_bytes;
  VkDescriptorSetLayoutBinding bindings[kMaxBuffers]{};
  for (uint32_t b = 0; b < inputs.storage_buffers; ++b) {
    bindings[b].binding = b;
    bindings[b].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    bindings[b].descriptorCount = 1;
    bindings[b].stageFlags = VK_SHADER_STAGE_MESH_BIT_EXT | VK_SHADER_STAGE_FRAGMENT_BIT;
  }
  VkDescriptorSetLayoutCreateInfo set{};
  set.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  set.bindingCount = inputs.storage_buffers;
  set.pBindings = bindings;
  const VkPushConstantRange push{VK_SHADER_STAGE_MESH_BIT_EXT, 0, inputs.push_bytes};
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
  const auto module = [&](std::span<const uint32_t> code) {
    VkShaderModuleCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    info.codeSize = code.size_bytes();
    info.pCode = code.data();
    VkShaderModule out = VK_NULL_HANDLE;
    m.vkCreateShaderModule(m.device, &info, nullptr, &out);
    return out;
  };
  const VkShaderModule mesh_module = module(mesh);
  const VkShaderModule frag_module = module(fragment);
  VkPipelineShaderStageCreateInfo stages[2]{};
  stages[0].sType = stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  stages[0].stage = VK_SHADER_STAGE_MESH_BIT_EXT;
  stages[0].module = mesh_module;
  stages[0].pName = "main";
  stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
  stages[1].module = frag_module;
  stages[1].pName = "main";
  VkPipelineViewportStateCreateInfo viewport{};
  viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
  viewport.viewportCount = 1;
  viewport.scissorCount = 1;
  VkPipelineRasterizationStateCreateInfo raster{};
  raster.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
  raster.polygonMode = VK_POLYGON_MODE_FILL;
  raster.cullMode = VK_CULL_MODE_NONE;
  raster.lineWidth = 1.0f;
  VkPipelineMultisampleStateCreateInfo samples{};
  samples.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
  samples.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
  VkPipelineColorBlendAttachmentState blend_targets[2]{};
  for (VkPipelineColorBlendAttachmentState& t : blend_targets) {
    t.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                       VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
  }
  VkPipelineColorBlendStateCreateInfo blend{};
  blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
  blend.attachmentCount = inputs.depth ? 2 : 1;
  blend.pAttachments = blend_targets;
  // The nearest fragment wins and its depth is kept (the far plane is 1).
  VkPipelineDepthStencilStateCreateInfo depth{};
  depth.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
  depth.depthTestEnable = VK_TRUE;
  depth.depthWriteEnable = VK_TRUE;
  depth.depthCompareOp = VK_COMPARE_OP_LESS;
  const VkDynamicState dynamic_states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo dynamic{};
  dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
  dynamic.dynamicStateCount = 2;
  dynamic.pDynamicStates = dynamic_states;
  VkGraphicsPipelineCreateInfo info{};
  info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
  info.stageCount = 2;
  info.pStages = stages;
  info.pViewportState = &viewport;
  info.pRasterizationState = &raster;
  info.pMultisampleState = &samples;
  info.pColorBlendState = &blend;
  info.pDepthStencilState = inputs.depth ? &depth : nullptr;
  info.pDynamicState = &dynamic;
  info.layout = made.layout;
  info.renderPass = inputs.depth ? m.depth_pass : m.pass;
  // A coarser rate for every fragment the pipeline shades; the primitive's and the image's rates
  // are kept out (KEEP), so the draw's rate is the one.
  VkPipelineFragmentShadingRateStateCreateInfoKHR rate{};
  rate.sType = VK_STRUCTURE_TYPE_PIPELINE_FRAGMENT_SHADING_RATE_STATE_CREATE_INFO_KHR;
  rate.fragmentSize = {r, r};
  rate.combinerOps[0] = VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR;
  rate.combinerOps[1] = VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR;
  if (r > 1) info.pNext = &rate;
  const bool ok = mesh_module != VK_NULL_HANDLE && frag_module != VK_NULL_HANDLE &&
                  m.vkCreateGraphicsPipelines(m.device, VK_NULL_HANDLE, 1, &info, nullptr,
                                              &made.pipeline) == VK_SUCCESS;
  m.vkDestroyShaderModule(m.device, mesh_module, nullptr);
  m.vkDestroyShaderModule(m.device, frag_module, nullptr);
  if (!ok) {
    m.vkDestroyPipelineLayout(m.device, made.layout, nullptr);
    m.vkDestroyDescriptorSetLayout(m.device, made.set_layout, nullptr);
    *why = "The GPU's Vulkan driver refused the mesh pipeline.";
    return 0;
  }
  m.pipelines.push_back(made);
  return static_cast<PipelineId>(m.pipelines.size());
}

bool VulkanSide::draw_mesh(ImageId id, PipelineId pipeline, uint32_t groups,
                           const float clear_rgba[4], std::string* why,
                           std::span<const BufferId> buffers, std::span<const uint8_t> push,
                           ImageId depth_id) {
  Impl& m = *impl_;
  Image* im = m.get(id);
  if (im == nullptr || im->handed_over || im->hdr || im->depth || pipeline == 0 ||
      pipeline > m.pipelines.size()) {
    *why = "That image or pipeline is not the side path's.";
    return false;
  }
  const vk_side::Pipeline& p = m.pipelines[pipeline - 1];
  const VkExtent3D e = im->info->create.extent;
  Image* out = p.depth ? m.get(depth_id) : nullptr;
  if (p.depth != (depth_id != 0) ||
      (p.depth && (out == nullptr || out->handed_over || !out->depth ||
                   out->info->create.extent.width != e.width ||
                   out->info->create.extent.height != e.height))) {
    *why =
        "A mesh pipeline with depth draws with a side depth image of the same size, and only "
        "such a pipeline does.";
    return false;
  }
  // Dawn's last use of the depth image waited on and the image taken back before the draw.
  if (out != nullptr && (out->from_dawn || !out->waits.empty()) &&
      !m.run([](VkCommandBuffer) {}, why, out)) {
    return false;
  }
  if (out != nullptr && !depth_target(m, e.width, e.height)) {
    *why = "The GPU has no memory for the side pass's depth.";
    return false;
  }
  if (buffers.size() != p.buffers || push.size() != p.push_bytes) {
    *why = "The draw's buffers or push constants do not match the mesh pipeline's.";
    return false;
  }
  for (const BufferId b : buffers) {
    if (b == 0 || b > m.buffers.size()) {
      *why = "That buffer is not the side path's.";
      return false;
    }
  }
  VkDescriptorSet set = VK_NULL_HANDLE;
  if (!buffers.empty() && !bind_buffers(m, p, buffers, &set)) {
    *why = "The Vulkan side path could not bind the draw's buffers.";
    return false;
  }
  VkImageViewCreateInfo vi{};
  vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  vi.image = im->image;
  vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
  vi.format = VK_FORMAT_R8G8B8A8_UNORM;
  vi.subresourceRange = kWhole;
  VkImageView view = VK_NULL_HANDLE;
  VkImageView out_view = VK_NULL_HANDLE;
  VkFramebuffer framebuffer = VK_NULL_HANDLE;
  bool ok = m.vkCreateImageView(m.device, &vi, nullptr, &view) == VK_SUCCESS;
  if (ok && out != nullptr) {
    vi.image = out->image;
    vi.format = vk_side::kDepthOutFormat;
    ok = m.vkCreateImageView(m.device, &vi, nullptr, &out_view) == VK_SUCCESS;
  }
  if (ok) {
    const VkImageView views[3] = {view, out_view, m.depth_target.view};
    VkFramebufferCreateInfo fb{};
    fb.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fb.renderPass = out != nullptr ? m.depth_pass : m.pass;
    fb.attachmentCount = out != nullptr ? 3 : 1;
    fb.pAttachments = views;
    fb.width = e.width;
    fb.height = e.height;
    fb.layers = 1;
    ok = m.vkCreateFramebuffer(m.device, &fb, nullptr, &framebuffer) == VK_SUCCESS;
  }
  if (!ok) {
    *why = "The Vulkan side path could not make a target over the image.";
  } else {
    ok = m.run(
        [&](VkCommandBuffer cb) {
          const auto into_pass = [&](Image& target) {
            m.barrier(cb, target, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                      VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT,
                      VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
          };
          into_pass(*im);
          if (out != nullptr) into_pass(*out);
          VkClearValue clear[3]{};
          std::memcpy(clear[0].color.float32, clear_rgba, sizeof(clear[0].color.float32));
          clear[1].color.float32[0] = 1.0f;  // the far plane where nothing is drawn
          clear[2].depthStencil.depth = 1.0f;
          VkRenderPassBeginInfo begin{};
          begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
          begin.renderPass = out != nullptr ? m.depth_pass : m.pass;
          begin.framebuffer = framebuffer;
          begin.renderArea.extent = {e.width, e.height};
          begin.clearValueCount = out != nullptr ? 3 : 1;
          begin.pClearValues = clear;
          m.vkCmdBeginRenderPass(cb, &begin, VK_SUBPASS_CONTENTS_INLINE);
          m.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p.pipeline);
          if (set != VK_NULL_HANDLE) {
            m.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, p.layout, 0, 1, &set, 0,
                                      nullptr);
          }
          if (!push.empty()) {
            m.vkCmdPushConstants(cb, p.layout, VK_SHADER_STAGE_MESH_BIT_EXT, 0,
                                 static_cast<uint32_t>(push.size()), push.data());
          }
          const VkViewport port{
              0.0f, 0.0f, static_cast<float>(e.width), static_cast<float>(e.height), 0.0f, 1.0f};
          const VkRect2D scissor{{0, 0}, {e.width, e.height}};
          m.vkCmdSetViewport(cb, 0, 1, &port);
          m.vkCmdSetScissor(cb, 0, 1, &scissor);
          m.vkCmdDrawMeshTasksEXT(cb, groups, 1, 1);
          m.vkCmdEndRenderPass(cb);
          // The pass's writes made visible to the copies and the hand-over that follow.
          const auto out_of_pass = [&](Image& target) {
            m.barrier(cb, target, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                      VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                      VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                      VK_PIPELINE_STAGE_TRANSFER_BIT);
          };
          out_of_pass(*im);
          if (out != nullptr) out_of_pass(*out);
        },
        why, im);
  }
  if (framebuffer != VK_NULL_HANDLE) m.vkDestroyFramebuffer(m.device, framebuffer, nullptr);
  if (view != VK_NULL_HANDLE) m.vkDestroyImageView(m.device, view, nullptr);
  if (out_view != VK_NULL_HANDLE) m.vkDestroyImageView(m.device, out_view, nullptr);
  return ok;
}

#else

VulkanSide::PipelineId VulkanSide::mesh_pipeline(std::span<const uint32_t>,
                                                 std::span<const uint32_t>, std::string* why,
                                                 MeshInputs) {
  *why = "This build has no native side path.";
  return 0;
}
VulkanSide::BufferId VulkanSide::make_buffer(std::span<const uint8_t>, std::string* why) {
  *why = "This build has no Vulkan side path.";
  return 0;
}
bool VulkanSide::draw_mesh(ImageId, PipelineId, uint32_t, const float*, std::string*,
                           std::span<const BufferId>, std::span<const uint8_t>, ImageId) {
  return false;
}

#endif

}  // namespace ge::gpu
