// THE ENERGY BALLS HANDED TO THEIR PASS (client/world_draw.hpp's frame): this frame's balls of
// light, as the effects flew them (world_fx_orbs.cpp), staged from the eye. Nothing is kept between
// frames; a map loaded in the classic look makes the pass at the first ball it has to draw.
//
// ge:summary The frame's energy balls handed to the engine's orbs, the pass made when first wanted
// ge:keywords orbs prepare_world_orbs energy-ball plasma bolt bfg late-pass
// ge:skill render shooter
// ge:test tests/shooters_edge_trails_test.cpp
#include "gpu/device.hpp"
#include "prof/zones.hpp"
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

}  // namespace shooters_edge::client::detail::world_draw
