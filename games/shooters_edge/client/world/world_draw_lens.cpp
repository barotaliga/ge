// A FILM'S LENS IN THE WORLD'S FRAME (world_draw_internal.hpp): the blur before and behind what a
// film's camera is focused on (FxFrame::lens, from the film's focal length, aperture and focus),
// by the engine's depth of field (render/dof.hpp) in the modern look. Its passes and a post pass
// that reads them are made by the first frame that asks; play never does.
//
// ge:summary A film camera's depth of field in the world's frame, made when one first asks
// ge:keywords movie film lens depth-of-field dof focus aperture bokeh prepare_film_lens
// ge:skill render shooter
// ge:test tests/shooters_edge_movie_footage_test.cpp
#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "render/dof.hpp"
#include "shooters_edge/client/world/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace gr = ge::render;

void bind_film_lens(ge::gpu::Device& d, WorldDraw& f, const wgpu::TextureView inputs[2]) {
  if (!f.lens_made) return;
  gr::create_dof_targets(d, f.lens, uint32_t(f.seen.w), uint32_t(f.seen.h), inputs,
                         f.targets.depth_view);
  gr::PostReads reads;
  reads.depth = f.targets.depth_view;
  reads.dof = f.lens.view;
  for (int k = 0; k < 2; ++k)
    f.post_group[kPostLens][k] =
        gr::post_group(d, f.post[kPostLens], inputs[k], f.bloom.view, nullptr, reads);
}

int prepare_film_lens(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx, int p) {
  if (p != 1 || !gr::dof_on(fx.lens)) return p;
  if (!f.lens_made) {
    GE_ZONE("load.lens");
    const bool in_load = d.loading;
    if (!in_load) ge::gpu::begin_load(d);
    gr::create_dof_pipelines(d, f.pipelines, f.lens, f.layout);
    gr::PostSettings ps = look::post_settings(look::Look::modern, *f.picture);
    ps.look.sharpen = 1;  // compiled in, as the other two's
    ps.dof = true;
    gr::create_post(d, f.pipelines, f.post[kPostLens], f.layout, f.format, ps);
    f.pipelines.finish(d);  // a pipeline that fails is said by the set
    if (!in_load) ge::gpu::end_load(d);
    gr::set_grade(d, f.post[kPostLens], look::gamma_grade(gr::identity_grade(), f.gamma));
    f.sharpen = -1;  // set again, for this one too
    f.hdr_white = -1;
    f.lens_made = true;
    make_targets(d, f);
  }
  gr::set_dof(d, f.lens, fx.lens);
  return kPostLens;
}

}  // namespace shooters_edge::client::detail::world_draw
