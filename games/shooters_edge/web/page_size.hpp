// THE PICTURE AT THE SIZE THE PAGE SHOWS IT (docs/hub.md § The picture's size): the hub's Theatre
// and Fullscreen buttons, and a window dragged in either, ask for another number of pixels, at any
// aspect. Asked once a frame, before anything reads the size: when it changed, the surface is
// configured anew and each world's targets are made again. What is laid out for the picture (the
// overlay, the touch controls) follows the size its caller holds.
//
//   if (follow_page_size(canvas, *device, surface, w, h, {world.get()})) { ...lay out again... }
//
// ge:summary The web pages' picture follows the page's size: the surface and the worlds' targets
// ge:keywords web page-size resize theatre fullscreen canvas_resized follow_page_size
// ge:skill net render
#pragma once

#include <cstdint>
#include <initializer_list>

#include "gpu/device.hpp"
#include "gpu/surface.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "web/browser.hpp"

namespace shooters_edge::web {

// True when the page asked for another size, now in `w` and `h`. A world not made yet is null.
inline bool follow_page_size(const char* canvas, ge::gpu::Device& device, ge::gpu::Surface& surface,
                             uint32_t& w, uint32_t& h,
                             std::initializer_list<client::WorldDraw*> worlds) {
  if (!ge::web::canvas_resized(canvas, w, h)) return false;
  surface.configure(device, w, h);
  for (client::WorldDraw* world : worlds)
    if (world != nullptr) client::resize_world(device, *world, w, h);
  return true;
}

}  // namespace shooters_edge::web
