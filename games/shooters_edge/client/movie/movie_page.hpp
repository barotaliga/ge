// A FILM'S PAGE WITH THE GAME'S FIGURES ON IT (docs/movies.md § Pages, titles and transitions):
// drawn in the studio (movie_studio.hpp), where nothing else is, and laid over the page's colour or
// picture where they were drawn.
//
// ge:summary A film page's figures laid over the page's colour or picture, the words over them
// ge:keywords movie page title-page page-sheet draw_page composite
// ge:skill render movie shooter
// ge:test tests/shooters_edge_movie_set_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "gpu/target.hpp"
#include "movie/moment.hpp"
#include "render/frame.hpp"
#include "render/ui_pass.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "ui/draw.hpp"
#include "ui/image.hpp"

namespace shooters_edge::client {

inline constexpr uint32_t kPageDrawnMost = 7680;  // px: wider, a page is drawn at its own size

// The page under the figures: its colour, its picture (null: none) and the film's own shape.
void draw_page(const ge::movie::Page& page, const ge::ui::Image* picture, double shape,
               ge::ui::DrawList& list);

class PageSheet {
 public:
  // What the studio's world is drawn into for a page `width` by `height`, twice its size.
  const ge::gpu::Target& drawn(ge::gpu::Device& device, uint32_t width, uint32_t height,
                               wgpu::TextureFormat format);
  // That, over `under` and below `overlay`, into `to`. False with the reason.
  bool lay(ge::gpu::Device& device, const WorldDepth& depth, const ge::ui::DrawList& under,
           const ge::ui::DrawList& overlay, const wgpu::TextureView& to, std::string& error);
  // A page nobody stands on, which `overlay` covers whole, into `to`.
  bool fill(ge::gpu::Device& device, const ge::ui::DrawList& overlay, uint32_t width,
            uint32_t height, wgpu::TextureFormat format, const wgpu::TextureView& to,
            std::string& error);

 private:
  void words(ge::gpu::Device& device, const ge::ui::DrawList& list, uint32_t width, uint32_t height,
             const wgpu::TextureView& to);
  bool build(ge::gpu::Device& device, wgpu::TextureFormat format);

  ge::gpu::Target drawn_;
  uint32_t width_ = 0, height_ = 0;
  wgpu::TextureFormat format_ = wgpu::TextureFormat::Undefined;  // the pipelines are made for
  bool built_ = false;
  ge::gpu::PipelineSet pipelines_;
  uint32_t p_over_ = 0;
  wgpu::BindGroupLayout layout_;
  wgpu::Buffer uniform_;
  ge::render::UiPass ui_;
  ge::render::FrameRecorder rec_;
};

}  // namespace shooters_edge::client
