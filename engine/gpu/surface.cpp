// The surface's creation from each kind of native handle, its format and present-mode choice,
// and the stale-surface recovery.
//
// ge:summary Surface creation per window system, format and present-mode choice, recovery
// ge:keywords gpu surface-source-xlib surface-source-wayland surface-source-metal-layer
// ge:keywords surface-source-windows-hwnd get-current-texture outdated lost
// ge:skill gpu
// ge:test tests/platform_window_test.cpp
#include "gpu/surface.hpp"

#include "core/output.hpp"

namespace ge::gpu {

namespace out = core::output;

namespace {
// The swap chain's format as `gpu_features` names it.
const char* format_name(wgpu::TextureFormat f) {
  switch (f) {
    case wgpu::TextureFormat::RGBA16Float:
      return "RGBA16Float";
    case wgpu::TextureFormat::BGRA8Unorm:
      return "BGRA8Unorm";
    case wgpu::TextureFormat::RGBA8Unorm:
      return "RGBA8Unorm";
    default:
      return "another format";
  }
}
}  // namespace

bool Surface::create(Device& device, const platform::NativeWindow& w, bool hdr) {
  using Kind = platform::NativeWindow::Kind;
  wgpu::SurfaceDescriptor desc{};
#if defined(__EMSCRIPTEN__)
  // The browser's only surface is a canvas on the page.
  wgpu::EmscriptenSurfaceSourceCanvasHTMLSelector canvas{};
  if (w.kind != Kind::canvas || w.canvas == nullptr) {
    out::error(
        "gpu: a web build draws only to a canvas; pass NativeWindow{Kind::canvas, ... "
        "canvas = \"#view\"}; skill: gpu.");
    return false;
  }
  canvas.selector = w.canvas;
  desc.nextInChain = &canvas;
#else
  wgpu::SurfaceSourceXlibWindow xlib{};
  wgpu::SurfaceSourceWaylandSurface wayland{};
  wgpu::SurfaceSourceMetalLayer metal{};
  wgpu::SurfaceSourceWindowsHWND hwnd{};
  switch (w.kind) {
    case Kind::x11:
      xlib.display = w.display;
      xlib.window = w.x11_window;
      desc.nextInChain = &xlib;
      break;
    case Kind::wayland:
      wayland.display = w.display;
      wayland.surface = w.surface;
      desc.nextInChain = &wayland;
      break;
    case Kind::metal:
      metal.layer = w.metal_layer;
      desc.nextInChain = &metal;
      break;
    case Kind::win32:
      hwnd.hinstance = w.instance;
      hwnd.hwnd = w.surface;
      desc.nextInChain = &hwnd;
      break;
    case Kind::canvas:
    case Kind::none:
      out::error(
          "gpu: a surface for a window with no native handles (Kind::none, or a canvas "
          "outside a web build); the platform layer could not read them, see its error "
          "line; skill: platform.");
      return false;
  }
#endif
  desc.label = "ge.surface";
  surface_ = device.instance.CreateSurface(&desc);
  if (!surface_) {
    out::error("gpu: CreateSurface failed for the window's handles; skill: gpu.");
    return false;
  }
  wgpu::SurfaceCapabilities caps;
  surface_.GetCapabilities(device.adapter, &caps);
  format_ = caps.formatCount ? caps.formats[0] : wgpu::TextureFormat::BGRA8Unorm;
  for (size_t i = 0; i < caps.formatCount; ++i) {
    // Linear light is encoded by the post pass, so the surface takes its bytes as written.
    if (caps.formats[i] == wgpu::TextureFormat::BGRA8Unorm ||
        caps.formats[i] == wgpu::TextureFormat::RGBA8Unorm) {
      format_ = caps.formats[i];
      break;
    }
  }
  if (hdr) {  // HDR: a 16-bit float swap chain in linear light, where the surface has one
    for (size_t i = 0; i < caps.formatCount; ++i)
      if (caps.formats[i] == wgpu::TextureFormat::RGBA16Float) format_ = caps.formats[i];
    if (format_ != wgpu::TextureFormat::RGBA16Float)
      out::info("gpu: HDR asked for, but this surface has no 16-bit float swap chain: SDR output");
  }
  device.shown.format = format_name(format_);
  return true;
}

void Surface::configure_unlocked(Device& device, uint32_t width, uint32_t height) {
  unlocked_ = true;
  configure(device, width, height, false);
}

const char* Surface::present_mode() const {
  return mode_ == wgpu::PresentMode::Immediate ? "immediate"
         : mode_ == wgpu::PresentMode::Mailbox ? "mailbox"
                                               : "fifo";
}

void Surface::configure(Device& device, uint32_t width, uint32_t height, bool vsync) {
  width_ = width;
  height_ = height;
  if (vsync) unlocked_ = false;  // vsync on ends an unlocked run
  vsync_ = vsync;
  if (side_) {
    side_configure();
    return;
  }
  if (width == 0 || height == 0) return;  // minimised: nothing to present to
  mode_ = wgpu::PresentMode::Fifo;
  if (!vsync) {
    wgpu::SurfaceCapabilities caps;
    surface_.GetCapabilities(device.adapter, &caps);
    const wgpu::PresentMode order[2] = {
        unlocked_ ? wgpu::PresentMode::Immediate : wgpu::PresentMode::Mailbox,
        unlocked_ ? wgpu::PresentMode::Mailbox : wgpu::PresentMode::Immediate};
    for (const wgpu::PresentMode want : order) {
      bool has = false;
      for (size_t i = 0; i < caps.presentModeCount; ++i) has = has || caps.presentModes[i] == want;
      if (has) {
        mode_ = want;
        break;
      }
    }
  }
  wgpu::SurfaceConfiguration config{};
  config.device = device.device;
  config.format = format_;
  config.usage = wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::CopySrc;
  config.width = width;
  config.height = height;
  config.presentMode = mode_;
  surface_.Configure(&config);
}

wgpu::TextureView Surface::acquire(Device& device) {
  current_ = nullptr;
  if (width_ == 0 || height_ == 0) return nullptr;
  if (side_) return side_acquire() ? current_.CreateView() : nullptr;
  wgpu::SurfaceTexture st;
  surface_.GetCurrentTexture(&st);
  switch (st.status) {
    case wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal:
    case wgpu::SurfaceGetCurrentTextureStatus::SuccessSuboptimal:
      current_ = st.texture;
      return st.texture.CreateView();
    case wgpu::SurfaceGetCurrentTextureStatus::Timeout:
      return nullptr;
    case wgpu::SurfaceGetCurrentTextureStatus::Outdated:
    case wgpu::SurfaceGetCurrentTextureStatus::Lost:
      configure(device, width_, height_, vsync_);
      return nullptr;
    default:
      out::error(
          "gpu: the surface's texture could not be acquired (an error status); the "
          "device's error line says why; skill: gpu.");
      return nullptr;
  }
}

void Surface::present(std::vector<uint8_t>* shown) {
  if (side_) {
    if (current_) side_present(shown);
    current_ = nullptr;
    return;
  }
#if !defined(__EMSCRIPTEN__)
  surface_.Present();  // the browser shows the canvas itself when the frame's task returns
#endif
  current_ = nullptr;
}

Target Surface::frame_target() const {
  Target t;
  t.name = "surface";
  t.texture = current_;
  t.format = format_;
  t.width = width_;
  t.height = height_;
  t.hdr_white = hdr_white_;
  return t;
}

}  // namespace ge::gpu
