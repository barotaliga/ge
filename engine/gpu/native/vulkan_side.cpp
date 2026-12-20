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

#if defined(GE_GPU_NATIVE_VULKAN) && !defined(_WIN32) && !defined(__APPLE__)
#include <unistd.h>
#endif

#include "gpu/native/vendor_upscaler.hpp"
#include "gpu/native/vulkan_side_impl.hpp"

namespace ge::gpu {

#if defined(GE_GPU_NATIVE_VULKAN) && !defined(_WIN32) && !defined(__APPLE__)

using vk_side::Image;
using vk_side::ImageInfo;
using vk_side::kWhole;

VulkanSide::VulkanSide(std::unique_ptr<Impl> impl) : impl_(std::move(impl)) {}
VulkanSide::~VulkanSide() = default;

const NativeCaps& VulkanSide::caps() const { return impl_->caps; }

std::unique_ptr<VulkanSide> VulkanSide::open(const Device& dawn, std::string* why) {
  const auto gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(vulkan_loader());
  auto impl = std::make_unique<Impl>();
  impl->caps = probe_vulkan(dawn.report.vendor_id, dawn.report.device_id);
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
  // The native presenter's surfaces (vulkan_side_present.cpp): every kind the loader offers.
  std::vector<const char*> surfaces = vk_side::surface_extensions(gipa);
  impl->surfaces = !surfaces.empty();
  // The vendors' upscalers' extensions (vendor_upscaler.hpp), those the loader has.
  std::vector<std::string> vendor_instance, vendor_device;
  for (const VendorUpscalerVk* u : vendor_upscalers())
    u->extensions(vendor_instance, vendor_device);
  for (const std::string& e : vendor_instance) {
    bool listed = false;
    for (const char* have : surfaces) listed = listed || e == have;
    if (!listed && vk_side::has_instance_extension(gipa, e.c_str())) surfaces.push_back(e.c_str());
  }
  info.enabledExtensionCount = static_cast<uint32_t>(surfaces.size());
  info.ppEnabledExtensionNames = surfaces.data();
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
  // Async compute: a family that computes and does not draw runs beside the drawing queue.
  for (uint32_t i = 0; i < families && !impl->async; ++i) {
    if ((queues[i].queueFlags & VK_QUEUE_COMPUTE_BIT) &&
        !(queues[i].queueFlags & VK_QUEUE_GRAPHICS_BIT)) {
      impl->compute_family = i;
      impl->async = true;
    }
  }
  const float priority = 1.0f;
  VkDeviceQueueCreateInfo queue_infos[2]{};
  for (VkDeviceQueueCreateInfo& q : queue_infos) {
    q.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    q.queueCount = 1;
    q.pQueuePriorities = &priority;
  }
  queue_infos[0].queueFamilyIndex = impl->family;
  queue_infos[1].queueFamilyIndex = impl->compute_family;
  std::vector<const char*> extensions = {"VK_KHR_external_memory_fd"};
  impl->swapchain =
      impl->surfaces && vk_side::has_device_extension(gipa, inst, impl->gpu, "VK_KHR_swapchain");
  if (impl->swapchain) extensions.push_back("VK_KHR_swapchain");
  if (impl->caps.share_semaphores) extensions.push_back("VK_KHR_external_semaphore_fd");
  // Reflex on the presenter: the probe found VK_NV_low_latency2; it also needs present ids.
  impl->reflex = impl->swapchain && impl->caps.latency == "reflex" &&
                 vk_side::has_device_extension(gipa, inst, impl->gpu, "VK_KHR_present_id");
  // Anti-Lag on the presenter: the probe found VK_AMD_anti_lag (and no Reflex, which goes first).
  impl->anti_lag = impl->swapchain && impl->caps.latency == "anti-lag";
  vk_side::AntiLagFeatures anti_lag{};
  VkPhysicalDevicePresentIdFeaturesKHR present_id{};
  present_id.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PRESENT_ID_FEATURES_KHR;
  VkPhysicalDeviceTimelineSemaphoreFeatures timeline{};
  timeline.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_TIMELINE_SEMAPHORE_FEATURES;
  VkPhysicalDeviceMeshShaderFeaturesEXT mesh{};
  mesh.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MESH_SHADER_FEATURES_EXT;
  VkPhysicalDeviceFragmentShadingRateFeaturesKHR rate{};
  rate.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR;
  VkPhysicalDeviceFeatures2 features{};
  features.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
  if (impl->caps.mesh_shaders) {
    extensions.push_back(VK_EXT_MESH_SHADER_EXTENSION_NAME);
    mesh.meshShader = VK_TRUE;
    mesh.taskShader = VK_TRUE;
    mesh.pNext = features.pNext;
    features.pNext = &mesh;
  }
  if (impl->caps.vrs_draw) {  // a shading rate per draw (pipeline), for the mesh passes
    extensions.push_back(VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME);
    rate.pipelineFragmentShadingRate = VK_TRUE;
    rate.pNext = features.pNext;
    features.pNext = &rate;
  }
  if (impl->reflex) {
    extensions.push_back("VK_NV_low_latency2");
    extensions.push_back("VK_KHR_present_id");
    present_id.presentId = VK_TRUE;
    timeline.timelineSemaphore = VK_TRUE;
    present_id.pNext = &timeline;
    timeline.pNext = features.pNext;
    features.pNext = &present_id;
  }
  if (impl->anti_lag) {
    extensions.push_back("VK_AMD_anti_lag");
    anti_lag.anti_lag = VK_TRUE;
    anti_lag.next = features.pNext;
    features.pNext = &anti_lag;
  }
  for (const std::string& e : vendor_device) {
    bool listed = false;
    for (const char* have : extensions) listed = listed || e == have;
    if (!listed && vk_side::has_device_extension(gipa, inst, impl->gpu, e.c_str()))
      extensions.push_back(e.c_str());
  }
  VkDeviceCreateInfo dev{};
  dev.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
  dev.pNext = &features;
  dev.queueCreateInfoCount = impl->async ? 2 : 1;
  dev.pQueueCreateInfos = queue_infos;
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
  if (m.anti_lag) {
    m.anti_lag_update = reinterpret_cast<vk_side::AntiLagUpdate>(
        vkGetDeviceProcAddr(m.device, "vkAntiLagUpdateAMD"));
    m.anti_lag = m.anti_lag_update != nullptr;
  }
  if (m.caps.mesh_shaders) {
    m.vkCmdDrawMeshTasksEXT = reinterpret_cast<PFN_vkCmdDrawMeshTasksEXT>(
        vkGetDeviceProcAddr(m.device, "vkCmdDrawMeshTasksEXT"));
  }
  if (m.swapchain && !m.load_present(gipa, vkGetDeviceProcAddr)) m.swapchain = false;
  m.vkGetDeviceQueue(m.device, m.family, 0, &m.queue);
  if (m.async) {
    m.vkGetDeviceQueue(m.device, m.compute_family, 0, &m.compute_queue);
  } else {
    m.compute_family = m.family;
    m.compute_queue = m.queue;
  }
  VkCommandPoolCreateInfo pool{};
  pool.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  pool.queueFamilyIndex = m.family;
  VkCommandPoolCreateInfo compute_pool = pool;
  compute_pool.queueFamilyIndex = m.compute_family;
  if (m.vkCreateCommandPool(m.device, &pool, nullptr, &m.pool) != VK_SUCCESS ||
      m.vkCreateCommandPool(m.device, &compute_pool, nullptr, &m.compute_pool) != VK_SUCCESS) {
    *why = "The Vulkan side path could not make a command pool.";
    return nullptr;
  }
  // The vendors' upscalers linked into this program, each opened on the device (or why not).
  for (const VendorUpscalerVk* u : vendor_upscalers()) {
    std::string said;
    if (u->open(m.instance, m.gpu, m.device, reinterpret_cast<void*>(gipa),
                reinterpret_cast<void*>(vkGetDeviceProcAddr), said)) {
      m.vendors.push_back(u);
      m.caps.vendor_upscalers +=
          (m.caps.vendor_upscalers.empty() ? "" : " ") + std::string(u->name);
    } else {
      m.caps.vendor_why +=
          (m.caps.vendor_why.empty() ? "" : "; ") + std::string(u->name) + ": " + said;
    }
  }
  return std::unique_ptr<VulkanSide>(new VulkanSide(std::move(impl)));
}

bool VulkanSide::can_share(const Device& dawn) const {
  return dawn.features.has(Feature::shared_texture) && impl_->caps.share_semaphores;
}

VulkanSide::ImageId VulkanSide::make_image(uint32_t width, uint32_t height, std::string* why,
                                           SideImageUse use) {
  Impl& m = *impl_;
  Image im;
  im.info = std::make_unique<ImageInfo>();
  im.storage = use == SideImageUse::compute;
  im.hdr = use == SideImageUse::hdr;
  im.depth = use == SideImageUse::depth;
  im.motion = use == SideImageUse::motion;
  im.info->fill(width, height, use, m.family, m.async ? m.compute_family : VK_QUEUE_FAMILY_IGNORED);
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

bool VulkanSide::read_back(ImageId id, std::vector<uint8_t>* rgba, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(id);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to read.";
    return false;
  }
  const VkExtent3D e = im->info->create.extent;
  const VkDeviceSize bytes = VkDeviceSize{e.width} * e.height * (im->hdr ? 8 : 4);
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

bool VulkanSide::write_image(ImageId id, std::span<const uint8_t> rgba, std::string* why) {
  Impl& m = *impl_;
  Image* im = m.get(id);
  if (im == nullptr || im->handed_over) {
    *why = "That image is not the side path's to write.";
    return false;
  }
  const VkExtent3D e = im->info->create.extent;
  const VkDeviceSize bytes = VkDeviceSize{e.width} * e.height * (im->hdr ? 8 : 4);
  if (rgba.size() != bytes) {
    *why = "The pixels written do not cover the side image exactly.";
    return false;
  }
  VkBufferCreateInfo bi{};
  bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
  bi.size = bytes;
  bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
  VkBuffer buffer = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  if (m.vkCreateBuffer(m.device, &bi, nullptr, &buffer) != VK_SUCCESS) {
    *why = "The Vulkan side path could not make an upload buffer.";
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
  if (!ok) *why = "The Vulkan side path could not allocate upload memory.";
  void* mapped = nullptr;
  if (ok && m.vkMapMemory(m.device, memory, 0, bytes, 0, &mapped) == VK_SUCCESS) {
    std::memcpy(mapped, rgba.data(), rgba.size());
    m.vkUnmapMemory(m.device, memory);
  } else if (ok) {
    *why = "The Vulkan side path could not map its upload memory.";
    ok = false;
  }
  ok = ok && m.run(
                 [&](VkCommandBuffer cb) {
                   m.barrier(cb, *im, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
                             VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT);
                   VkBufferImageCopy copy{};
                   copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
                   copy.imageExtent = e;
                   m.vkCmdCopyBufferToImage(cb, buffer, im->image,
                                            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
                 },
                 why, im);
  m.vkDestroyBuffer(m.device, buffer, nullptr);
  m.vkFreeMemory(m.device, memory, nullptr);
  return ok;
}

void VulkanSide::drop_image(ImageId id) {
  Impl& m = *impl_;
  vk_side::Image* im = m.get(id);
  if (im == nullptr || im->handed_over) return;
  m.vkQueueWaitIdle(m.queue);
  if (m.compute_queue != VK_NULL_HANDLE) m.vkQueueWaitIdle(m.compute_queue);
  for (VkSemaphore w : im->waits) m.vkDestroySemaphore(m.device, w, nullptr);
  if (im->storage_view != VK_NULL_HANDLE) m.vkDestroyImageView(m.device, im->storage_view, nullptr);
  m.vkDestroyImage(m.device, im->image, nullptr);
  m.vkFreeMemory(m.device, im->memory, nullptr);
  *im = vk_side::Image{};  // the slot stays, empty: ids are indices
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
  *why = "On Apple the side path is Metal (MetalSide), not Vulkan.";
#elif defined(_WIN32)
  *why = "On Windows the side path is Direct3D 12 (D3D12Side), not Vulkan.";
#else
  *why = "This build has no native side path (built without the Vulkan headers).";
#endif
  return nullptr;
}

bool VulkanSide::can_share(const Device&) const { return false; }
VulkanSide::ImageId VulkanSide::make_image(uint32_t, uint32_t, std::string*, SideImageUse) {
  return 0;
}
bool VulkanSide::clear(ImageId, const float*, std::string*) { return false; }
bool VulkanSide::read_back(ImageId, std::vector<uint8_t>*, std::string*) { return false; }
bool VulkanSide::write_image(ImageId, std::span<const uint8_t>, std::string* why) {
  *why = "This build has no Vulkan side path.";
  return false;
}
void VulkanSide::drop_image(ImageId) {}
wgpu::Texture VulkanSide::share(ImageId, Device&, std::string*) { return {}; }
bool VulkanSide::give_back(ImageId, Device&, std::string*) { return false; }

#endif

}  // namespace ge::gpu