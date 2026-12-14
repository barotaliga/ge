// The native side path's Vulkan device, its vendors' upscalers (M105k): one frame drawn small (its
// colour, depth and motion) handed to an upscaler the device opened (DLSS), which writes the frame
// at the shown size into a storage image. Every image is checked for its use and size, taken back
// from Dawn where Dawn gave it back, put in the general layout and viewed whole for the vendor's
// recording, and the command buffer is submitted and waited on.
//
// ge:summary Native Vulkan side device: a frame upscaled by a vendor's upscaler (DLSS)
// ge:keywords gpu native-side-path vulkan dlss vendor-upscaler upscale super-resolution motion
// ge:keywords jitter side-upscale vulkan_side
// ge:skill gpu
// ge:test tests/gpu_vulkan_side_test.cpp
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "gpu/native/vendor_upscaler.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu/native/vulkan_side_impl.hpp"

namespace ge::gpu {

#if defined(GE_GPU_NATIVE_VULKAN) && !defined(_WIN32) && !defined(__APPLE__)

using vk_side::Image;

namespace {

VkExtent3D extent(const Image& im) { return im.info->create.extent; }

// What is wrong with the frame's images, or empty: each the side path's, of its use, the three
// inputs one size and the output no smaller.
std::string check(Image* colour, Image* depth, Image* motion, Image* output) {
  if (colour == nullptr || depth == nullptr || motion == nullptr || output == nullptr)
    return "An upscale needs a colour, a depth, a motion and an output image.";
  for (const Image* im : {colour, depth, motion, output})
    if (im->handed_over) return "Dawn still holds an image of the upscale: give it back first.";
  if (colour->depth || colour->motion || colour->storage)
    return "The upscale's colour must be a drawn or HDR image.";
  if (!depth->depth) return "The upscale's depth must be a depth image.";
  if (!motion->motion) return "The upscale's motion must be a motion image.";
  if (!output->hdr && !output->storage)
    return "The upscale's output must be an HDR or compute image (one storage writes reach).";
  const VkExtent3D c = extent(*colour), d = extent(*depth), v = extent(*motion),
                   o = extent(*output);
  if (c.width != d.width || c.height != d.height || c.width != v.width || c.height != v.height)
    return "The upscale's colour, depth and motion must be the same size.";
  if (o.width < c.width || o.height < c.height)
    return "The upscale's output must be at least the size of its colour.";
  return {};
}

}  // namespace

bool VulkanSide::upscale(std::string_view vendor, const SideUpscale& job, std::string* why) {
  Impl& m = *impl_;
  const VendorUpscalerVk* u = nullptr;
  for (const VendorUpscalerVk* v : m.vendors)
    if (vendor == v->name) u = v;
  if (u == nullptr) {
    *why = "The upscaler \"" + std::string(vendor) + "\" is not running on this GPU" +
           (m.caps.vendor_why.empty() ? "." : " (" + m.caps.vendor_why + ").");
    return false;
  }
  Image* colour = m.get(job.colour);
  Image* depth = m.get(job.depth);
  Image* motion = m.get(job.motion);
  Image* output = m.get(job.output);
  if (std::string bad = check(colour, depth, motion, output); !bad.empty()) {
    *why = std::move(bad);
    return false;
  }
  Image* const ims[] = {colour, depth, motion, output};
  // A view of each, made for this frame and destroyed after the wait.
  VkImageView views[4] = {};
  for (int i = 0; i < 4; i++) {
    VkImageViewCreateInfo vi{};
    vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vi.image = ims[i]->image;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = ims[i]->info->create.format;
    vi.subresourceRange = vk_side::kWhole;
    if (m.vkCreateImageView(m.device, &vi, nullptr, &views[i]) != VK_SUCCESS) {
      for (VkImageView v : views)
        if (v != VK_NULL_HANDLE) m.vkDestroyImageView(m.device, v, nullptr);
      *why = "The Vulkan side path could not view an image of the upscale.";
      return false;
    }
  }
  auto as_vendor = [&](int i) {
    const VkExtent3D e = extent(*ims[i]);
    return VendorImageVk{ims[i]->image, views[i],
                         static_cast<uint32_t>(ims[i]->info->create.format), e.width, e.height};
  };
  VendorFrameVk frame;
  frame.colour = as_vendor(0);
  frame.depth = as_vendor(1);
  frame.motion = as_vendor(2);
  frame.output = as_vendor(3);
  frame.jitter[0] = job.jitter[0];
  frame.jitter[1] = job.jitter[1];
  frame.motion_scale[0] = job.motion_scale[0];
  frame.motion_scale[1] = job.motion_scale[1];
  frame.reset = job.reset;
  frame.hdr = colour->hdr;
  frame.depth_inverted = job.depth_inverted;
  std::string said;
  bool evaluated = false;
  const bool ran = m.run_on(
      [&](VkCommandBuffer cb) {
        for (Image* im : ims)
          m.barrier(cb, *im, VK_IMAGE_LAYOUT_GENERAL,
                    VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT |
                        VK_ACCESS_SHADER_WRITE_BIT,
                    VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT,
                    VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
        evaluated = u->evaluate(m.device, cb, frame, said);
      },
      why, ims);
  for (VkImageView v : views) m.vkDestroyImageView(m.device, v, nullptr);
  if (!ran) return false;
  if (!evaluated) {
    *why = said.empty() ? "The upscaler refused the frame." : said;
    return false;
  }
  return true;
}

#else

bool VulkanSide::upscale(std::string_view, const SideUpscale&, std::string* why) {
  *why = "This build has no Vulkan side path.";
  return false;
}

#endif

}  // namespace ge::gpu
