// ANOTHER GAME'S EFFECTS IN QUAKE III ARENA'S CLASSIC PICTURE: with Quake's or Quake II's weapons
// worn in the slots (the server's `sv_wear`), what their shots leave is told and stepped by the
// shared effects (q3_demo_fx.hpp's q3_worn_fx, world_fx.hpp): specks, an explosion's sprite or
// model, a lightning bolt's links, a muzzle's smoke. The modern frame draws them itself; the
// classic picture is its materials' alone, so they are added to it here as meshes:
//
//   Q3WornEffects worn;
//   worn.read(read, sets);             // at load: nothing unless a wear of theirs was read
//   room += worn.room();
//   worn.add(f, scene.wear, eyes, list);
//
// Quake's specks step by its own rules (app/classic_particles.hpp), opaque dots of its palette;
// Quake II's fly as thrown and fade over their lives. Both are sized by their depth
// (client/effects/speck_size.hpp) and face the eye. Quake's sprites and both games' models show at
// full light, as each effect is there.
//
// ge:summary Quake's and Quake II's worn weapons' specks, blasts and bolts in the classic picture
// ge:keywords q3 q3-worn-effects sv_wear cr_items specks explosion-sprite lightning-bolt
// ge:keywords classic-picture quality-0 add_q3_specks
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_worn_effects_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <iterator>
#include <span>
#include <vector>

#include "render/particles.hpp"
#include "shooters_edge/app/classic_particles.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/games/q3/client/q3_worn_things.hpp"

namespace shooters_edge::client {

// The most specks a frame shows.
inline constexpr size_t kQ3SpeckMost = 4096;

// `specks` as one mesh of dots facing `eye`, drawn with `material` in their vertices' colours; the
// first kQ3SpeckMost. `fades`: each fainter the older it is (Quake II's), else as solid as thrown.
void add_q3_specks(ge::classic::app::Q3MeshList& list, const ge::bsp::app::SceneEye& eye,
                   std::span<const ge::render::Particle> specks, int32_t material, bool fades);

class Q3WornEffects {
 public:
  void read(const ThingsRead& r, const std::vector<Q3WornSet>& sets);
  Q3ThingSize room() const { return room_; }
  void add(const ThingsFrame& f, const server::Q3Wear* wear,
           const ge::classic::app::Q3FrameEyes& eyes, ge::classic::app::Q3MeshList& list);

 private:
  struct Picture {
    int32_t material = -1;
    float left = 0, right = 0, up = 0, down = 0;  // its edges from its place, units
  };
  // One of the effects' own models (world_models.hpp's kEffectModels): a sprite's pictures by
  // frame, or a model once for each of its skins.
  struct Look {
    std::vector<Picture> pictures;
    std::vector<Q3Thing> skins;
    std::vector<int32_t> solid, faded;  // each skin's materials: whole, and see-through
    bool pitch_up = false;              // the first family's: a pitch above 0 looks up
  };
  void read_look(const ThingsRead& r, const char* name, Look& out);
  void add_placed(const ThingsFrame& f, const Placed& p, const Look& look,
                  const ge::classic::app::Q3FrameEyes& eyes, ge::classic::app::Q3MeshList& list);
  void step_specks(const ThingsFrame& f, bool quake, double dt);

  std::array<Look, std::size(kEffectModels)> looks_;
  std::vector<uint8_t> palette_;  // Quake's
  int32_t sharp_ = -1, soft_ = -1;
  effects::ClassicParticles quakes_;
  std::vector<ge::render::Particle> flying_, shown_;
  double last_s_ = 0;
  bool any_ = false;
  bool hooked_ = false;  // Quake II's grapple is on this map (`cr_grapple`): its cable is drawn
  Q3ThingSize room_;
};

}  // namespace shooters_edge::client
