// WHAT QUAKE'S AND QUAKE II'S WEAPONS LEAVE, IN THE CLASSIC PICTURE.
//
// The shared effects throw their specks and stand their balls of fire (gpu_rtcw_worn_fx.hpp), and
// the enhanced look draws both itself. The classic picture is this game's materials and nothing
// else, so there they are drawn here, as meshes among its own things:
// - **A speck** is a round dot turned to the eye, as large as its own game's by its distance
//   (classic_specks.hpp). Quake's fly by Quake's rules (classic_particles.hpp); Quake II's keep
//   the shared one's flight and thin out evenly over their life.
// - **A ball of fire, a puff, a flash** is its own game's model or sprite in the picture of the
//   frame shown, see-through as it dies.
// - **The light** each throws is one of the frame's.
//
// ge:summary Quake's and Quake II's specks, blast models and their light in the classic picture
// ge:keywords rtcw classic-remix worn-fx specks particles explosion-sprite blast-model smoke
// ge:keywords classic-picture effect-models
// ge:skill render classic
// ge:test tests/rtcw_left_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <span>
#include <utility>
#include <vector>

#include "bsp/app/material_scene.hpp"
#include "gen3/app/model_meshes.hpp"
#include "render/particles.hpp"
#include "shooters_edge/app/classic_particles.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"

namespace shooters_edge::client {

// One speck to draw this frame, in the engine's world, and its colour as the picture shows it.
struct RtcwLeftSpeck {
  float at[3] = {};
  uint8_t rgba[4] = {255, 255, 255, 255};
  bool quake = false;  // sized as Quake's
};

// The specks in the air, between two frames.
class RtcwLeftSpecks {
 public:
  void colours(std::vector<uint8_t> quake) { quake_ = std::move(quake); }
  void clear();
  // `births`: thrown since the last frame, `now_ms` the frame's clock.
  void step(std::span<const ge::render::Particle> births, int32_t now_ms);
  std::span<const RtcwLeftSpeck> shown() const { return shown_; }

 private:
  std::vector<uint8_t> quake_;  // Quake's palette
  shooters_edge::effects::ClassicParticles ramped_;
  std::vector<ge::render::Particle> flying_, scratch_;
  std::vector<RtcwLeftSpeck> shown_;
  int32_t was_ms_ = 0;
};

// A model of the shared list as it stands this frame.
struct RtcwLeftModel {
  const RtcwWornModel* model = nullptr;
  RtcwSceneModel at;
  std::array<uint8_t, 4> colour{255, 255, 255, 255};
};

class RtcwLeftDrawn {
 public:
  // Nothing where the packs open hold neither game.
  void read(const ThingsRead& r);
  ge::bsp::app::MeshRoom room() const;
  const std::map<std::pair<int, int>, RtcwWornModel>& models() const { return models_; }
  // `listed`: the models before the shared list's own (kEffectModels). In the enhanced look
  // (`classic` false) only a grapple's cable is drawn.
  void step(const FxFrame& fx, int listed, int32_t now_ms, const RtcwGlowEye& eye, bool classic);
  std::span<const RtcwLeftModel> standing() const { return standing_; }
  std::span<const ge::bsp::app::MovingLight> lights() const { return lights_; }
  void add(ge::gen3::MeshList& list, const RtcwGlowEye& eye) const;

 private:
  void read_model(const ThingsRead& r, int kind);
  void read_sprite(const ThingsRead& r, int kind);

  uint32_t dot_ = ge::gen3::kNoMaterial;
  std::map<std::pair<int, int>, RtcwWornModel> models_;  // by its place in the list and picture
  RtcwLeftSpecks specks_;
  std::vector<RtcwLeftModel> standing_;
  std::vector<ge::bsp::app::MovingLight> lights_;
};

}  // namespace shooters_edge::client
