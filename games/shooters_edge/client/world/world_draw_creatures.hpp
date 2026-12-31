// The creatures' attacks as drawn (client/effects/creature_fx.hpp's frame): the engine's five
// passes for them, each made with the modern look's or, in a world made in the classic look, by the
// first frame that needs it.
//
// ge:summary The creatures' attacks drawn: the globs', splats', gathers', swings', tethers' passes
// ge:keywords creatures monsters prepare_world_creatures draw_world_creatures
// ge:keywords draw_world_splats glob splat gather swipe tether
// ge:skill render shooter
#pragma once

#include <cstdint>
#include <unordered_map>

#include "gpu/device.hpp"
#include "render/frame.hpp"
#include "render/gather.hpp"
#include "render/glob.hpp"
#include "render/splat.hpp"
#include "render/swipe.hpp"
#include "render/tether.hpp"
#include "render/view.hpp"

namespace shooters_edge::client {
struct FxFrame;
struct WorldDraw;
}  // namespace shooters_edge::client

namespace shooters_edge::client::detail::world_draw {

struct CreatureDraw {
  ge::render::Globs globs;
  ge::render::Splats splats;
  ge::render::Gathers gathers;
  ge::render::Swipes swipes;
  ge::render::Tethers tethers;
  bool globs_made = false, splats_made = false, gathers_made = false, swipes_made = false,
       tethers_made = false;
  // The swings being laid, by SwungEdge::id, and the clock they were last laid at.
  struct Swing {
    uint32_t id = 0;
    double laid = 0;
  };
  std::unordered_map<uint64_t, Swing> swings;
  double at = 0;
};

// All five made at once, as a world made in the modern look is.
void create_world_creatures(ge::gpu::Device& d, WorldDraw& f);
void bind_world_creatures(ge::gpu::Device& d, WorldDraw& f);
void prepare_world_creatures(ge::gpu::Device& d, WorldDraw& f, const FxFrame& fx,
                             const ge::render::FrameView& view);
// What lies on the walls and floors, with the marks; and what is in the air, over the world.
void draw_world_splats(const WorldDraw& f, ge::render::OverPass& marks);
void draw_world_creatures(const WorldDraw& f, ge::render::OverPass& over);

}  // namespace shooters_edge::client::detail::world_draw
