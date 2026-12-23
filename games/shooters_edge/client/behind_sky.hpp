// WHAT STANDS BEHIND QUAKE II'S SKY, left out of the modern frame: its sky faces hide nothing of
// the map (brush/sky_screen.hpp), so the doors, signs, items and figures of a room beyond one were
// drawn out in the landscape. A sky the frame can close again needs none of this
// (brush/app/bsp_sky_wall.hpp).
//
//   f.behind_sky.see(map, on);                       // once a frame; off, models and movers are
//   left prepare_fog(.., f.behind_sky.fogs(view, volumes), ..); drawn = f.behind_sky.models(view,
//   drawn);        // fewer only while something is hidden f.behind_sky.movers(view, f.movers); //
//   before set_movers
//
// A FOG'S VOLUME behind the sky is left out in every map with brushes (`fogs`): the sky is drawn
// through all the air on its line, so the red air of a lava room beyond one tinted it.
//
// ge:summary Quake II's things behind the sky left out of the modern look's frame
// ge:keywords behind-sky BehindSky fogs sky-screen door sign item landscape jail5 modern-look
// ge:skill shooter render
// ge:test tests/brush_sky_screen_test.cpp
#pragma once

#include <memory>
#include <span>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "brush/sky_screen.hpp"
#include "render/fog.hpp"
#include "render/frame.hpp"
#include "shooters_edge/client/world_models.hpp"

namespace shooters_edge::client {

class BehindSky {
 public:
  // `map` outlives this, or is seen again before the next call.
  void see(const ge::brush::Map& map, bool on);
  std::span<const Placed> models(const ge::render::FrameView& view, std::span<const Placed> placed);
  const std::vector<ge::render::FogVolume>& fogs(const ge::render::FrameView& view,
                                                 const std::vector<ge::render::FogVolume>& all);
  void movers(const ge::render::FrameView& view, std::span<ge::brush::app::Mover> movers);

 private:
  bool hidden(const ge::render::FrameView& view, const float lo[3], const float hi[3]);
  std::unique_ptr<ge::brush::SkyScreen> screen_;
  bool on_ = false;
  std::vector<Placed> kept_;
  std::vector<ge::render::FogVolume> air_;
};

}  // namespace shooters_edge::client
