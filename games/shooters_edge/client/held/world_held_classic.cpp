// THE HELD WEAPON OVER THE CLASSIC PICTURE OF A 46 MAP (draw_classic_picture): one of our own
// weapons (`cr_items se`) in a game whose classic look is its materials' picture. That picture
// draws the game's own weapon as one of its things and leaves ours to the window's hand, so it is
// drawn here, on a picture of its own through the view model's lens, and laid over the frame under
// the 2D.
//
// Everything it needs is made by the first frame with such a weapon to draw: a classic load makes
// none of the engine's frame, and a player with the game's own weapons never pays for it.
//
// ge:summary Our held weapon drawn over a 46 map's classic picture, made at the first one shown
// ge:keywords held-weapon classic-picture quality-0 r_quality cr_items view-model own-weapons
// ge:keywords encode_viewmodel_resolved ui_texture world-draw
// ge:skill render shooter
// ge:test tests/shooters_edge_held_classic_test.cpp
#include <cstdint>
#include <span>

#include "gpu/target.hpp"
#include "prof/zones.hpp"
#include "render/ui_pass.hpp"
#include "render/viewmodel.hpp"
#include "shooters_edge/client/world/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace {

void make_held_classic(ge::gpu::Device& d, WorldDraw& f) {
  GE_ZONE("load.effects.held");
  HeldClassic& h = f.held_classic;
  h.made = true;
  const bool in_load = d.loading;
  if (!in_load) ge::gpu::begin_load(d);
  // The view model's pipelines read the frame's group, which is made off a sky: its tables alone.
  f.skypass.noise_later = f.skypass.faces_later = true;
  gr::create_sky(d, f.pipelines, f.skypass, f.uniforms, f.layout);
  h.frame = gr::frame_group(d, f.layout, f.uniforms, f.skypass);
  gr::create_ui_pass(d, f.pipelines, h.over, f.format);
  gr::HeldSettings settings;
  settings.resolved = true;
  f.has_held = gr::create_viewmodel(d, f.pipelines, f.held, f.layout, f.weapons, settings);
  f.pipelines.finish(d);  // a pipeline that fails is said by the set
  if (!in_load) ge::gpu::end_load(d);
}

}  // namespace

void encode_held_classic(ge::gpu::Device& d, WorldDraw& f, const gr::FrameView& view,
                         const FxFrame& fx, const shooters_edge::view::HandFrame* held,
                         double hdr_white, wgpu::CommandEncoder& e,
                         const wgpu::TextureView& target) {
  if (held == nullptr || !held->drawn || f.weapons.empty() || f.seen.w <= 0 || f.seen.h <= 0) {
    f.held_fresh = true;
    return;
  }
  // Another game's weapon is among the things the picture drew.
  if (!fx.lent_hand.model.empty() && materials_draw_hand(*f.materials, fx.lent_hand.model)) return;
  HeldClassic& h = f.held_classic;
  if (!h.made) make_held_classic(d, f);
  if (!f.has_held) return;
  GE_ZONE("world.held_classic");
  const auto w = static_cast<uint32_t>(f.seen.w), tall = static_cast<uint32_t>(f.seen.h);
  if (h.picture.width != w || h.picture.height != tall) {
    h.picture = ge::gpu::create_target(d, "shooters_edge.held-classic", w, tall);
    h.depth = gr::make_texture(d, "shooters_edge.held-classic-depth", w, tall, 1, gr::kDepthFormat,
                               wgpu::TextureUsage::RenderAttachment);
    h.depth_view = h.depth.CreateView();
    h.key.width = f.seen.w;
    h.key.height = f.seen.h;
    gr::ui_texture(d, h.over, &h.key, h.picture.view, w, tall);
  }
  gr::fill_uniforms(f.staged, view, w, tall, nullptr, nullptr);
  d.queue.WriteBuffer(f.uniforms, 0, &f.staged, sizeof f.staged);
  gr::HeldDraw draw = held_draw(f, *held, view, false, fx, {});
  draw.material = false;
  draw.smooth = true;  // between texels, as the materials' own pictures are read
  gr::prepare_viewmodel(d, f.held, std::span<const gr::HeldDraw>(&draw, 1), view, w, tall);
  gr::encode_viewmodel_resolved(f.held, f.pipelines, f.rec, e, h.picture.view, h.depth_view, w,
                                tall, h.frame);
  h.list.begin(static_cast<int>(f.out_w), static_cast<int>(f.out_h));
  ge::ui::Box box;
  box.rect = {static_cast<float>(f.seen.x), static_cast<float>(f.seen.y),
              static_cast<float>(f.seen.w), static_cast<float>(f.seen.h)};
  box.image = &h.key;
  box.uv = {0, 0, static_cast<float>(f.seen.w), static_cast<float>(f.seen.h)};
  box.nearest = true;
  box.feather = 0;
  h.list.box(box);
  h.over.hdr_white = static_cast<float>(hdr_white);
  gr::prepare_ui(d, h.over, h.list, f.out_w, f.out_h);
  gr::encode_ui(h.over, f.pipelines, f.rec, e, target);
}

}  // namespace shooters_edge::client::detail::world_draw
