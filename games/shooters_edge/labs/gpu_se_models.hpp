// THE `se-models` LAB'S PARTS: the lab is one file per subject. Its run (the map under the
// baseline mod, the things by kind, the warps and the respawns) and its command line stay in
// gpu_se_models_lab.cpp; the player's shadow is gpu_se_models_shadow.cpp; the map's lifts, doors
// and pools are gpu_se_models_movers.cpp. This header is the scene they share.
//
// ge:summary Lab se-models' shared scene: the run's state the shadow and the movers parts read
// ge:keywords lab se-models scene shoot_shadows shoot_movers
// ge:skill shooter render labs
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "quakec/file.hpp"
#include "render/view.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_models.hpp"

namespace shooters_edge::labs::models_lab {

inline constexpr double kTic = 0.013;     // the server's step, s
inline constexpr double kFxSettle = 1.0;  // the effects' clock a second past the spawn, s

// The run's state, by reference, and its two calls: a free line on the server's sweep, and a
// view shot in both looks.
struct Scene {
  ge::lab::Lab& lab;
  std::unique_ptr<ge::gpu::Device>& device;  // none: no pictures
  client::WorldDrawPtr& frame;
  ge::gpu::Target& out;
  look::Picture& look;
  client::Listen& l;
  ge::bsp::Map& world;
  std::vector<client::Placed>& placed;
  ge::quakec::Progs& progs;
  client::ViewState& shown;
  client::FxState& fx_state;
  client::FxFrame& fx;
  double& t;
  const std::string& map_name;
  int settle;
  const ge::render::FrameView& base;
  std::function<bool(ge::shooter::Vec3f, ge::shooter::Vec3f, float)> open_line;
  std::function<void(const std::string&, const std::string&, const std::string&, const std::string&,
                     ge::render::FrameView)>
      shoot;
};

// The player's shadow from a torch and from a flame (gpu_se_models_shadow.cpp).
void shoot_shadows(Scene& s);
// The map's lifts and doors moved, and its pools from above and below (gpu_se_models_movers.cpp).
void shoot_movers(Scene& s);

}  // namespace shooters_edge::labs::models_lab
