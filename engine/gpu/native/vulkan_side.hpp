// THE NATIVE SIDE PATH'S VULKAN DEVICE (M105m; docs/rendering.md § What Dawn does not reach): a
// VkDevice opened beside Dawn's on the same GPU, for the passes Dawn cannot draw (mesh shaders,
// shading rates, a compute queue of its own). What it draws reaches Dawn's frame as a shared
// image: the side path allocates it with exportable memory, draws into it, and hands it over;
// Dawn imports the memory (`share`) and reads it like any texture, with no copy.
//
// THE EXCHANGE, each frame: the side path draws, `share` hands the image to Dawn (its release
// signals a semaphore Dawn imports as a shared fence and waits on), Dawn's frame reads it,
// `give_back` ends Dawn's access (its fences imported as semaphores the side path's next submit
// waits on). The side path's own submits still wait for its queue to go idle. Dawn's own Vulkan
// backend needs exportable semaphores to submit work on an imported image: a driver without them
// (lavapipe, the container's software Vulkan) imports and begins access but loses the device on the
// first submit, so `can_share` answers false there and the caller keeps the Dawn-only path.
//
// ge:summary Native Vulkan device beside Dawn: images it draws, shared with Dawn's frame
// ge:keywords gpu native-side-path vulkan shared-image external-memory opaque-fd vulkan_side
// ge:keywords shared-texture-memory import begin-access clear read-back mesh-pipeline draw_mesh
// ge:keywords shared-fence semaphore give_back end-access per-frame-exchange
// ge:keywords storage-buffer push-constants make_buffer meshlet-draw
// ge:keywords variable-rate-shading vrs shading-rate fragment-shading-rate
// ge:keywords async-compute compute-queue compute_pipeline dispatch ticket read_buffer
// ge:keywords native-presenter swapchain present headless-surface make_presenter
// ge:skill gpu
// ge:test tests/gpu_vulkan_side_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/device.hpp"
#include "gpu/native/native_caps.hpp"
#include "platform/window.hpp"

namespace ge::gpu {

// What a side mesh pipeline's draws bind (VulkanSide::mesh_pipeline).
struct SideMeshInputs {
  uint32_t storage_buffers = 0;  // at most 8
  uint32_t storage_images = 0;   // at most 4, a compute pipeline's only: rgba8, after the buffers
  // Bit b set: buffer binding b is a uniform buffer (a WGSL `var<uniform>`), a compute pipeline's
  // only; the rest are storage buffers.
  uint32_t uniform_mask = 0;
  uint32_t push_bytes = 0;  // a multiple of 4, at most 128
  // Variable rate shading (M105l), a mesh pipeline's only: 1 shades every pixel; 2 or 4 shades
  // once for a 2 by 2 or 4 by 4 block, where the GPU shades at a rate per draw (`caps().vrs_draw`).
  uint32_t shading_rate = 1;
  // Depth, a mesh pipeline's only: its fragments are tested against a depth the pass keeps (less,
  // written; cleared to 1, the far plane) and the depth that wins is written out as a second
  // target, location 1 of the fragment stage (`draw_mesh`'s `depth`, an image of
  // SideImageUse::depth), so Dawn's frame can take the pass's depth after it.
  bool depth = false;
};

// What an image is made for: drawn (and sampled by Dawn, also as sRGB), written by side
// dispatches (storage usage; its views stay RGBA8, since no GPU stores to sRGB), or an HDR frame
// (RGBA16F, linear: Dawn draws it, the presenter shows it; read back as raw half floats), or a
// pass's depth written out (R32F, 0 near to 1 far; Dawn samples it as R32Float; read back as raw
// floats), or a frame's motion (RG16F: where each pixel was last frame, in pixels, Dawn draws it).
// An HDR image also takes storage writes: a vendor's upscaler writes its output into one.
enum class SideImageUse : uint8_t { draw, compute, hdr, depth, motion };

// One frame for a vendor's upscaler (`VulkanSide::upscale`): the frame drawn small and jittered,
// its depth and its motion, all the render size, and the output it writes at the shown size.
struct SideUpscale {
  uint32_t colour = 0;       // SideImageUse::hdr (linear) or draw (sRGB-encoded 8-bit)
  uint32_t depth = 0;        // SideImageUse::depth, 0 near to 1 far (or 1 near, `depth_inverted`)
  uint32_t motion = 0;       // SideImageUse::motion, render pixels from this frame to the last
  uint32_t output = 0;       // SideImageUse::hdr or compute, the shown size
  float jitter[2] = {0, 0};  // the projection's offset this frame, in render pixels
  float motion_scale[2] = {1, 1};  // what turns `motion`'s values into render pixels
  bool reset = false;              // the history means nothing (a cut, a new map)
  bool depth_inverted = false;     // reversed-z: 1 is the near plane
};

// The colour a presenter's swap chain shows: 8-bit sRGB, or scRGB (RGBA16F in extended linear
// sRGB: 1.0 is SDR white, more is brighter, on an HDR display).
enum class PresentColour : uint8_t { sdr, scrgb };

// What a presenter's swap chain came out as.
struct PresentInfo {
  uint32_t width = 0, height = 0;
  uint32_t images = 0;  // in the swap chain
  bool bgra = false;    // B8G8R8A8 (true) or R8G8B8A8 (false), both stored 8-bit unorm
  bool vsync = true;    // FIFO; false: mailbox or immediate where the surface has one
  PresentColour colour = PresentColour::sdr;  // scRGB only where asked and the window has it
  bool reflex = false;    // NVIDIA Reflex (VK_NV_low_latency2) paces and marks its frames
  bool anti_lag = false;  // AMD Anti-Lag (VK_AMD_anti_lag) holds each frame's start back
};

// The moments of a frame the vendor's low-latency mode is told of (Reflex's markers), besides the
// present's own, which `present` marks.
enum class LatencyMark : uint8_t {
  simulation_start,
  simulation_end,
  render_start,
  render_end,
  input_sample
};

class VulkanSide {
 public:
  ~VulkanSide();
  VulkanSide(const VulkanSide&) = delete;
  VulkanSide& operator=(const VulkanSide&) = delete;

  // A device on the GPU `dawn` draws on, with one queue that draws and the extensions that share
  // memory. nullptr with `why` in a player's words where there is no Vulkan, the GPU is not
  // found, or this build has no side path.
  static std::unique_ptr<VulkanSide> open(const Device& dawn, std::string* why);

  // What the GPU offers past Dawn (the probe's answer for the same GPU).
  const NativeCaps& caps() const;

  // Whether an image drawn here can be used by `dawn`'s frame: Dawn has the shared texture feature
  // and the driver has the semaphores Dawn signals on each submit that touches one.
  bool can_share(const Device& dawn) const;

  // An RGBA8 image the side path draws (or its dispatches write, `use`) and Dawn may import; its
  // handle (0 is none).
  using ImageId = uint32_t;
  ImageId make_image(uint32_t width, uint32_t height, std::string* why,
                     SideImageUse use = SideImageUse::draw);

  // Fill the image with one colour (linear 0..1) and wait for it: the first pass a test can see.
  bool clear(ImageId image, const float rgba[4], std::string* why);

  // A mesh-shader pipeline (no task stage yet) drawing into one RGBA8 target, from SPIR-V words:
  // the mesh stage's entry `main` and the fragment stage's. `inputs` says what its draws bind:
  // storage buffers at set 0, bindings 0.. (read by both stages), and push constants for the mesh
  // stage, and the rate it shades at. 0 with `why` on a GPU without mesh shaders, a coarser rate
  // where the GPU cannot shade per draw (the caller asks again at 1), or a driver that refuses.
  using PipelineId = uint32_t;
  using MeshInputs = SideMeshInputs;
  PipelineId mesh_pipeline(std::span<const uint32_t> mesh, std::span<const uint32_t> fragment,
                           std::string* why, MeshInputs inputs = {});

  // A storage buffer holding `bytes`, for a mesh draw to read (meshlets, their vertices). 0 with
  // `why` when the GPU has no memory for it.
  using BufferId = uint32_t;
  BufferId make_buffer(std::span<const uint8_t> bytes, std::string* why);

  // Clear the image to `clear_rgba`, draw `groups` mesh workgroups of `pipeline` over it with its
  // `buffers` bound in order and its push constants, and wait. The counts must match the
  // pipeline's inputs. A pipeline with depth needs `depth`, a SideImageUse::depth image of the
  // same size, cleared to 1 and written with the depth of every pixel drawn.
  bool draw_mesh(ImageId image, PipelineId pipeline, uint32_t groups, const float clear_rgba[4],
                 std::string* why, std::span<const BufferId> buffers = {},
                 std::span<const uint8_t> push = {}, ImageId depth = 0);

  // ASYNC COMPUTE (M105j). Whether dispatches run on a queue of their own, beside the drawing
  // queue (a family that computes and does not draw). Where the GPU has none they run on the
  // drawing queue instead: still returned from at once, but in turn with the draws.
  bool async_compute() const;

  // A compute pipeline from SPIR-V (entry `main`), its dispatches binding `inputs`: storage
  // buffers at set 0, bindings 0.., then storage images (rgba8, the bindings after the buffers),
  // and push constants. 0 with `why` where the driver refuses it.
  // `entry` is the entry point's name in the SPIR-V (an engine WGSL pass compiled by Tint keeps
  // its own, `ge_wgsl_spirv`).
  PipelineId compute_pipeline(std::span<const uint32_t> code, std::string* why,
                              MeshInputs inputs = {}, const char* entry = "main");

  // `groups` workgroups of `pipeline` submitted over `buffers` with `push`, returned from before
  // they end; the ticket (0 with `why` on a failure) is what `wait` blocks on. A buffer or image a
  // dispatch writes is the dispatch's until its ticket is finished: no draw or read may use it.
  // `images` are images made for compute (SideImageUse::compute) and held by the side path: a
  // pass computed here, then shared with Dawn's frame.
  using Ticket = uint32_t;
  Ticket dispatch(PipelineId pipeline, const uint32_t groups[3], std::string* why,
                  std::span<const BufferId> buffers = {}, std::span<const uint8_t> push = {},
                  std::span<const ImageId> images = {});
  // Block until the dispatch has ended (at once if it already has, or was waited on before).
  bool finish(Ticket ticket, std::string* why);

  // A buffer's bytes read back (host memory, so no copy on the GPU): a test's check, or the
  // CPU's half of work computed on the side.
  bool read_buffer(BufferId buffer, std::vector<uint8_t>* bytes, std::string* why);
  // `bytes` written over the start of a buffer (host memory): a pass's parameters for its next
  // dispatch. Not while a dispatch that reads it is in flight.
  bool write_buffer(BufferId buffer, std::span<const uint8_t> bytes, std::string* why);

  // The image's pixels read back on the side path itself (RGBA8, row after row): a test's check
  // that the native half drew what it was told, before any sharing.
  bool read_back(ImageId image, std::vector<uint8_t>* rgba, std::string* why);

  // The image handed to Dawn: a Dawn texture over the same memory (imported at the first share,
  // the same texture after), access begun, ready to sample or copy. Where both sides have shared
  // semaphores the hand-over is fenced: the side path's release signals a semaphore Dawn imports
  // as a shared fence and waits on. A null texture with `why` when Dawn refuses it.
  wgpu::Texture share(ImageId image, Device& dawn, std::string* why);
  // The image back from Dawn (its access ended) for the side path to draw again, the next frame's
  // half of the exchange: Dawn's end-of-access fences become semaphores the side path's next
  // submit on the image waits on; a fence it cannot import is waited out on Dawn's queue instead.
  bool give_back(ImageId image, Device& dawn, std::string* why);

  // A VENDOR'S UPSCALER (M105k): `vendor` ("dlss", a name `caps().vendor_upscalers` lists) makes
  // `job.output` from the small frame, its depth and motion, and waits. Its own state (history,
  // the network) is kept per pair of sizes, made at the first call and again when they change.
  // False with `why` when this vendor is not running here, an image is of the wrong use or size
  // or is Dawn's, or the vendor refuses the frame.
  bool upscale(std::string_view vendor, const SideUpscale& job, std::string* why);

  // THE NATIVE PRESENTER (M105m): a swap chain of the side device's own, shown in the game's
  // window instead of Dawn's, so the features that need the moment a frame is presented (the
  // vendors' latency marks, frame generation, HDR on Vulkan) have it. A frame Dawn drew reaches it
  // as a side image (the shared image's exchange, `give_back`); `present` copies it into the
  // swap chain's next image (scaled where the sizes differ) and queues it.
  using PresenterId = uint32_t;
  // Whether the driver has surfaces and swap chains for the side device.
  bool can_present() const;
  // A swap chain on the window (an X11 or Wayland one; `Kind::none` presents to no window, a
  // headless surface, for tests and the container), `width` by `height` where the surface lets
  // the size be chosen (the window's own size otherwise). 0 with `why` in a player's words when
  // it cannot.
  // With `hdr`, a window that offers scRGB (VK_EXT_swapchain_colorspace's extended linear sRGB in
  // RGBA16F) gets it, for HDR images (SideImageUse::hdr) shown unclamped; any other window gets
  // the 8-bit one, and `presenter_info` says which.
  // With `low_latency`, a driver with NVIDIA Reflex (VK_NV_low_latency2 and present ids) paces
  // the frames: `latency_sleep` before input, `latency_mark` at each moment, the present marked.
  // A driver with AMD Anti-Lag (VK_AMD_anti_lag) instead holds the frame back in `latency_sleep`
  // and is told of the present; it takes no marks.
  PresenterId make_presenter(const platform::NativeWindow& window, uint32_t width, uint32_t height,
                             bool vsync, std::string* why, bool hdr = false,
                             bool low_latency = false);
  // REFLEX OR ANTI-LAG. Wait until the driver says the next frame should start (call it before
  // reading the player's input); at once on a presenter without either. False with `why` on a lost
  // device.
  bool latency_sleep(PresenterId presenter, std::string* why);
  // Tell the driver a frame's moment came; nothing on a presenter without Reflex.
  void latency_mark(PresenterId presenter, LatencyMark mark);
  const PresentInfo* presenter_info(PresenterId presenter) const;
  // `image` shown: copied into the swap chain's next image and queued for presenting. With
  // `shown`, the swap chain image's pixels as presented, in RGBA order (a test's check).
  bool present(PresenterId presenter, ImageId image, std::string* why,
               std::vector<uint8_t>* shown = nullptr);

  struct Impl;

 private:
  explicit VulkanSide(std::unique_ptr<Impl> impl);
  std::unique_ptr<Impl> impl_;
};

}  // namespace ge::gpu
