// A WINDOW'S SCREENSHOT, ITS GPU HALF (docs/replays.md § Screenshots): the frame the window shows
// copied back to the CPU with no stall and handed to the screenshot writer
// (capture/screenshot.hpp), so a game's frame loop makes one call for it.
//
// Once a frame, after the frame is drawn into the surface's texture and before it is presented,
// `frame` asks the writer whether a screenshot is due; when one is, the frame is copied into a ring
// of two readbacks (gpu/readback_ring.hpp: its own command buffer, after the frame's work), and a
// copy that has come back (a frame or two later) is handed to the writer. Both slots in flight:
// the screenshot waits for the next frame rather than being lost. Each copy carries what was asked
// for before it (the writer's `due`), so a name asked while a copy is coming back is written from
// the next frame, never twice nor as an extra picture. The writer's lines (a file
// written, or why not) are printed to the console. Make it after the GPU device, so its buffers
// go before the device does; the writer and its `screenshot` command are made before the console
// runs the command line (capture/screenshot.hpp). Destroyed with a copy still in flight (the
// window closed right after the key, or `screenshot` then `quit`), it waits for that copy first:
// its map's callback holds the readback's address, so the device must outlive it, as declaring it
// after the device makes so. That last picture goes to the last frame's writer, which writes the
// pictures it still holds when it goes, so the writer must outlive the copy too: make it first.
//
// The writer is a template argument (anything with `due`, `request`, `write` and `poll`, as
// capture::Screenshots has), so the frame core takes no link on the capture library; the game
// links both.
//
// ge:summary A window's screenshot: the shown frame copied back with no stall, handed to the writer
// ge:keywords screenshot frame readback ring surface frame_target present no-stall writer
// ge:keywords screenshot-copy window f12
// ge:skill render replay
// ge:test tests/render_screenshot_copy_test.cpp
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>

#include "console/console.hpp"
#include "gpu/readback_ring.hpp"
#include "gpu/target.hpp"

namespace ge::render {

// An HDR frame's screenshot is written in SDR (clamped at white); this line says what the frame
// held past white: "screenshot: HDR frame, brightest 4.20 times SDR white, 3.1% of it above white".
inline std::string hdr_line(const gpu::Image& img) {
  char b[128];
  std::snprintf(b, sizeof b,
                "screenshot: HDR frame, brightest %.2f times SDR white, %.1f%% of it above white "
                "(the picture is saved clamped at white)",
                static_cast<double>(img.peak), static_cast<double>(img.above_white) * 100.0);
  return b;
}

class ScreenshotCopy {
 public:
  ScreenshotCopy() = default;
  ScreenshotCopy(const ScreenshotCopy&) = delete;
  ScreenshotCopy& operator=(const ScreenshotCopy&) = delete;
  ~ScreenshotCopy() {
    if (device_ == nullptr) return;
    ring_.drain(*device_, picture_, [this](gpu::Image& img, uint64_t) { write_(writer_, img); });
  }

  // `shown`: the frame as drawn (`Surface::frame_target()` between acquire and present).
  template <class Writer>
  void frame(gpu::Device& device, const gpu::Target& shown, Writer& writer,
             console::Console& console) {
    device_ = &device;
    writer_ = &writer;
    write_ = [](void* w, gpu::Image& img) {
      static_cast<Writer*>(w)->write(img.width, img.height, img.rgba);
    };
    // A copy is started only with a slot free for it, so what the writer gives this copy (its
    // names) goes to the picture this frame is; a copy that cannot be made hands it back.
    if (ring_.in_flight() < ring_.slots() && writer.due() && !ring_.capture(device, shown, 0)) {
      if constexpr (requires { writer.retry(); })
        writer.retry();
      else
        writer.request();
    }
    ring_.poll(device, picture_, [&writer, &console](gpu::Image& img, uint64_t) {
      writer.write(img.width, img.height, img.rgba);
      if (img.peak > 0) console.print(hdr_line(img));
    });
    for (const std::string& line : writer.poll()) console.print(line);
  }

 private:
  gpu::ReadbackRing ring_{2};
  gpu::Image picture_;             // the copy that came back, its storage reused
  gpu::Device* device_ = nullptr;  // the last frame's: what a copy still in flight is waited on
  void* writer_ = nullptr;         // the last frame's writer: where that copy goes
  void (*write_)(void*, gpu::Image&) = nullptr;
};

}  // namespace ge::render
