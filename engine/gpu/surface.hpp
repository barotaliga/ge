// THE WINDOW'S SURFACE: what a frame is presented to. Made from the platform's
// `NativeWindow` handles (engine/platform/window.hpp; no SDL here), configured to the
// window's pixel size, and presented at vsync (FIFO, which every adapter has) unless asked
// otherwise. A surface that went stale (resized, minimised, its swapchain lost) is
// reconfigured by `acquire`, which then skips that frame. Between `acquire` and `present` the
// frame's texture is a `Target` a readback can copy (`frame_target`; the live capture's ring,
// gpu/readback_ring.hpp): the surface is configured with CopySrc for it.
//
// THE NATIVE PRESENTER (M105m, `present_by_side`): the window's frames shown by the Vulkan side
// device's own swap chain instead of Dawn's (gpu/native/vulkan_side.hpp), so the features that need
// the moment of the present (Reflex and Anti-Lag marks, frame generation, HDR on Vulkan) have it.
// Dawn's swap chain lets go of the window; `acquire` hands out an RGBA8 texture of the window's
// size (RGBA16Float in linear light for HDR, shown in scRGB where the window offers it and
// clamped into the 8-bit chain where not), and `present` takes it to the side device: copied into a
// shared side image in Dawn's queue where the two devices share images, read back and written in (a
// stall a frame) where they cannot, then presented. A resize remakes the side's image and swap
// chain. The rest of the frame does not change, except that pipelines are made for `format()` after
// the switch. The side device must outlive the surface.
//
// ge:summary The window surface: made from native handles, configured, acquired, presented
// ge:keywords gpu surface swapchain present vsync fifo mailbox configure acquire resize
// ge:keywords native-window x11 wayland metal-layer hwnd surface-format hdr rgba16float
// ge:skill gpu platform
// ge:test tests/platform_window_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/native/vulkan_side.hpp"
#include "gpu/target.hpp"
#include "platform/window.hpp"

namespace ge::gpu {

class Surface {
 public:
  Surface();
  ~Surface();
  Surface(Surface&&) noexcept;
  Surface& operator=(Surface&&) noexcept;

  // Make the surface for `window`. False after an error line when the handles are unusable.
  // `hdr`: a 16-bit float swap chain in linear light where the surface offers one (HDR output,
  // M105b: render/post.hpp's set_post_hdr writes it; the window's layer is the platform's
  // set_layer_hdr); else the 8-bit one, as without it. `hdr()` says which was made.
  bool create(Device& device, const platform::NativeWindow& window, bool hdr = false);
  bool hdr() const { return format_ == wgpu::TextureFormat::RGBA16Float; }
  // The SDR white an HDR frame is drawn at (frame_target's hdr_white, for its screenshots).
  void set_hdr_white(float white) { hdr_white_ = white; }
  // (Re)configure to a pixel size. `vsync` false prefers mailbox, then immediate.
  void configure(Device& device, uint32_t width, uint32_t height, bool vsync = true);
  // (Re)configure UNLOCKED: immediate first, then mailbox, then the vsync it must fall back to.
  // For a benchmark: a mailbox present still waits on the display on some platforms (Metal's
  // layer keeps its display sync under mailbox), so only immediate frees the frame rate.
  void configure_unlocked(Device& device, uint32_t width, uint32_t height);
  // The present mode in use: "fifo", "mailbox", "immediate" (for a report).
  const char* present_mode() const;

  // This frame's texture to draw into; null when the frame must be skipped (the surface was
  // stale and has been reconfigured, or the window has no area).
  wgpu::TextureView acquire(Device& device);
  // The frame shown. On the side presenter, `shown` (a test's) gets the presented pixels in RGBA
  // order; a frame the side device could not show is skipped after an error line.
  void present(std::vector<uint8_t>* shown = nullptr);

  // From now on the window's frames go through `side`'s own swap chain on `window`, at the size
  // configured (or configured next), the vsync asked for, and with Reflex or Anti-Lag where the
  // driver has one and `low_latency` asks. Works without `create` (a test's headless window,
  // `Kind::none`). With `hdr` (or a surface made HDR), the frame is RGBA16Float in linear light
  // and the side's swap chain scRGB where the window has it (`VulkanSide::presenter_info` says).
  // False with `why` in a player's words, Dawn's swap chain kept, where the side device cannot
  // present here.
  bool present_by_side(Device& device, VulkanSide& side, const platform::NativeWindow& window,
                       bool low_latency, std::string* why, bool hdr = false);
  bool by_side() const { return side_ != nullptr; }
  // The side presenter, for `VulkanSide::latency_sleep` and `latency_mark` (0 off the side).
  VulkanSide::PresenterId side_presenter() const;
  // The acquired frame's texture as a target (a null texture outside acquire..present).
  Target frame_target() const;

  wgpu::TextureFormat format() const { return format_; }
  uint32_t width() const { return width_; }
  uint32_t height() const { return height_; }

 private:
  wgpu::Surface surface_;
  wgpu::Texture current_;  // the acquired frame's texture, until present
  wgpu::TextureFormat format_ = wgpu::TextureFormat::Undefined;
  wgpu::PresentMode mode_ = wgpu::PresentMode::Fifo;
  uint32_t width_ = 0, height_ = 0;
  bool vsync_ = true;
  float hdr_white_ = 1.0f;
  bool unlocked_ = false;  // configure_unlocked's order: immediate first
  struct SideRoute;  // the native presenter's state (surface_side.cpp), set by present_by_side
  std::unique_ptr<SideRoute> side_;
  Device* device_ = nullptr;  // the device present_by_side was given (present takes none)
  void side_configure();
  bool side_acquire();
  void side_present(std::vector<uint8_t>* shown);
};

}  // namespace ge::gpu
