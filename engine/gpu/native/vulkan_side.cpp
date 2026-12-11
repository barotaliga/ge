// The native side path's Vulkan device: opened on the GPU Dawn draws on, its images allocated
// with exportable memory, cleared and read back on its own queue, and handed to Dawn as shared
// texture memory over the same allocation.
//
// ge:summary Native Vulkan device beside Dawn: exportable images, a clear, read-back, the import
// ge:keywords gpu native-side-path vulkan vk-device exportable-memory memory-fd opaque-fd
// ge:keywords shared-texture-memory queue-family-external image-layout vulkan_side
// ge:skill gpu
// ge:test tests/gpu_vulkan_side_test.cpp
#include "gpu/native/vulkan_side.hpp"

#include <cstring>
#include <string>
#include <utility>
#include <vector>

#if defined(GE_GPU_NATIVE_VULKAN)
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>
#if !defined(_WIN32)
#include <unistd.h>
#endif
#endif

namespace ge::gpu {

#if defined(GE_GPU_NATIVE_VULKAN) && !defined(_WIN32) && !defined(__APPLE__)

namespace {

constexpr VkFormat kViewFormats[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB};
constexpr VkImageSubresourceRange kWhole{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

// The image's create info with the chain it was made with: Dawn makes its own VkImage over the
// same memory from exactly this, so it is kept at a stable address for the import.
struct ImageInfo {
  VkImageFormatListCreateInfo formats{};
  VkExternalMemoryImageCreateInfo external{};
  VkImageCreateInfo create{};

  void fill(uint32_t width, uint32_t height) {
    formats.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO;
    formats.viewFormatCount = 2;
    formats.pViewFormats = kViewFormats;
    external.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO;
    external.pNext = &formats;
    external.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
    create.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    create.pNext = &external;
    // Dawn views an RGBA8 texture as sRGB too, so the format is mutable within the list.
    create.flags = VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    create.imageType = VK_IMAGE_TYPE_2D;
    create.format = VK_FORMAT_R8G8B8A8_UNORM;
    create.extent = {width, height, 1};
    create.mipLevels = 1;
    create.arrayLayers = 1;
    create.samples = VK_SAMPLE_COUNT_1_BIT;
    create.tiling = VK_IMAGE_TILING_OPTIMAL;
    create.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                   VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    create.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    create.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  }
};

struct Image {
  std::unique_ptr<ImageInfo> info;
  VkImage image = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  VkDeviceSize size = 0;
  uint32_t memory_type = 0;
  VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
  bool handed_over = false;  // Dawn holds it now (access begun): the side path keeps off it
  bool from_dawn = false;  // given back by Dawn: the next submit takes it from the external family
  wgpu::SharedTextureMemory shared;  // Dawn's import of the memory, made at the first share
  wgpu::Texture texture;             // Dawn's texture over it
  std::vector<VkSemaphore> waits;    // Dawn's fences at its end of access: the next submit waits
};

}  // namespace

struct VulkanSide::Impl {
  NativeCaps caps;
  VkInstance instance = VK_NULL_HANDLE;
  VkPhysicalDevice gpu = VK_NULL_HANDLE;
  VkDevice device = VK_NULL_HANDLE;
  VkQueue queue = VK_NULL_HANDLE;
  uint32_t family = 0;
  VkCommandPool pool = VK_NULL_HANDLE;
  VkPhysicalDeviceMemoryProperties memory{};
  std::vector<Image> images;           // ImageId - 1
  VkRenderPass pass = VK_NULL_HANDLE;  // one RGBA8 colour target, cleared, kept for drawing
  VkPipelineLayout layout = VK_NULL_HANDLE;
  std::vector<VkPipeline> pipelines;  // PipelineId - 1

#define GE_VK_FN(name) PFN_##name name = nullptr;
  // clang-format off
#define GE_VK_DEVICE_FNS(X) \
  X(vkDestroyDevice) \
  X(vkGetDeviceQueue) \
  X(vkCreateImage) \
  X(vkDestroyImage) \
  X(vkGetImageMemoryRequirements) \
  X(vkAllocateMemory) \
  X(vkFreeMemory) \
  X(vkBindImageMemory) \
  X(vkGetMemoryFdKHR) \
  X(vkCreateBuffer) \
  X(vkDestroyBuffer) \
  X(vkGetBufferMemoryRequirements) \
  X(vkBindBufferMemory) \
  X(vkMapMemory) \
  X(vkUnmapMemory) \
  X(vkCreateCommandPool) \
  X(vkDestroyCommandPool) \
  X(vkAllocateCommandBuffers) \
  X(vkFreeCommandBuffers) \
  X(vkBeginCommandBuffer) \
  X(vkEndCommandBuffer) \
  X(vkCmdPipelineBarrier) \
  X(vkCmdClearColorImage) \
  X(vkCmdCopyImageToBuffer) \
  X(vkQueueSubmit) \
  X(vkQueueWaitIdle) \
  X(vkCreateImageView) \
  X(vkDestroyImageView) \
  X(vkCreateRenderPass) \
  X(vkDestroyRenderPass) \
  X(vkCreateFramebuffer) \
  X(vkDestroyFramebuffer) \
  X(vkCreateShaderModule) \
  X(vkDestroyShaderModule) \
  X(vkCreatePipelineLayout) \
  X(vkDestroyPipelineLayout) \
  X(vkCreateGraphicsPipelines) \
  X(vkDestroyPipeline) \
  X(vkCmdBeginRenderPass) \
  X(vkCmdEndRenderPass) \
  X(vkCmdBindPipeline) \
  X(vkCmdSetViewport) \
  X(vkCmdSetScissor)
#define GE_VK_FENCE_FNS(X) \
  X(vkCreateSemaphore) \
  X(vkDestroySemaphore) \
  X(vkGetSemaphoreFdKHR) \
  X(vkImportSemaphoreFdKHR)
  // clang-format on
  PFN_vkCmdDrawMeshTasksEXT vkCmdDrawMeshTasksEXT = nullptr;  // only with mesh shaders
  PFN_vkDestroyInstance vkDestroyInstance = nullptr;
  GE_VK_DEVICE_FNS(GE_VK_FN)
  GE_VK_FENCE_FNS(GE_VK_FN)  // only with the driver's shared semaphores (`fences`)
  bool fences = false;

  ~Impl() {
    if (device != VK_NULL_HANDLE) {
      vkQueueWaitIdle(queue);
      // A handed-over image's memory is Dawn's too (it imported its own reference); freeing ours
      // leaves Dawn's alive.
      for (VkPipeline p : pipelines) vkDestroyPipeline(device, p, nullptr);
      if (layout != VK_NULL_HANDLE) vkDestroyPipelineLayout(device, layout, nullptr);
      if (pass != VK_NULL_HANDLE) vkDestroyRenderPass(device, pass, nullptr);
      for (Image& im : images) {
        for (VkSemaphore s : im.waits) vkDestroySemaphore(device, s, nullptr);
        vkDestroyImage(device, im.image, nullptr);
        vkFreeMemory(device, im.memory, nullptr);
      }
      if (pool != VK_NULL_HANDLE) vkDestroyCommandPool(device, pool, nullptr);
      vkDestroyDevice(device, nullptr);
    }
    if (instance != VK_NULL_HANDLE) vkDestroyInstance(instance, nullptr);
  }

  int find_memory(uint32_t bits, VkMemoryPropertyFlags want) const {
    for (uint32_t i = 0; i < memory.memoryTypeCount; ++i)
      if ((bits >> i & 1u) && (memory.memoryTypes[i].propertyFlags & want) == want)
        return static_cast<int>(i);
    return -1;
  }

  Image* get(ImageId id) { return id == 0 || id > images.size() ? nullptr : &images[id - 1]; }

  // One command buffer recorded by `record`, submitted, and waited on.
  // With `im`, the submit first takes the image back from Dawn where Dawn gave it back (its fences
  // waited on, the image acquired from the external family); with `signal`, it signals that
  // semaphore when done.
  template <class Record>
  bool run(Record&& record, std::string* why, Image* im = nullptr,
           VkSemaphore signal = VK_NULL_HANDLE) {
    VkCommandBufferAllocateInfo alloc{};
    alloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    alloc.commandPool = pool;
    alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    alloc.commandBufferCount = 1;
    VkCommandBuffer cb = VK_NULL_HANDLE;
    if (vkAllocateCommandBuffers(device, &alloc, &cb) != VK_SUCCESS) {
      *why = "The Vulkan side path could not record commands.";
      return false;
    }
    VkCommandBufferBeginInfo begin{};
    begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cb, &begin);
    if (im != nullptr && im->from_dawn) acquire(cb, *im);
    record(cb);
    vkEndCommandBuffer(cb);
    std::vector<VkPipelineStageFlags> stages;
    if (im != nullptr) stages.assign(im->waits.size(), VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    if (im != nullptr && !im->waits.empty()) {
      submit.waitSemaphoreCount = static_cast<uint32_t>(im->waits.size());
      submit.pWaitSemaphores = im->waits.data();
      submit.pWaitDstStageMask = stages.data();
    }
    submit.commandBufferCount = 1;
    submit.pCommandBuffers = &cb;
    if (signal != VK_NULL_HANDLE) {
      submit.signalSemaphoreCount = 1;
      submit.pSignalSemaphores = &signal;
    }
    const bool ok = vkQueueSubmit(queue, 1, &submit, VK_NULL_HANDLE) == VK_SUCCESS &&
                    vkQueueWaitIdle(queue) == VK_SUCCESS;
    vkFreeCommandBuffers(device, pool, 1, &cb);
    if (im != nullptr) {  // waited on (the queue is idle): the imported payloads are spent
      for (VkSemaphore s : im->waits) vkDestroySemaphore(device, s, nullptr);
      im->waits.clear();
    }
    if (!ok) *why = "The Vulkan side path's queue failed (the device may be lost).";
    return ok;
  }

  // The image taken back from the external family (Dawn), in the layout Dawn left it in.
  void acquire(VkCommandBuffer cb, Image& im) {
    VkImageMemoryBarrier b{};
    b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b.oldLayout = im.layout;
    b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    b.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT |
                      VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_EXTERNAL;
    b.dstQueueFamilyIndex = family;
    b.image = im.image;
    b.subresourceRange = kWhole;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         0, 0, nullptr, 0, nullptr, 1, &b);
    im.layout = VK_IMAGE_LAYOUT_GENERAL;
    im.from_dawn = false;
  }

  void barrier(VkCommandBuffer cb, Image& im, VkImageLayout to, VkAccessFlags src_access,
               VkAccessFlags dst_access, VkPipelineStageFlags src_stage,
               VkPipelineStageFlags dst_stage, uint32_t dst_family = VK_QUEUE_FAMILY_IGNORED) {
    VkImageMemoryBarrier b{};
    b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b.oldLayout = im.layout;
    b.newLayout = to;
    b.srcAccessMask = src_access;
    b.dstAccessMask = dst_access;
    b.srcQueueFamilyIndex = dst_family == VK_QUEUE_FAMILY_IGNORED ? dst_family : family;
    b.dstQueueFamilyIndex = dst_family;
    b.image = im.image;
    b.subresourceRange = kWhole;
    vkCmdPipelineBarrier(cb, src_stage, dst_stage, 0, 0, nullptr, 0, nullptr, 1, &b);
    im.layout = to;
  }
};

VulkanSide::VulkanSide(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
VulkanSide::~VulkanSide() = default;

const NativeCaps& VulkanSide::caps() const { return impl_->caps; }

std::unique_ptr<VulkanSide> VulkanSide::open(const Device& dawn, std::string* why) {
  const auto gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(vulkan_loader());
  auto impl = std::make_unique<Impl>();
  impl->caps = probe_native(dawn.report.vendor_id, dawn.report.device_id);
  if (gipa == nullptr || !impl->caps.probed) {
    *why = impl->caps.why.empty() ? "No Vulkan driver is installed." : impl->caps.why;
    return nullptr;
  }
  if (!impl->caps.share_memory) {
    *why = "The GPU's Vulkan driver cannot share memory with the game's renderer.";
    return nullptr;
  }
  VkApplicationInfo app{};
  app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  app.pApplicationName = "ge.native";
  app.apiVersion = VK_API_VERSION_1_2;  // mesh shaders' SPIR-V 1.4 and later
  VkInstanceCreateInfo info{};
  info.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  info.pApplicationInfo = &app;
  const auto create_instance =
      reinterpret_cast<PFN_vkCreateInstance>(gipa(nullptr, "vkCreateInstance"));
  if (create_instance(&info, nullptr, &impl->instance) != VK_SUCCESS) {
    *why = "The Vulkan driver refused a 1.1 instance.";
    return nullptr;
  }
  const VkInstance inst = impl->instance;
  impl->vkDestroyInstance =
      reinterpret_cast<PFN_vkDestroyInstance>(gipa(inst, "vkDestroyInstance"));
#define GE_VK_I(name) const auto name = reinterpret_cast<PFN_##name>(gipa(inst, #name))
  GE_VK_I(vkEnumeratePhysicalDevices);
  GE_VK_I(vkGetPhysicalDeviceProperties);
  GE_VK_I(vkGetPhysicalDeviceQueueFamilyProperties);
  GE_VK_I(vkGetPhysicalDeviceMemoryProperties);
  GE_VK_I(vkCreateDevice);
  GE_VK_I(vkGetDeviceProcAddr);
#undef GE_VK_I
  uint32_t count = 0;
  vkEnumeratePhysicalDevices(inst, &count, nullptr);
  std::vector<VkPhysicalDevice> gpus(count);
  vkEnumeratePhysicalDevices(inst, &count, gpus.data());
  for (VkPhysicalDevice g : gpus) {
    VkPhysicalDeviceProperties props{};
    vkGetPhysicalDeviceProperties(g, &props);
    if ((dawn.report.vendor_id == 0 && dawn.report.device_id == 0) ||
        (props.vendorID == dawn.report.vendor_id && props.deviceID == dawn.report.device_id)) {
      impl->gpu = g;
      break;
    }
  }
  if (impl->gpu == VK_NULL_HANDLE) {
    *why = "Vulkan does not list the GPU the game draws on.";
    return nullptr;
  }
  vkGetPhysicalDeviceMemoryProperties(impl->gpu, &impl->memory);
  uint32_t families = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(impl->gpu, &families, nullptr);
  std::vector<VkQueueFamilyProperties> queues(families);
  vkGetPhysicalDeviceQueueFamilyProperties(impl->gpu, &families, queues.data());
  bool found = false;
  for (uint32_t i = 0; i < families && !found; ++i) {
    if (queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
      impl->family = i;
      found = true;
    }
  }
  if (!found) {
    *why = "The GPU's Vulkan driver has no queue that draws.";
    return nullptr;
  }
  const float priority = 1.0f;
  VkDeviceQueueCreateInfo queue{};
  queue.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
  queue.queueFamilyIndex = impl->family;
  queue.queueCount = 1;
  queue.pQueuePriorities = &priority;
  std::vector<const char*> extensions = {"VK_KHR_external_memory_fd"};
  if (impl->caps.share_semaphores) extensions.push_back("VK_KHR_external_semaphore_fd");
  VkPhysicalDeviceMeshShaderFeaturesEXT mesh{};
  mesh.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT;
  VkPhysicalDeviceFeatures2 features{};
  features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
  if (impl->caps.mesh_shaders) {
    extensions.push_back(VK_EXT_MESH_SHADER_EXTENSION_NAME);
    mesh.meshShader = VK_TRUE;
    mesh.taskShader = VK_TRUE;
    features.pNext = &mesh;
  }
  VkDeviceCreateInfo dev{};
  dev.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
  dev.pNext = &features;
  dev.queueCreateInfoCount = 1;
  dev.pQueueCreateInfos = &queue;
  dev.enabledExtensionCount = static_cast<uint32_t>(extensions.size());
  dev.ppEnabledExtensionNames = extensions.data();
  if (vkCreateDevice(impl->gpu, &dev, nullptr, &impl->device) != VK_SUCCESS) {
    *why = "The GPU's Vulkan driver refused the side path's device.";
    return nullptr;
  }
  Impl& m = *impl;
#define GE_VK_D(name)                                                          \
  m.name = reinterpret_cast<PFN_##name>(vkGetDeviceProcAddr(m.device, #name)); \
  if (m.name == nullptr) {                                                     \
    *why = "The GPU's Vulkan driver lacks " #name ".";                         \
    return nullptr;                                                            \
  }
  GE_VK_DEVICE_FNS(GE_VK_D)
  if (m.caps.share_semaphores) {
    GE_VK_FENCE_FNS(GE_VK_D)
    m.fences = true;
  }
#undef GE_VK_D
  if (m.caps.mesh_shaders) {
    m.vkCmdDrawMeshTasksEXT = reinterpret_cast<PFN_vkCmdDrawMeshTasksEXT>(
        vkGetDeviceProcAddr(m.device, "vkCmdDrawMeshTasksEXT"));
  }
  m.vkGetDeviceQueue(m.device, m.family, 0, &m.queue);
  VkCommandPoolCreateInfo pool{};
  pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  pool.queueFamilyIndex = m.family;
  if (m.vkCreateCommandPool(m.device, &pool, nullptr, &m.pool) != VK_SUCCESS) {
    *why = "The Vulkan side path could not make a command pool.";
    return nullptr;
  }
  return std::unique_ptr<VulkanSide>(new VulkanSide(std::move(impl)));
}

bool VulkanSide::can_share(const Device& dawn) const {
  return dawn.features.has(Feature::shared_texture) && impl_->caps.share_semaphores;
}

VulkanSide::ImageId VulkanSide::make_image(uint32_t width, uint32_t height, std::string* why) {
  Impl& m = *impl_;
  Image im;
  im.info = std::make_unique<ImageInfo>();
  im.info->fill(width, height);
  if (m.vkCreateImage(m.device, &im.info->create, nullptr, &im.image) != VK_SUCCESS) {
    *why = "The Vulkan side path could not make a shared image.";
    return 0;
  }
  VkMemoryRequirements req{};
  m.vkGetImageMemoryRequirements(m.device, im.image, &req);
  const int type = m.find_memory(req.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
  VkMemoryDedicatedAllocateInfo dedicated{};
  dedicated.sType = VK_STRUCTURE_TYPE_MEMORY_DEDICATED_ALLOCATE_INFO;
  dedicated.image = im.image;
  VkExportMemoryAllocateInfo exported{};
  exported.sType = VK_STRUCTURE_TYPE_EXPORT_MEMORY_ALLOCATE_INFO;
  exported.pNext = &dedicated;
  exported.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
  VkMemoryAllocateInfo alloc{};
  alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
  alloc.pNext = &exported;
  alloc.allocationSize = req.size;
  alloc.memoryTypeIndex = static_cast<uint32_t>(type);
  if (type < 0 || m.vkAllocateMemory(m.device, &alloc, nullptr, &im.memory) != VK_SUCCESS ||
      m.vkBindImageMemory(m.device, im.image, im.memory, 0) != VK_SUCCESS) {
    m.vkDestroyImage(m.device, im.image, nullptr);
    m.vkFreeMemory(m.device, im.memory, nullptr);
    *why = "The Vulkan side path could not allocate shareable memory for an image.";
    return 0;
  }
  im.size = req.size;
  im.memory_type = static_cast<uint32_t>(type);
  m.images.push_back(std::move(im));
  return static_cast<ImageId>(m.images.size());
}

bool VulkanSide::clear(ImageId id, const float rgba[4], std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(id);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to draw.";
    return false;
  }
  return m.run(
      [&](VkCommandBuffer cb) {
        m.barrier(cb, *im, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT,
                  VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkClearColorValue colour{};
        std::memcpy(colour.float32, rgba, sizeof(colour.float32));
        m.vkCmdClearColorImage(cb, im->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &colour, 1,
                               &kWhole);
      },
      why, im);
}

VulkanSide::PipelineId VulkanSide::mesh_pipeline(std::span<const uint32_t> mesh,
                                                 std::span<const uint32_t> fragment,
                                                 std::string* why) {
  Impl& m = *impl_;
  if (!m.caps.mesh_shaders || m.vkCmdDrawMeshTasksEXT == nullptr) {
    *why = "This GPU has no mesh shaders.";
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
    VkPipelineLayoutCreateInfo pl{};
    pl.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    if (m.vkCreateRenderPass(m.device, &rp, nullptr, &m.pass) != VK_SUCCESS ||
        m.vkCreatePipelineLayout(m.device, &pl, nullptr, &m.layout) != VK_SUCCESS) {
      *why = "The Vulkan side path could not make its colour pass.";
      return 0;
    }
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
  VkPipelineColorBlendAttachmentState blend_target{};
  blend_target.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                                VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
  VkPipelineColorBlendStateCreateInfo blend{};
  blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
  blend.attachmentCount = 1;
  blend.pAttachments = &blend_target;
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
  info.pDynamicState = &dynamic;
  info.layout = m.layout;
  info.renderPass = m.pass;
  VkPipeline pipeline = VK_NULL_HANDLE;
  const bool ok = mesh_module != VK_NULL_HANDLE && frag_module != VK_NULL_HANDLE &&
                  m.vkCreateGraphicsPipelines(m.device, VK_NULL_HANDLE, 1, &info, nullptr,
                                              &pipeline) == VK_SUCCESS;
  m.vkDestroyShaderModule(m.device, mesh_module, nullptr);
  m.vkDestroyShaderModule(m.device, frag_module, nullptr);
  if (!ok) {
    *why = "The GPU's Vulkan driver refused the mesh pipeline.";
    return 0;
  }
  m.pipelines.push_back(pipeline);
  return static_cast<PipelineId>(m.pipelines.size());
}

bool VulkanSide::draw_mesh(ImageId id, PipelineId pipeline, uint32_t groups,
                           const float clear_rgba[4], std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(id);
  if (im == nullptr || im->handed_over || pipeline == 0 || pipeline > m.pipelines.size()) {
    *why = "That image or pipeline is not the side path's.";
    return false;
  }
  const VkExtent3D e = im->info->create.extent;
  VkImageViewCreateInfo vi{};
  vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  vi.image = im->image;
  vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
  vi.format = VK_FORMAT_R8G8B8A8_UNORM;
  vi.subresourceRange = kWhole;
  VkImageView view = VK_NULL_HANDLE;
  VkFramebuffer framebuffer = VK_NULL_HANDLE;
  bool ok = m.vkCreateImageView(m.device, &vi, nullptr, &view) == VK_SUCCESS;
  if (ok) {
    VkFramebufferCreateInfo fb{};
    fb.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fb.renderPass = m.pass;
    fb.attachmentCount = 1;
    fb.pAttachments = &view;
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
          m.barrier(cb, *im, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
                    VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT,
                    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT);
          VkClearValue clear{};
          std::memcpy(clear.color.float32, clear_rgba, sizeof(clear.color.float32));
          VkRenderPassBeginInfo begin{};
          begin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
          begin.renderPass = m.pass;
          begin.framebuffer = framebuffer;
          begin.renderArea.extent = {e.width, e.height};
          begin.clearValueCount = 1;
          begin.pClearValues = &clear;
          m.vkCmdBeginRenderPass(cb, &begin, VK_SUBPASS_CONTENTS_INLINE);
          m.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, m.pipelines[pipeline - 1]);
          const VkViewport port{
              0.0f, 0.0f, static_cast<float>(e.width), static_cast<float>(e.height), 0.0f, 1.0f};
          const VkRect2D scissor{{0, 0}, {e.width, e.height}};
          m.vkCmdSetViewport(cb, 0, 1, &port);
          m.vkCmdSetScissor(cb, 0, 1, &scissor);
          m.vkCmdDrawMeshTasksEXT(cb, groups, 1, 1);
          m.vkCmdEndRenderPass(cb);
          // The pass's writes made visible to the copies and the hand-over that follow.
          m.barrier(cb, *im, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                    VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
        },
        why, im);
  }
  if (framebuffer != VK_NULL_HANDLE) m.vkDestroyFramebuffer(m.device, framebuffer, nullptr);
  if (view != VK_NULL_HANDLE) m.vkDestroyImageView(m.device, view, nullptr);
  return ok;
}

bool VulkanSide::read_back(ImageId id, std::vector<uint8_t>* rgba, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(id);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to read.";
    return false;
  }
  const VkExtent3D e = im->info->create.extent;
  const VkDeviceSize bytes = VkDeviceSize{e.width} * e.height * 4;
  VkBufferCreateInfo bi{};
  bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
  bi.size = bytes;
  bi.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  VkBuffer buffer = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  if (m.vkCreateBuffer(m.device, &bi, nullptr, &buffer) != VK_SUCCESS) {
    *why = "The Vulkan side path could not make a read-back buffer.";
    return false;
  }
  VkMemoryRequirements req{};
  m.vkGetBufferMemoryRequirements(m.device, buffer, &req);
  const int type = m.find_memory(req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                         VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
  VkMemoryAllocateInfo alloc{};
  alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
  alloc.allocationSize = req.size;
  alloc.memoryTypeIndex = static_cast<uint32_t>(type);
  bool ok = type >= 0 && m.vkAllocateMemory(m.device, &alloc, nullptr, &memory) == VK_SUCCESS &&
            m.vkBindBufferMemory(m.device, buffer, memory, 0) == VK_SUCCESS;
  if (!ok) *why = "The Vulkan side path could not allocate read-back memory.";
  ok = ok && m.run(
                 [&](VkCommandBuffer cb) {
                   m.barrier(cb, *im, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                             VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
                   VkBufferImageCopy copy{};
                   copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
                   copy.imageExtent = e;
                   m.vkCmdCopyImageToBuffer(cb, im->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                            buffer, 1, &copy);
                 },
                 why, im);
  void* mapped = nullptr;
  if (ok && m.vkMapMemory(m.device, memory, 0, bytes, 0, &mapped) == VK_SUCCESS) {
    const auto* p = static_cast<const uint8_t*>(mapped);
    rgba->assign(p, p + bytes);
    m.vkUnmapMemory(m.device, memory);
  } else if (ok) {
    *why = "The Vulkan side path could not map its read-back memory.";
    ok = false;
  }
  m.vkDestroyBuffer(m.device, buffer, nullptr);
  m.vkFreeMemory(m.device, memory, nullptr);
  return ok;
}

wgpu::Texture VulkanSide::share(ImageId id, Device& dawn, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(id);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to share.";
    return {};
  }
  if (!dawn.features.has(Feature::shared_texture)) {
    *why = "The game's renderer cannot import memory from the side path on this GPU.";
    return {};
  }
  // With both sides' shared semaphores, the release signals one Dawn waits on before it reads;
  // without them the side path's queue going idle is the hand-over.
  const bool fenced = m.fences && dawn.features.has(Feature::shared_fence);
  VkSemaphore done = VK_NULL_HANDLE;
  if (fenced) {
    VkExportSemaphoreCreateInfo exportable{};
    exportable.sType = VK_STRUCTURE_TYPE_EXPORT_SEMAPHORE_CREATE_INFO;
    exportable.handleTypes = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;
    VkSemaphoreCreateInfo sc{};
    sc.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    sc.pNext = &exportable;
    if (m.vkCreateSemaphore(m.device, &sc, nullptr, &done) != VK_SUCCESS) {
      *why = "The Vulkan side path could not make a semaphore to share.";
      return {};
    }
  }
  // Release the image to whoever imports it, in the layout Dawn is told it starts in.
  const bool released = m.run(
      [&](VkCommandBuffer cb) {
        m.barrier(cb, *im, VK_IMAGE_LAYOUT_GENERAL,
                  VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, 0,
                  VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT,
                  VK_QUEUE_FAMILY_EXTERNAL);
      },
      why, im, done);
  wgpu::SharedFence fence;
  if (released && fenced) {
    VkSemaphoreGetFdInfoKHR get{};
    get.sType = VK_STRUCTURE_TYPE_SEMAPHORE_GET_FD_INFO_KHR;
    get.semaphore = done;
    get.handleType = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;
    int fd = -1;
    if (m.vkGetSemaphoreFdKHR(m.device, &get, &fd) == VK_SUCCESS) {
      wgpu::SharedFenceVkSemaphoreOpaqueFDDescriptor opaque{};
      opaque.handle = fd;  // Dawn duplicates it; ours is closed below
      wgpu::SharedFenceDescriptor fd_desc{};
      fd_desc.nextInChain = &opaque;
      fd_desc.label = "ge.native.fence";
      fence = dawn.device.ImportSharedFence(&fd_desc);
      close(fd);
    }
  }
  if (done != VK_NULL_HANDLE) m.vkDestroySemaphore(m.device, done, nullptr);
  if (!released) return {};
  if (fenced && !fence) {
    *why = "The game's renderer refused the side path's semaphore.";
    return {};
  }
  const uint32_t errors = dawn.errors.load();
  if (!im->shared) {  // the first share: Dawn imports the memory
    VkMemoryGetFdInfoKHR get{};
    get.sType = VK_STRUCTURE_TYPE_MEMORY_GET_FD_INFO_KHR;
    get.memory = im->memory;
    get.handleType = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
    int fd = -1;
    if (m.vkGetMemoryFdKHR(m.device, &get, &fd) != VK_SUCCESS) {
      *why = "The Vulkan side path could not export an image's memory.";
      return {};
    }
    wgpu::SharedTextureMemoryOpaqueFDDescriptor opaque{};
    opaque.vkImageCreateInfo = &im->info->create;
    opaque.memoryFD = fd;  // Dawn duplicates it; ours is closed below
    opaque.memoryTypeIndex = im->memory_type;
    opaque.allocationSize = im->size;
    opaque.dedicatedAllocation = true;
    wgpu::SharedTextureMemoryDescriptor desc{};
    desc.nextInChain = &opaque;
    desc.label = "ge.native.shared";
    im->shared = dawn.device.ImportSharedTextureMemory(&desc);
    close(fd);
    im->texture = im->shared ? im->shared.CreateTexture() : wgpu::Texture{};
  }
  wgpu::SharedTextureMemoryVkImageLayoutBeginState layout{};
  layout.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
  layout.newLayout = VK_IMAGE_LAYOUT_GENERAL;
  wgpu::SharedTextureMemoryBeginAccessDescriptor begin{};
  begin.nextInChain = &layout;
  begin.initialized = true;
  const uint64_t signalled = 1;
  if (fence) {
    begin.fenceCount = 1;
    begin.fences = &fence;
    begin.signaledValueCount = 1;
    begin.signaledValues = &signalled;
  }
  if (!im->texture || im->shared.BeginAccess(im->texture, &begin) != wgpu::Status::Success ||
      dawn.errors.load() != errors) {
    *why = "The game's renderer refused the side path's image.";
    return {};
  }
  im->handed_over = true;
  return im->texture;
}

bool VulkanSide::give_back(ImageId id, Device& dawn, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(id);
  if (im == nullptr || !im->handed_over) {
    *why = "That image is not Dawn's to give back.";
    return false;
  }
  wgpu::SharedTextureMemoryVkImageLayoutEndState layout{};
  wgpu::SharedTextureMemoryEndAccessState state{};
  state.nextInChain = &layout;
  if (im->shared.EndAccess(im->texture, &state) != wgpu::Status::Success) {
    *why = "The game's renderer would not end its use of the side path's image.";
    return false;
  }
  // Dawn's fences: each one's payload imported into a semaphore of ours that the next submit on
  // the image waits on (a sync file of -1 is one already signalled).
  bool ok = true;
  for (size_t i = 0; i < state.fenceCount; ++i) {
    wgpu::SharedFenceExportInfo kind{};
    state.fences[i].ExportInfo(&kind);
    int fd = -1;
    VkExternalSemaphoreHandleTypeFlagBits type{};
    if (kind.type == wgpu::SharedFenceType::VkSemaphoreOpaqueFD) {
      wgpu::SharedFenceVkSemaphoreOpaqueFDExportInfo opaque{};
      wgpu::SharedFenceExportInfo info{};
      info.nextInChain = &opaque;
      state.fences[i].ExportInfo(&info);
      fd = opaque.handle;
      type = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_OPAQUE_FD_BIT;
    } else if (kind.type == wgpu::SharedFenceType::SyncFD) {
      wgpu::SharedFenceSyncFDExportInfo sync{};
      wgpu::SharedFenceExportInfo info{};
      info.nextInChain = &sync;
      state.fences[i].ExportInfo(&info);
      fd = sync.handle;
      type = VK_EXTERNAL_SEMAPHORE_HANDLE_TYPE_SYNC_FD_BIT;
    } else {
      ok = false;
      continue;
    }
    if (fd < 0) continue;  // already signalled
    if (!m.fences) {
      ok = false;
      continue;
    }
    VkSemaphoreCreateInfo sc{};
    sc.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    VkSemaphore s = VK_NULL_HANDLE;
    const int mine = dup(fd);  // Dawn's fence keeps its own; Vulkan takes ours on success
    VkImportSemaphoreFdInfoKHR import{};
    import.sType = VK_STRUCTURE_TYPE_IMPORT_SEMAPHORE_FD_INFO_KHR;
    import.flags = VK_SEMAPHORE_IMPORT_TEMPORARY_BIT;
    import.handleType = type;
    import.fd = mine;
    if (mine < 0 || m.vkCreateSemaphore(m.device, &sc, nullptr, &s) != VK_SUCCESS) {
      if (mine >= 0) close(mine);
      ok = false;
      continue;
    }
    import.semaphore = s;
    if (m.vkImportSemaphoreFdKHR(m.device, &import) != VK_SUCCESS) {
      close(mine);
      m.vkDestroySemaphore(m.device, s, nullptr);
      ok = false;
      continue;
    }
    im->waits.push_back(s);
  }
  if (!ok) {
    // A fence the side path cannot wait on: keep off the image until Dawn's queue is idle.
    wait(dawn, dawn.queue.OnSubmittedWorkDone(wgpu::CallbackMode::WaitAnyOnly,
                                              [](wgpu::QueueWorkDoneStatus, wgpu::StringView) {}));
  }
  im->layout = layout.newLayout == 0 ? VK_IMAGE_LAYOUT_GENERAL
                                     : static_cast<VkImageLayout>(layout.newLayout);
  im->handed_over = false;
  im->from_dawn = true;
  return true;
}

#else

struct VulkanSide::Impl {
  NativeCaps caps;
};

VulkanSide::VulkanSide(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
VulkanSide::~VulkanSide() = default;
const NativeCaps& VulkanSide::caps() const { return impl_->caps; }

std::unique_ptr<VulkanSide> VulkanSide::open(const Device&, std::string* why) {
#if defined(__APPLE__)
  *why = "The Metal side path is not built yet.";
#elif defined(_WIN32)
  *why = "The Windows side path is not built yet.";
#else
  *why = "This build has no native side path (built without the Vulkan headers).";
#endif
  return nullptr;
}

bool VulkanSide::can_share(const Device&) const { return false; }
VulkanSide::ImageId VulkanSide::make_image(uint32_t, uint32_t, std::string*) { return 0; }
bool VulkanSide::clear(ImageId, const float*, std::string*) { return false; }
bool VulkanSide::read_back(ImageId, std::vector<uint8_t>*, std::string*) { return false; }
VulkanSide::PipelineId VulkanSide::mesh_pipeline(std::span<const uint32_t>,
                                                 std::span<const uint32_t>, std::string* why) {
  *why = "This build has no native side path.";
  return 0;
}
bool VulkanSide::draw_mesh(ImageId, PipelineId, uint32_t, const float*, std::string*) {
  return false;
}
wgpu::Texture VulkanSide::share(ImageId, Device&, std::string*) { return {}; }
bool VulkanSide::give_back(ImageId, Device&, std::string*) { return false; }

#endif

}  // namespace ge::gpu
