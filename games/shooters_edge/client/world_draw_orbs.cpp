// THE ENERGY BALLS HANDED TO THEIR PASS (client/world_draw.hpp's frame): this frame's balls of
// light, as the effects flew them (world_fx_orbs.cpp), staged from the eye. Nothing is kept between
// frames; a map loaded in the classic look makes the pass at the first ball it has to draw.
//
// The blasts gone off under water are handed on beside them (render/gas_globe.hpp), each once, lit
// as the water round it is.
//
// ge:summary The frame's energy balls and blasts under water handed to the engine's passes for them
// ge:keywords orbs prepare_world_orbs energy-ball plasma bolt bfg late-pass prepare_world_globes
// ge:keywords gas-globe underwater-explosion
// ge:skill render shooter
// ge:test tests/shooters_edge_trails_test.cpp
#include "gpu/device.hpp"
#include "prof/zones.hpp"
#include "render/gas_globe.hpp"
#include "render/orb.hpp"
#include "shooters_edge/client/world_draw_internal.hpp"

namespace shooters_edge::client::detail::world_draw {

namespace gr = ge::render;

void prepare_world_orbs(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                        const gr::FrameView& view) {
  if (f.orbs_later) {
    if (fx.orbs.empty()) return;
    GE_ZONE("load.orbs");
    const bool in_load = d.loading;
    if (!in_load) ge::gpu::begin_load(d);
    gr::create_orbs(d, f.pipelines, f.orbs, f.layout);
    f.pipelines.finish(d);  // a pipeline that fails is said by the set
    if (!in_load) ge::gpu::end_load(d);
    f.orbs_later = false;
    gr::bind_orb_targets(d, f.orbs, f.targets);
  }
  gr::prepare_orbs(d, f.orbs, fx.orbs, view);
}

void prepare_world_globes(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                          const gr::FrameView& view) {
  constexpr double kRewindS = 1;  // a clock run back this far is another moment
  if (f.globes_later) {
    if (fx.globes.empty()) return;
    GE_ZONE("load.globes");
    const bool in_load = d.loading;
    if (!in_load) ge::gpu::begin_load(d);
    gr::create_globes(d, f.pipelines, f.globes, f.layout);
    f.pipelines.finish(d);  // a pipeline that fails is said by the set
    if (!in_load) ge::gpu::end_load(d);
    f.globes_later = false;
    gr::bind_globe_targets(d, f.globes, f.targets);
  }
  if (view.time_s < f.globes_at - kRewindS) gr::clear_globes(f.globes);
  f.globes_at = view.time_s;
  for (gr::GasGlobe g : fx.globes) {
    const gr::BlastLight l = light_at(f, g.at);
    for (int k = 0; k < 3; ++k) g.light[k] = l.lit[k] + float(l.sky);
    gr::add_globe(f.globes, g);
  }
  gr::prepare_globes(d, f.globes, view);
}

}  // namespace shooters_edge::client::detail::world_draw
