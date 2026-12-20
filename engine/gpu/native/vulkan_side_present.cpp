// The native presenter on the Vulkan side device (vulkan_side.hpp § THE NATIVE PRESENTER): the
// instance's surface extensions, a surface from the platform's window (or none: headless), its
// swap chain, and each frame a side image copied into the swap chain's next image and queued.
// Elsewhere (no Vulkan side device in the build) every call answers that it cannot.
//
// ge:summary Native presenter: the Vulkan side device's own swap chain shows a side image
// ge:keywords gpu native-side-path native-presenter vulkan swapchain surface headless-surface
// ge:keywords present blit vsync mailbox fifo make_presenter vulkan_side_present
// ge:skill gpu
// ge:test tests/gpu_vulkan_side_present_test.cpp
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "gpu/native/native_caps.hpp"
#include "gpu/native/vulkan_side_impl.hpp"

namespace ge::gpu {

#if defined(GE_GPU_NATIVE_VULKAN) && !defined(_WIN32) && !defined(__APPLE__)

namespace {

// The window systems' surface infos, laid out as Vulkan's platform headers lay them out, so the
// side path includes no X11 or Wayland header (the sTypes are core).
struct XlibSurfaceInfo {
  VkStructureType type = VK_STRUCTURE_TYPE_XLIB_SURFACE_CREATE_INFO_KHR;
  const void* next = nullptr;
  VkFlags flags = 0;
  void* display = nullptr;
  unsigned long window = 0;
};
struct WaylandSurfaceInfo {
  VkStructureType type = VK_STRUCTURE_TYPE_WAYLAND_SURFACE_CREATE_INFO_KHR;
  const void* next = nullptr;
  VkFlags flags = 0;
  void* display = nullptr;
  void* surface = nullptr;
};
using CreateSurface = VkResult(VKAPI_PTR*)(VkInstance, const void*, const VkAllocationCallbacks*,
                                           VkSurfaceKHR*);

constexpr const char* kSurfaceKinds[] = {"VK_EXT_headless_surface", "VK_KHR_xlib_surface",
                                         "VK_KHR_wayland_surface"};

VkSurfaceKHR make_surface(PFN_vkGetInstanceProcAddr gipa, VkInstance inst,
                          const platform::NativeWindow& from, std::string* why) {
  using Kind = platform::NativeWindow::Kind;
  VkSurfaceKHR surface = VK_NULL_HANDLE;
  VkResult made = VK_ERROR_EXTENSION_NOT_PRESENT;
  switch (from.kind) {
    case Kind::none: {
      const auto create = reinterpret_cast<CreateSurface>(gipa(inst, "vkCreateHeadlessSurfaceEXT"));
      VkHeadlessSurfaceCreateInfoEXT info{};
      info.sType = VK_STRUCTURE_TYPE_HEADLESS_SURFACE_CREATE_INFO_EXT;
      if (create != nullptr) made = create(inst, &info, nullptr, &surface);
      break;
    }
    case Kind::x11: {
      const auto create = reinterpret_cast<CreateSurface>(gipa(inst, "vkCreateXlibSurfaceKHR"));
      XlibSurfaceInfo info;
      info.display = from.display;
      info.window = static_cast<unsigned long>(from.x11_window);
      if (create != nullptr) made = create(inst, &info, nullptr, &surface);
      break;
    }
    case Kind::wayland: {
      const auto create = reinterpret_cast<CreateSurface>(gipa(inst, "vkCreateWaylandSurfaceKHR"));
      WaylandSurfaceInfo info;
      info.display = from.display;
      info.surface = from.surface;
      if (create != nullptr) made = create(inst, &info, nullptr, &surface);
      break;
    }
    case Kind::metal:
    case Kind::win32:
    case Kind::canvas:
      break;  // not this side device's windows
  }
  if (made != VK_SUCCESS) {
    *why = "The GPU's Vulkan driver cannot show frames in this kind of window.";
    return VK_NULL_HANDLE;
  }
  return surface;
}

// How well a surface format takes the copy: an 8-bit unorm one keeps the bits (an sRGB one would
// encode them again); BGRA ranks first as the order most windows show directly; scRGB above both
// where HDR is asked for. 0: unusable.
int format_rank(const VkSurfaceFormatKHR& f, bool hdr) {
  if (f.colorSpace == VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT)
    return hdr && f.format == VK_FORMAT_R16G16B16A16_SFLOAT ? 3 : 0;
  if (f.colorSpace != VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) return 0;
  if (f.format == VK_FORMAT_B8G8R8A8_UNORM) return 2;
  return f.format == VK_FORMAT_R8G8B8A8_UNORM ? 1 : 0;
}

// A Reflex marker for the presenter's frame being built.
void mark(VulkanSide::Impl& m, const vk_side::Presenter& p, VkLatencyMarkerNV what) {
  VkSetLatencyMarkerInfoNV info{};
  info.sType = VK_STRUCTURE_TYPE_SET_LATENCY_MARKER_INFO_NV;
  info.presentID = p.frame;
  info.marker = what;
  m.vkSetLatencyMarkerNV(m.device, p.swapchain, &info);
}

}  // namespace

namespace vk_side {

void anti_lag_at(VkDevice device, AntiLagUpdate update, uint32_t stage, uint64_t frame) {
  AntiLagStage at{};
  at.stage = stage;
  at.frame = frame;
  AntiLagData data{};
  data.mode = 1;
  data.stage = &at;
  update(device, &data);
}

}  // namespace vk_side

std::vector<const char*> vk_side::surface_extensions(PFN_vkGetInstanceProcAddr gipa) {
  const auto list = reinterpret_cast<PFN_vkEnumerateInstanceExtensionProperties>(
      gipa(nullptr, "vkEnumerateInstanceExtensionProperties"));
  std::vector<const char*> out;
  if (list == nullptr) return out;
  uint32_t n = 0;
  list(nullptr, &n, nullptr);
  std::vector<VkExtensionProperties> have(n);
  list(nullptr, &n, have.data());
  const auto has = [&](const char* name) {
    for (const VkExtensionProperties& e : have)
      if (std::strcmp(e.extensionName, name) == 0) return true;
    return false;
  };
  if (!has("VK_KHR_surface")) return out;
  out.push_back("VK_KHR_surface");
  for (const char* kind : kSurfaceKinds)
    if (has(kind)) out.push_back(kind);
  if (has("VK_EXT_swapchain_colorspace")) out.push_back("VK_EXT_swapchain_colorspace");  // scRGB
  return out;
}

bool vk_side::has_instance_extension(PFN_vkGetInstanceProcAddr gipa, const char* name) {
  const auto list = reinterpret_cast<PFN_vkEnumerateInstanceExtensionProperties>(
      gipa(nullptr, "vkEnumerateInstanceExtensionProperties"));
  if (list == nullptr) return false;
  uint32_t n = 0;
  list(nullptr, &n, nullptr);
  std::vector<VkExtensionProperties> have(n);
  list(nullptr, &n, have.data());
  for (const VkExtensionProperties& e : have)
    if (std::strcmp(e.extensionName, name) == 0) return true;
  return false;
}

bool vk_side::has_device_extension(PFN_vkGetInstanceProcAddr gipa, VkInstance inst,
                                   VkPhysicalDevice gpu, const char* name) {
  const auto list = reinterpret_cast<PFN_vkEnumerateDeviceExtensionProperties>(
      gipa(inst, "vkEnumerateDeviceExtensionProperties"));
  if (list == nullptr) return false;
  uint32_t n = 0;
  list(gpu, nullptr, &n, nullptr);
  std::vector<VkExtensionProperties> have(n);
  list(gpu, nullptr, &n, have.data());
  for (const VkExtensionProperties& e : have)
    if (std::strcmp(e.extensionName, name) == 0) return true;
  return false;
}

bool VulkanSide::Impl::load_present(PFN_vkGetInstanceProcAddr gipa, PFN_vkGetDeviceProcAddr gdpa) {
  bool all = true;
#define GE_VK_PI(name)                                        \
  name = reinterpret_cast<PFN_##name>(gipa(instance, #name)); \
  all = all && (name) != nullptr;
#define GE_VK_PD(name)                                      \
  name = reinterpret_cast<PFN_##name>(gdpa(device, #name)); \
  all = all && (name) != nullptr;
  GE_VK_PRESENT_INSTANCE_FNS(GE_VK_PI)
  GE_VK_PRESENT_DEVICE_FNS(GE_VK_PD)
#undef GE_VK_PI
#undef GE_VK_PD
  if (reflex) {
#define GE_VK_PR(name) name = reinterpret_cast<PFN_##name>(gdpa(device, #name));
    GE_VK_PR(vkSetLatencySleepModeNV)
    GE_VK_PR(vkLatencySleepNV)
    GE_VK_PR(vkSetLatencyMarkerNV)
    GE_VK_PR(vkWaitSemaphores)
#undef GE_VK_PR
    reflex = vkSetLatencySleepModeNV != nullptr && vkLatencySleepNV != nullptr &&
             vkSetLatencyMarkerNV != nullptr && vkWaitSemaphores != nullptr;
  }
  present_semaphore = reinterpret_cast<PFN_vkCreateSemaphore>(gdpa(device, "vkCreateSemaphore"));
  drop_semaphore = reinterpret_cast<PFN_vkDestroySemaphore>(gdpa(device, "vkDestroySemaphore"));
  return all && present_semaphore != nullptr && drop_semaphore != nullptr;
}

void VulkanSide::Impl::drop_presenter(vk_side::Presenter& p) {
  if (p.swapchain != VK_NULL_HANDLE) vkDestroySwapchainKHR(device, p.swapchain, nullptr);
  if (p.acquired != VK_NULL_HANDLE) vkDestroyFence(device, p.acquired, nullptr);
  if (p.ready != VK_NULL_HANDLE) drop_semaphore(device, p.ready, nullptr);
  if (p.sleep != VK_NULL_HANDLE) drop_semaphore(device, p.sleep, nullptr);
  if (p.info.anti_lag) {  // the driver stops holding frames back
    vk_side::AntiLagData off{};
    anti_lag_update(device, &off);
  }
  if (p.surface != VK_NULL_HANDLE) vkDestroySurfaceKHR(instance, p.surface, nullptr);
  p = vk_side::Presenter{};
}

bool VulkanSide::can_present() const { return impl_->swapchain; }

VulkanSide::PresenterId VulkanSide::make_presenter(const platform::NativeWindow& from,
                                                   uint32_t width, uint32_t height, bool vsync,
                                                   std::string* why, bool hdr, bool low_latency) {
  Impl& m = *impl_;
  if (!m.swapchain) {
    *why = "The GPU's Vulkan driver has no swap chains for the side path.";
    return 0;
  }
  const auto gipa = reinterpret_cast<PFN_vkGetInstanceProcAddr>(vulkan_loader());
  vk_side::Presenter p;
  p.surface = make_surface(gipa, m.instance, from, why);
  if (p.surface == VK_NULL_HANDLE) return 0;
  const auto fail = [&](const char* reason) {
    *why = reason;
    m.drop_presenter(p);
    return PresenterId{0};
  };
  VkBool32 shows = VK_FALSE;
  m.vkGetPhysicalDeviceSurfaceSupportKHR(m.gpu, m.family, p.surface, &shows);
  if (!shows) return fail("The side path's queue cannot show frames in this window.");
  VkSurfaceCapabilitiesKHR caps{};
  m.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m.gpu, p.surface, &caps);
  uint32_t n = 0;
  m.vkGetPhysicalDeviceSurfaceFormatsKHR(m.gpu, p.surface, &n, nullptr);
  std::vector<VkSurfaceFormatKHR> formats(n);
  m.vkGetPhysicalDeviceSurfaceFormatsKHR(m.gpu, p.surface, &n, formats.data());
  const auto best =
      std::max_element(formats.begin(), formats.end(),
                       [hdr](const VkSurfaceFormatKHR& a, const VkSurfaceFormatKHR& b) {
                         return format_rank(a, hdr) < format_rank(b, hdr);
                       });
  if (best == formats.end() || format_rank(*best, hdr) == 0)
    return fail("The window offers no 8-bit colour format the side path can copy into.");
  const VkSurfaceFormatKHR format = *best;
  m.vkGetPhysicalDeviceSurfacePresentModesKHR(m.gpu, p.surface, &n, nullptr);
  std::vector<VkPresentModeKHR> modes(n);
  m.vkGetPhysicalDeviceSurfacePresentModesKHR(m.gpu, p.surface, &n, modes.data());
  VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;  // every surface has it
  if (!vsync) {
    for (const VkPresentModeKHR want :
         {VK_PRESENT_MODE_MAILBOX_KHR, VK_PRESENT_MODE_IMMEDIATE_KHR}) {
      bool found = false;
      for (const VkPresentModeKHR have : modes) found = found || have == want;
      if (found) {
        mode = want;
        break;
      }
    }
  }
  VkExtent2D extent = caps.currentExtent;
  if (extent.width == 0xFFFFFFFFu) {  // the surface takes the swap chain's size
    const auto clamp = [](uint32_t v, uint32_t lo, uint32_t hi) {
      return v < lo ? lo : (v > hi ? hi : v);
    };
    extent = {clamp(width, caps.minImageExtent.width, caps.maxImageExtent.width),
              clamp(height, caps.minImageExtent.height, caps.maxImageExtent.height)};
  }
  if (extent.width == 0 || extent.height == 0) return fail("The window has no area to show.");
  uint32_t count = caps.minImageCount + 1;
  if (caps.maxImageCount != 0 && count > caps.maxImageCount) count = caps.maxImageCount;
  VkSwapchainCreateInfoKHR sc{};
  sc.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
  sc.surface = p.surface;
  sc.minImageCount = count;
  sc.imageFormat = format.format;
  sc.imageColorSpace = format.colorSpace;
  sc.imageExtent = extent;
  sc.imageArrayLayers = 1;
  sc.imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                  (caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
  sc.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
  sc.preTransform = caps.currentTransform;
  sc.compositeAlpha = (caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR)
                          ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
                          : VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
  sc.presentMode = mode;
  sc.clipped = VK_TRUE;
  const bool reflex = low_latency && m.reflex;
  VkSwapchainLatencyCreateInfoNV latency{};
  latency.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_LATENCY_CREATE_INFO_NV;
  latency.latencyModeEnable = VK_TRUE;
  if (reflex) sc.pNext = &latency;
  if (!(caps.supportedUsageFlags & VK_IMAGE_USAGE_TRANSFER_DST_BIT))
    return fail("The window's swap chain cannot be copied into.");
  if (m.vkCreateSwapchainKHR(m.device, &sc, nullptr, &p.swapchain) != VK_SUCCESS)
    return fail("The GPU's Vulkan driver refused the side path's swap chain.");
  m.vkGetSwapchainImagesKHR(m.device, p.swapchain, &n, nullptr);
  p.images.resize(n);
  m.vkGetSwapchainImagesKHR(m.device, p.swapchain, &n, p.images.data());
  VkFenceCreateInfo fi{};
  fi.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
  VkSemaphoreCreateInfo si{};
  si.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
  if (m.vkCreateFence(m.device, &fi, nullptr, &p.acquired) != VK_SUCCESS ||
      m.present_semaphore(m.device, &si, nullptr, &p.ready) != VK_SUCCESS)
    return fail("The side path could not make its presenter's fence.");
  p.info.width = extent.width;
  p.info.height = extent.height;
  p.info.images = n;
  p.info.bgra = format.format == VK_FORMAT_B8G8R8A8_UNORM;
  p.info.vsync = mode == VK_PRESENT_MODE_FIFO_KHR;
  if (reflex) {  // the driver paces the frames: on, boosted, no frame cap of its own
    VkSemaphoreTypeCreateInfo type{};
    type.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO;
    type.semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE;
    VkSemaphoreCreateInfo ti{};
    ti.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
    ti.pNext = &type;
    VkLatencySleepModeInfoNV sleep_mode{};
    sleep_mode.sType = VK_STRUCTURE_TYPE_LATENCY_SLEEP_MODE_INFO_NV;
    sleep_mode.lowLatencyMode = VK_TRUE;
    sleep_mode.lowLatencyBoost = VK_TRUE;
    p.info.reflex = m.present_semaphore(m.device, &ti, nullptr, &p.sleep) == VK_SUCCESS &&
                    m.vkSetLatencySleepModeNV(m.device, p.swapchain, &sleep_mode) == VK_SUCCESS;
  }
  p.info.anti_lag = low_latency && !p.info.reflex && m.anti_lag;
  p.info.colour = format.colorSpace == VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT
                      ? PresentColour::scrgb
                      : PresentColour::sdr;
  // `shown` needs the swap chain's images readable.
  p.info_readable = (sc.imageUsage & VK_IMAGE_USAGE_TRANSFER_SRC_BIT) != 0;
  m.presenters.push_back(std::move(p));
  return static_cast<PresenterId>(m.presenters.size());
}

const PresentInfo* VulkanSide::presenter_info(PresenterId id) const {
  const Impl& m = *impl_;
  if (id == 0 || id > m.presenters.size() || m.presenters[id - 1].swapchain == VK_NULL_HANDLE)
    return nullptr;
  return &m.presenters[id - 1].info;
}

bool VulkanSide::latency_sleep(PresenterId id, std::string* why) {
  Impl& m = *impl_;
  if (id == 0 || id > m.presenters.size()) {
    *why = "That presenter is not the side path's.";
    return false;
  }
  vk_side::Presenter& p = m.presenters[id - 1];
  if (p.info.anti_lag) {  // the driver holds the frame here until it should start
    vk_side::anti_lag_at(m.device, m.anti_lag_update, 0, p.frame);
    return true;
  }
  if (!p.info.reflex) return true;
  VkLatencySleepInfoNV sleep{};
  sleep.sType = VK_STRUCTURE_TYPE_LATENCY_SLEEP_INFO_NV;
  sleep.signalSemaphore = p.sleep;
  sleep.value = ++p.slept;
  VkSemaphoreWaitInfo wait{};
  wait.sType = VK_STRUCTURE_TYPE_SEMAPHORE_WAIT_INFO;
  wait.semaphoreCount = 1;
  wait.pSemaphores = &p.sleep;
  wait.pValues = &p.slept;
  constexpr uint64_t kSecond = 1000000000ull;  // a frame never waits longer
  if (m.vkLatencySleepNV(m.device, p.swapchain, &sleep) != VK_SUCCESS ||
      m.vkWaitSemaphores(m.device, &wait, kSecond) == VK_ERROR_DEVICE_LOST) {
    *why = "The driver's low-latency pacing failed (the device may be lost).";
    return false;
  }
  return true;
}

void VulkanSide::latency_mark(PresenterId id, LatencyMark at) {
  Impl& m = *impl_;
  if (id == 0 || id > m.presenters.size() || !m.presenters[id - 1].info.reflex) return;
  constexpr VkLatencyMarkerNV kMarks[] = {
      VK_LATENCY_MARKER_SIMULATION_START_NV, VK_LATENCY_MARKER_SIMULATION_END_NV,
      VK_LATENCY_MARKER_RENDERSUBMIT_START_NV, VK_LATENCY_MARKER_RENDERSUBMIT_END_NV,
      VK_LATENCY_MARKER_INPUT_SAMPLE_NV};
  mark(m, m.presenters[id - 1], kMarks[static_cast<size_t>(at)]);
}

void VulkanSide::drop_presenter(PresenterId id) {
  Impl& m = *impl_;
  if (id == 0 || id > m.presenters.size()) return;
  m.vkQueueWaitIdle(m.queue);
  m.drop_presenter(m.presenters[id - 1]);
}

bool VulkanSide::present(PresenterId id, ImageId image_id, std::string* why,
                         std::vector<uint8_t>* shown) {
  Impl& m = *impl_;
  vk_side::Image* im = m.get(image_id);
  if (id == 0 || id > m.presenters.size() || m.presenters[id - 1].swapchain == VK_NULL_HANDLE ||
      im == nullptr || im->handed_over) {
    *why = "That presenter or image is not the side path's to show.";
    return false;
  }
  vk_side::Presenter& p = m.presenters[id - 1];
  if (shown != nullptr && !p.info_readable) {
    *why = "This window's swap chain cannot be read back.";
    return false;
  }
  uint32_t index = 0;
  const VkResult got = m.vkAcquireNextImageKHR(m.device, p.swapchain, UINT64_MAX, VK_NULL_HANDLE,
                                               p.acquired, &index);
  if (got != VK_SUCCESS && got != VK_SUBOPTIMAL_KHR) {
    *why = got == VK_ERROR_OUT_OF_DATE_KHR
               ? "The window changed: make the presenter again at its new size."
               : "The side path could not take the swap chain's next image.";
    return false;
  }
  m.vkWaitForFences(m.device, 1, &p.acquired, VK_TRUE, UINT64_MAX);
  m.vkResetFences(m.device, 1, &p.acquired);
  const VkImage target = p.images[index];
  const VkExtent3D from = im->info->create.extent;
  const VkDeviceSize bytes =
      VkDeviceSize{p.info.width} * p.info.height * (p.info.colour == PresentColour::scrgb ? 8 : 4);
  vk_side::Buffer readback;
  if (shown != nullptr && !m.host_buffer(bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, &readback)) {
    *why = "The side path could not make a read-back buffer.";
    return false;
  }
  const auto swap_barrier = [&](VkCommandBuffer cb, VkImageLayout old_layout,
                                VkImageLayout new_layout, VkAccessFlags src, VkAccessFlags dst) {
    VkImageMemoryBarrier b{};
    b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b.oldLayout = old_layout;
    b.newLayout = new_layout;
    b.srcAccessMask = src;
    b.dstAccessMask = dst;
    b.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = target;
    b.subresourceRange = vk_side::kWhole;
    m.vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0,
                           nullptr, 0, nullptr, 1, &b);
  };
  const bool ok = m.run(
      [&](VkCommandBuffer cb) {
        m.barrier(cb, *im, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                  VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                  VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                  VK_PIPELINE_STAGE_TRANSFER_BIT);
        swap_barrier(cb, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0,
                     VK_ACCESS_TRANSFER_WRITE_BIT);
        VkImageBlit blit{};
        blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        blit.srcOffsets[1] = {static_cast<int32_t>(from.width), static_cast<int32_t>(from.height),
                              1};
        blit.dstSubresource = blit.srcSubresource;
        blit.dstOffsets[1] = {static_cast<int32_t>(p.info.width),
                              static_cast<int32_t>(p.info.height), 1};
        const bool same = from.width == p.info.width && from.height == p.info.height;
        m.vkCmdBlitImage(cb, im->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, target,
                         VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
                         same ? VK_FILTER_NEAREST : VK_FILTER_LINEAR);
        VkImageLayout at = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        if (shown != nullptr) {
          swap_barrier(cb, at, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT,
                       VK_ACCESS_TRANSFER_READ_BIT);
          at = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
          VkBufferImageCopy copy{};
          copy.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
          copy.imageExtent = {p.info.width, p.info.height, 1};
          m.vkCmdCopyImageToBuffer(cb, target, at, readback.buffer, 1, &copy);
        }
        swap_barrier(cb, at, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                     VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT, 0);
      },
      why, im, p.ready);
  if (ok && shown != nullptr) {
    void* mapped = nullptr;
    m.vkMapMemory(m.device, readback.memory, 0, bytes, 0, &mapped);
    const auto* px = static_cast<const uint8_t*>(mapped);
    shown->assign(px, px + bytes);
    m.vkUnmapMemory(m.device, readback.memory);
    if (p.info.bgra)
      for (size_t i = 0; i + 3 < shown->size(); i += 4) std::swap((*shown)[i], (*shown)[i + 2]);
  }
  if (readback.buffer != VK_NULL_HANDLE) {
    m.vkDestroyBuffer(m.device, readback.buffer, nullptr);
    m.vkFreeMemory(m.device, readback.memory, nullptr);
  }
  if (!ok) return false;
  VkPresentIdKHR present_id{};
  present_id.sType = VK_STRUCTURE_TYPE_PRESENT_ID_KHR;
  present_id.swapchainCount = 1;
  present_id.pPresentIds = &p.frame;
  VkPresentInfoKHR info{};
  info.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
  if (p.info.reflex) {
    info.pNext = &present_id;
    mark(m, p, VK_LATENCY_MARKER_PRESENT_START_NV);
  }
  if (p.info.anti_lag) vk_side::anti_lag_at(m.device, m.anti_lag_update, 1, p.frame);
  info.waitSemaphoreCount = 1;
  info.pWaitSemaphores = &p.ready;
  info.swapchainCount = 1;
  info.pSwapchains = &p.swapchain;
  info.pImageIndices = &index;
  const VkResult shown_result = m.vkQueuePresentKHR(m.queue, &info);
  if (p.info.reflex) mark(m, p, VK_LATENCY_MARKER_PRESENT_END_NV);
  if (p.info.reflex || p.info.anti_lag) ++p.frame;  // the next frame's id, which its marks carry
  if (shown_result != VK_SUCCESS && shown_result != VK_SUBOPTIMAL_KHR) {
    *why = shown_result == VK_ERROR_OUT_OF_DATE_KHR
               ? "The window changed: make the presenter again at its new size."
               : "The side path's frame could not be presented.";
    return false;
  }
  return true;
}

#else  // no Vulkan side device in this build

bool VulkanSide::can_present() const { return false; }
VulkanSide::PresenterId VulkanSide::make_presenter(const platform::NativeWindow&, uint32_t,
                                                   uint32_t, bool, std::string* why, bool, bool) {
  *why = "This build has no Vulkan side path to present with.";
  return 0;
}
const PresentInfo* VulkanSide::presenter_info(PresenterId) const { return nullptr; }
bool VulkanSide::present(PresenterId, ImageId, std::string* why, std::vector<uint8_t>*) {
  *why = "This build has no Vulkan side path to present with.";
  return false;
}

bool VulkanSide::latency_sleep(PresenterId, std::string* why) {
  *why = "This build has no Vulkan side path to present with.";
  return false;
}
void VulkanSide::latency_mark(PresenterId, LatencyMark) {}
void VulkanSide::drop_presenter(PresenterId) {}

#endif

}  // namespace ge::gpu
