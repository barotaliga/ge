// THE SCREEN BEFORE A BROADCAST'S FIRST PICTURE where there is no window's title to draw it on (the
// web viewer; docs/tv.md § Before the first block): the game's own console background with one line
// in its middle (tv_live.hpp's `tv_waiting_line`), in the game's own letters.
//
// The game is the one the stream's header names; before the header came, the first game of the
// build whose pictures the packs carry (a hub's page hands the viewer one game's packs). With no
// such pictures the line is in the engine's own letters over black.
//
// ge:summary The canvas before a live broadcast starts: the game's console background and the line
// ge:keywords tv live starts-in countdown waiting web viewer canvas conback before-first-block
// ge:skill net ui replay
// ge:test tests/shooters_edge_tv_live_test.cpp
#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "gpu/device.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "tv/node.hpp"

namespace shooters_edge::client {

class TvWaitingScreen {
 public:
  TvWaitingScreen();
  ~TvWaitingScreen();
  TvWaitingScreen(const TvWaitingScreen&) = delete;
  TvWaitingScreen& operator=(const TvWaitingScreen&) = delete;

  // `line` drawn over `target` whole, w x h of `format`; the pictures read on the first call and
  // again when the header names a game other than the one shown.
  void draw(ge::gpu::Device& device, const SearchPath& files, const ge::tv::Watch& watch,
            std::string_view line, const wgpu::TextureView& target, wgpu::TextureFormat format,
            uint32_t w, uint32_t h);

 private:
  struct Drawn;
  std::unique_ptr<Drawn> drawn_;
};

}  // namespace shooters_edge::client
