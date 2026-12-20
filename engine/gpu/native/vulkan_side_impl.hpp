// The native side path's Vulkan device inside (vulkan_side.cpp, vulkan_side_mesh.cpp): the image
// record, the device's functions and the one-shot submit both files record through. Private to
// engine/gpu/native; nothing outside includes it.
//
// ge:summary The Vulkan side device's private state shared by its source files
// ge:keywords gpu native-side-path vulkan vulkan_side impl image-record run barrier acquire
// ge:skill gpu
// ge:test tests/gpu_vulkan_side_test.cpp
#pragma once

#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "gpu/native/vendor_upscaler.hpp"
#include "gpu/native/vulkan_side.hpp"

#if defined(GE_GPU_NATIVE_VULKAN) && !defined(_WIN32) && !defined(__APPLE__)
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan_core.h>

namespace ge::gpu {

namespace vk_side {

inline constexpr VkFormat kViewFormats[] = {VK_FORMAT_R8G8B8A8_UNORM, VK_FORMAT_R8G8B8A8_SRGB};
inline constexpr VkFormat kHdrFormat = VK_FORMAT_R16G16B16A16_SFLOAT;
inline constexpr VkFormat kDepthOutFormat = VK_FORMAT_R32_SFLOAT;   // a pass's depth, shared
inline constexpr VkFormat kDepthFormat = VK_FORMAT_D32_SFLOAT;      // the pass's own depth test
inline constexpr VkFormat kMotionFormat = VK_FORMAT_R16G16_SFLOAT;  // motion in pixels, shared
inline constexpr VkImageSubresourceRange kWhole{VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};

// The image's create info with the chain it was made with: Dawn makes its own VkImage over the
// same memory from exactly this, so it is kept at a stable address for the import.
struct ImageInfo {
  VkImageFormatListCreateInfo formats{};
  VkExternalMemoryImageCreateInfo external{};
  VkImageCreateInfo create{};
  uint32_t families[2]{};

  // A compute image is written by dispatches: storage usage, so its views stay RGBA8 (no sRGB
  // storage), and where `share_with` names the compute family both queues use it. An HDR image is
  // RGBA16F, linear, with no other view, and storage usage too (a vendor's upscaler writes its
  // output so). A motion image is RG16F.
  void fill(uint32_t width, uint32_t height, SideImageUse use = SideImageUse::draw,
            uint32_t family = VK_QUEUE_FAMILY_IGNORED,
            uint32_t share_with = VK_QUEUE_FAMILY_IGNORED) {
    const bool storage = use == SideImageUse::compute;
    const bool hdr = use == SideImageUse::hdr;
    const bool depth = use == SideImageUse::depth;
    const bool motion = use == SideImageUse::motion;
    const bool single = hdr || depth || motion;  // one format, no sRGB view
    formats.sType = VK_STRUCTURE_TYPE_IMAGE_FORMAT_LIST_CREATE_INFO;
    formats.viewFormatCount = storage || single ? 1 : 2;
    formats.pViewFormats = hdr      ? &kHdrFormat
                           : depth  ? &kDepthOutFormat
                           : motion ? &kMotionFormat
                                    : kViewFormats;
    external.sType = VK_STRUCTURE_TYPE_EXTERNAL_MEMORY_IMAGE_CREATE_INFO;
    external.pNext = &formats;
    external.handleTypes = VK_EXTERNAL_MEMORY_HANDLE_TYPE_OPAQUE_FD_BIT;
    create.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    create.pNext = &external;
    // Dawn views an RGBA8 texture as sRGB too, so the format is mutable within the list.
    create.flags = single ? 0 : VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT;
    create.imageType = VK_IMAGE_TYPE_2D;
    create.format = formats.pViewFormats[0];
    create.extent = {width, height, 1};
    create.mipLevels = 1;
    create.arrayLayers = 1;
    create.samples = VK_SAMPLE_COUNT_1_BIT;
    create.tiling = VK_IMAGE_TILING_OPTIMAL;
    create.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                   VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (storage || hdr) create.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
    create.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (storage && share_with != VK_QUEUE_FAMILY_IGNORED) {
      families[0] = family;
      families[1] = share_with;
      create.sharingMode = VK_SHARING_MODE_CONCURRENT;
      create.queueFamilyIndexCount = 2;
      create.pQueueFamilyIndices = families;
    }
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
  VkImageView storage_view = VK_NULL_HANDLE;  // a compute image's view for dispatches, made once
  bool storage = false;                       // made for dispatches to write (SideImageUse)
  bool hdr = false;                           // RGBA16F (SideImageUse::hdr)
  bool depth = false;                         // R32F, a pass's depth (SideImageUse::depth)
  bool motion = false;                        // RG16F, motion in pixels (SideImageUse::motion)
  bool handed_over = false;  // Dawn holds it now (access begun): the side path keeps off it
  bool from_dawn = false;  // given back by Dawn: the next submit takes it from the external family
  wgpu::SharedTextureMemory shared;  // Dawn's import of the memory, made at the first share
  wgpu::Texture texture;             // Dawn's texture over it
  std::vector<VkSemaphore> waits;    // Dawn's fences at its end of access: the next submit waits
};

// A mesh pipeline and the layout its draws bind: storage buffers at set 0, bindings 0.., and push
// constants for the mesh stage.
struct Pipeline {
  VkPipeline pipeline = VK_NULL_HANDLE;
  VkPipelineLayout layout = VK_NULL_HANDLE;
  VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
  uint32_t buffers = 0;
  uint32_t images = 0;        // a compute pipeline's storage images, bound after its buffers
  uint32_t uniform_mask = 0;  // bit b: buffer binding b is a uniform buffer
  uint32_t push_bytes = 0;
  bool depth = false;  // a mesh pipeline that tests depth and writes it out (SideMeshInputs)
};

// The depth a pass with depth tests against (D32F, kept between draws of the same size).
struct DepthTarget {
  VkImage image = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  VkImageView view = VK_NULL_HANDLE;
  uint32_t width = 0, height = 0;
};

// A storage buffer in host-visible memory, written once at its making.
struct Buffer {
  VkBuffer buffer = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  VkDeviceSize size = 0;
};

// The native presenter (vulkan_side_present.cpp): a surface, its swap chain and its images.
struct Presenter {
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  VkSwapchainKHR swapchain = VK_NULL_HANDLE;
  std::vector<VkImage> images;
  VkFence acquired = VK_NULL_HANDLE;   // the image is ours to write
  VkSemaphore ready = VK_NULL_HANDLE;  // the blit is done: the presentation engine may show it
  PresentInfo info;
  bool info_readable = false;
  VkSemaphore sleep = VK_NULL_HANDLE;  // Reflex's timeline: the driver signals it when to start
  uint64_t slept = 0;                  // its last value waited for
  uint64_t frame = 1;  // the present id of the frame being built (Reflex, Anti-Lag)  // the images
                       // can be copied out (a test's `shown`)
};

// AMD Anti-Lag's calls (VK_AMD_anti_lag), laid out as the extension fixes them: Vulkan headers
// older than 1.3.296 lack them, so the side path names its own copies.
struct AntiLagFeatures {
  VkStructureType type = static_cast<VkStructureType>(1000476000);
  void* next = nullptr;
  VkBool32 anti_lag = VK_FALSE;
};
struct AntiLagStage {  // which moment of a frame `frame` reaches
  VkStructureType type = static_cast<VkStructureType>(1000476002);
  const void* next = nullptr;
  uint32_t stage = 0;  // 0: the input is about to be read; 1: the frame is about to be presented
  uint64_t frame = 0;
};
struct AntiLagData {
  VkStructureType type = static_cast<VkStructureType>(1000476001);
  const void* next = nullptr;
  uint32_t mode = 2;  // 1 on, 2 off
  uint32_t max_fps = 0;
  const AntiLagStage* stage = nullptr;
};
using AntiLagUpdate = void(VKAPI_PTR*)(VkDevice device, const AntiLagData* data);
// Tell the driver a presenter's frame reached a stage, with the mode on.
void anti_lag_at(VkDevice device, AntiLagUpdate update, uint32_t stage, uint64_t frame);

// The instance extensions the presenter's surfaces need, those the loader has (none without
// VK_KHR_surface).
std::vector<const char*> surface_extensions(PFN_vkGetInstanceProcAddr gipa);
// Whether the loader offers the instance extension `name`.
bool has_instance_extension(PFN_vkGetInstanceProcAddr gipa, const char* name);
bool has_device_extension(PFN_vkGetInstanceProcAddr gipa, VkInstance inst, VkPhysicalDevice gpu,
                          const char* name);

}  // namespace vk_side

struct VulkanSide::Impl {
  NativeCaps caps;
  VkInstance instance = VK_NULL_HANDLE;
  VkPhysicalDevice gpu = VK_NULL_HANDLE;
  VkDevice device = VK_NULL_HANDLE;
  VkQueue queue = VK_NULL_HANDLE;
  uint32_t family = 0;
  VkCommandPool pool = VK_NULL_HANDLE;
  VkPhysicalDeviceMemoryProperties memory{};
  std::vector<vk_side::Image> images;  // ImageId - 1
  VkRenderPass pass = VK_NULL_HANDLE;  // one RGBA8 colour target, cleared, kept for drawing
  // RGBA8 colour, the R32F depth written out, the D32F depth tested (all cleared).
  VkRenderPass depth_pass = VK_NULL_HANDLE;
  vk_side::DepthTarget depth_target;
  std::vector<vk_side::Pipeline> pipelines;       // PipelineId - 1
  std::vector<vk_side::Buffer> buffers;           // BufferId - 1
  VkDescriptorPool descriptors = VK_NULL_HANDLE;  // reset before each draw (draws wait idle)

  // Async compute (M105j): a queue of a family that computes and does not draw, where the GPU has
  // one (`async`); elsewhere dispatches go to the drawing queue, and still return before they end.
  bool async = false;
  uint32_t compute_family = 0;
  VkQueue compute_queue = VK_NULL_HANDLE;
  VkCommandPool compute_pool = VK_NULL_HANDLE;
  VkDescriptorPool compute_sets = VK_NULL_HANDLE;  // reset when no dispatch is in flight
  struct Dispatch {
    VkFence fence = VK_NULL_HANDLE;
    VkCommandBuffer cb = VK_NULL_HANDLE;
  };
  std::vector<Dispatch> dispatches;  // Ticket - 1; a waited one keeps null handles
  uint32_t in_flight = 0;

  // The native presenter (M105m): the instance has surfaces, the device a swap chain.
  bool surfaces = false;
  bool swapchain = false;
  std::vector<vk_side::Presenter> presenters;  // PresenterId - 1
  // clang-format off
#define GE_VK_PRESENT_INSTANCE_FNS(X) \
  X(vkDestroySurfaceKHR) \
  X(vkGetPhysicalDeviceSurfaceSupportKHR) \
  X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR) \
  X(vkGetPhysicalDeviceSurfaceFormatsKHR) \
  X(vkGetPhysicalDeviceSurfacePresentModesKHR)
#define GE_VK_PRESENT_DEVICE_FNS(X) \
  X(vkCreateSwapchainKHR) \
  X(vkDestroySwapchainKHR) \
  X(vkGetSwapchainImagesKHR) \
  X(vkAcquireNextImageKHR) \
  X(vkQueuePresentKHR) \
  X(vkCmdBlitImage) \
  X(vkResetFences)
  // clang-format on
  // Reflex (VK_NV_low_latency2 with present ids and timeline semaphores), where the driver has it.
  bool reflex = false;
  PFN_vkSetLatencySleepModeNV vkSetLatencySleepModeNV = nullptr;
  PFN_vkLatencySleepNV vkLatencySleepNV = nullptr;
  PFN_vkSetLatencyMarkerNV vkSetLatencyMarkerNV = nullptr;
  PFN_vkWaitSemaphores vkWaitSemaphores = nullptr;
  // AMD Anti-Lag (VK_AMD_anti_lag), where the driver has it: one call, the frame's stage in it.
  bool anti_lag = false;
  vk_side::AntiLagUpdate anti_lag_update = nullptr;
  PFN_vkCreateSemaphore present_semaphore = nullptr;  // core, loaded with the presenter
  PFN_vkDestroySemaphore drop_semaphore = nullptr;
  bool load_present(PFN_vkGetInstanceProcAddr gipa, PFN_vkGetDeviceProcAddr gdpa);
  void drop_presenter(vk_side::Presenter& p);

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
  X(vkCmdCopyBufferToImage) \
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
  X(vkCmdSetScissor) \
  X(vkCreateDescriptorSetLayout) \
  X(vkDestroyDescriptorSetLayout) \
  X(vkCreateDescriptorPool) \
  X(vkDestroyDescriptorPool) \
  X(vkResetDescriptorPool) \
  X(vkAllocateDescriptorSets) \
  X(vkUpdateDescriptorSets) \
  X(vkCmdBindDescriptorSets) \
  X(vkCmdPushConstants) \
  X(vkCreateFence) \
  X(vkDestroyFence) \
  X(vkWaitForFences) \
  X(vkCreateComputePipelines) \
  X(vkCmdDispatch)
#define GE_VK_FENCE_FNS(X) \
  X(vkCreateSemaphore) \
  X(vkDestroySemaphore) \
  X(vkGetSemaphoreFdKHR) \
  X(vkImportSemaphoreFdKHR)
  // clang-format on
  PFN_vkCmdDrawMeshTasksEXT vkCmdDrawMeshTasksEXT = nullptr;  // only with mesh shaders
  PFN_vkDestroyInstance vkDestroyInstance = nullptr;
  GE_VK_DEVICE_FNS(GE_VK_FN)
  GE_VK_FENCE_FNS(GE_VK_FN)             // only with the driver's shared semaphores (`fences`)
  GE_VK_PRESENT_INSTANCE_FNS(GE_VK_FN)  // only with a swap chain (`swapchain`)
  GE_VK_PRESENT_DEVICE_FNS(GE_VK_FN)
  bool fences = false;
  // The vendors' upscalers opened on this device (closed before it, vendor_upscaler.hpp).
  std::vector<const VendorUpscalerVk*> vendors;

  ~Impl() {
    if (device != VK_NULL_HANDLE) {
      vkQueueWaitIdle(queue);
      if (compute_queue != VK_NULL_HANDLE) vkQueueWaitIdle(compute_queue);
      for (const VendorUpscalerVk* u : vendors) u->close(device);
      for (const Dispatch& d : dispatches)
        if (d.fence != VK_NULL_HANDLE) vkDestroyFence(device, d.fence, nullptr);
      if (compute_sets != VK_NULL_HANDLE) vkDestroyDescriptorPool(device, compute_sets, nullptr);
      if (compute_pool != VK_NULL_HANDLE) vkDestroyCommandPool(device, compute_pool, nullptr);
      for (vk_side::Presenter& p : presenters) drop_presenter(p);
      // A handed-over image's memory is Dawn's too (it imported its own reference); freeing ours
      // leaves Dawn's alive.
      for (const vk_side::Pipeline& p : pipelines) {
        vkDestroyPipeline(device, p.pipeline, nullptr);
        vkDestroyPipelineLayout(device, p.layout, nullptr);
        vkDestroyDescriptorSetLayout(device, p.set_layout, nullptr);
      }
      for (const vk_side::Buffer& b : buffers) {
        vkDestroyBuffer(device, b.buffer, nullptr);
        vkFreeMemory(device, b.memory, nullptr);
      }
      if (descriptors != VK_NULL_HANDLE) vkDestroyDescriptorPool(device, descriptors, nullptr);
      if (pass != VK_NULL_HANDLE) vkDestroyRenderPass(device, pass, nullptr);
      if (depth_pass != VK_NULL_HANDLE) vkDestroyRenderPass(device, depth_pass, nullptr);
      if (depth_target.view != VK_NULL_HANDLE)
        vkDestroyImageView(device, depth_target.view, nullptr);
      if (depth_target.image != VK_NULL_HANDLE) vkDestroyImage(device, depth_target.image, nullptr);
      if (depth_target.memory != VK_NULL_HANDLE) vkFreeMemory(device, depth_target.memory, nullptr);
      for (vk_side::Image& im : images) {
        for (VkSemaphore s : im.waits) vkDestroySemaphore(device, s, nullptr);
        if (im.storage_view != VK_NULL_HANDLE) vkDestroyImageView(device, im.storage_view, nullptr);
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

  // The buffers written into `set`, binding 0.. in order (ids already checked).
  void write_buffers(VkDescriptorSet set, std::span<const BufferId> ids,
                     uint32_t uniform_mask = 0) {
    constexpr size_t kMax = 8;
    VkDescriptorBufferInfo infos[kMax]{};
    VkWriteDescriptorSet writes[kMax]{};
    const size_t n = ids.size() < kMax ? ids.size() : kMax;
    for (size_t i = 0; i < n; ++i) {
      const vk_side::Buffer& b = buffers[ids[i] - 1];
      infos[i] = {b.buffer, 0, VK_WHOLE_SIZE};
      writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
      writes[i].dstSet = set;
      writes[i].dstBinding = static_cast<uint32_t>(i);
      writes[i].descriptorCount = 1;
      writes[i].descriptorType = (uniform_mask >> i) & 1u ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER
                                                          : VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
      writes[i].pBufferInfo = &infos[i];
    }
    vkUpdateDescriptorSets(device, static_cast<uint32_t>(n), writes, 0, nullptr);
  }

  // A buffer in host-visible, coherent memory of `bytes` (null handles and false when refused).
  bool host_buffer(VkDeviceSize bytes, VkBufferUsageFlags usage, vk_side::Buffer* out) {
    VkBufferCreateInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bi.size = bytes;
    bi.usage = usage;
    if (vkCreateBuffer(device, &bi, nullptr, &out->buffer) != VK_SUCCESS) return false;
    VkMemoryRequirements req{};
    vkGetBufferMemoryRequirements(device, out->buffer, &req);
    const int type = find_memory(req.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                                         VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VkMemoryAllocateInfo alloc{};
    alloc.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    alloc.allocationSize = req.size;
    alloc.memoryTypeIndex = static_cast<uint32_t>(type);
    if (type < 0 || vkAllocateMemory(device, &alloc, nullptr, &out->memory) != VK_SUCCESS ||
        vkBindBufferMemory(device, out->buffer, out->memory, 0) != VK_SUCCESS) {
      vkDestroyBuffer(device, out->buffer, nullptr);
      if (out->memory != VK_NULL_HANDLE) vkFreeMemory(device, out->memory, nullptr);
      *out = vk_side::Buffer{};
      return false;
    }
    out->size = bytes;
    return true;
  }

  vk_side::Image* get(ImageId id) {
    return id == 0 || id > images.size() || images[id - 1].image == VK_NULL_HANDLE
               ? nullptr
               : &images[id - 1];
  }

  // One command buffer recorded by `record`, submitted, and waited on.
  // With `im`, the submit first takes the image back from Dawn where Dawn gave it back (its fences
  // waited on, the image acquired from the external family); with `signal`, it signals that
  // semaphore when done.
  template <class Record>
  bool run(Record&& record, std::string* why, vk_side::Image* im = nullptr,
           VkSemaphore signal = VK_NULL_HANDLE) {
    vk_side::Image* one[] = {im};
    return run_on(std::forward<Record>(record), why,
                  std::span<vk_side::Image* const>(one, im != nullptr ? 1 : 0), signal);
  }

  // `run` over several images (an upscale's inputs and output): each taken back from Dawn first.
  template <class Record>
  bool run_on(Record&& record, std::string* why, std::span<vk_side::Image* const> ims,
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
    std::vector<VkSemaphore> waits;
    for (vk_side::Image* im : ims) {
      if (im->from_dawn) acquire(cb, *im);
      waits.insert(waits.end(), im->waits.begin(), im->waits.end());
    }
    record(cb);
    vkEndCommandBuffer(cb);
    const std::vector<VkPipelineStageFlags> stages(waits.size(),
                                                   VK_PIPELINE_STAGE_ALL_COMMANDS_BIT);
    VkSubmitInfo submit{};
    submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    if (!waits.empty()) {
      submit.waitSemaphoreCount = static_cast<uint32_t>(waits.size());
      submit.pWaitSemaphores = waits.data();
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
    for (vk_side::Image* im : ims) {  // waited on (the queue is idle): the payloads are spent
      for (VkSemaphore s : im->waits) vkDestroySemaphore(device, s, nullptr);
      im->waits.clear();
    }
    if (!ok) *why = "The Vulkan side path's queue failed (the device may be lost).";
    return ok;
  }

  // The image taken back from the external family (Dawn), in the layout Dawn left it in.
  void acquire(VkCommandBuffer cb, vk_side::Image& im) {
    VkImageMemoryBarrier b{};
    b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b.oldLayout = im.layout;
    b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    b.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT |
                      VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_EXTERNAL;
    b.dstQueueFamilyIndex = family;
    b.image = im.image;
    b.subresourceRange = vk_side::kWhole;
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                         0, 0, nullptr, 0, nullptr, 1, &b);
    im.layout = VK_IMAGE_LAYOUT_GENERAL;
    im.from_dawn = false;
  }

  void barrier(VkCommandBuffer cb, vk_side::Image& im, VkImageLayout to, VkAccessFlags src_access,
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
    b.subresourceRange = vk_side::kWhole;
    vkCmdPipelineBarrier(cb, src_stage, dst_stage, 0, 0, nullptr, 0, nullptr, 1, &b);
    im.layout = to;
  }
};

}  // namespace ge::gpu

#endif
