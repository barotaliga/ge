// WHAT GLOWS IN THIS GAME, AND ITS NUMBERS: lamps and torches, a searchlight looked into, a
// treasure the eye rests on. The engine's lamp glows (render/glows.hpp) size them, weigh what
// stands before them and fade them; here is which things glow, how large, and the flat picture each
// is drawn as.
//
//   glows.lamps(scene, eye, effects, classic, sight);  // each frame, in the engine's metres
//   glows.beams(beams_drawn.glares(), scene.time_ms, eye, sight);
//   glows.finds(treasures, scene.time_ms, eye);
//   glows.add(list, eye, glow_material, glare_material);
//
// - **A kind has a set of its own**: each its picture, and the lamps' budget of lines is theirs.
// - **In the classic picture** only the first kRtcwGlowsTold lamps told of that the eye looks
//   towards glow, as the level's maker saw it. In the modern one all do and take turns to be looked
//   for.
// - **Drawn as the map's own materials are**, in the screen's own numbers, over all else: the
//   engine's strength is a glow's opacity, its share the side of its picture.
//
// ge:summary Return to Castle Wolfenstein's glows: which things glow, their numbers, their pictures
// ge:keywords rtcw return-to-castle-wolfenstein corona lamp torch glow searchlight glare treasure
// ge:keywords rtcw_glow_law rtcw_lamp_glow rtcw_glare_glow cg_coronas client
// ge:skill render
// ge:test tests/rtcw_glows_test.cpp
#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "gen3/app/model_meshes.hpp"
#include "render/glows.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_beams.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effects.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"

namespace shooters_edge::client {

inline constexpr uint32_t kRtcwGlowsTold = 32;

// `reach`: how far off one is still looked for, map units.
ge::render::GlowLaw rtcw_glow_law(float reach);
ge::render::Glow rtcw_lamp_glow(const RtcwSceneGlow& lamp);
// What a searchlight's glass is to `eye`: all of it to one who looks straight into the beam.
ge::render::Glow rtcw_glare_glow(int32_t entity, const RtcwBeam& beam, const RtcwGlowEye& eye);

// Whether the world leaves the way between two places of the map free.
struct RtcwSight {
  const void* ctx = nullptr;
  bool (*clear)(const void* ctx, const float (&from)[3], const float (&to)[3]) = nullptr;
};

// The view of a frame as the glows and the items looked at read it.
RtcwGlowEye rtcw_glow_eye(const ge::bsp::app::MaterialView& view);

class RtcwGlowsDrawn {
 public:
  static ge::bsp::app::MeshRoom room();
  void reset();  // before the first frame, and on a new level
  void lamps(const RtcwScene& scene, const RtcwGlowEye& eye, const RtcwEffects& effects,
             bool classic, const RtcwSight& sight);
  void beams(std::span<const ge::render::Glow> glares, int32_t now_ms, const RtcwGlowEye& eye,
             const RtcwSight& sight);
  // Each `hidden` unless the eye rests on it.
  void finds(std::span<const ge::render::Glow> treasures, int32_t now_ms, const RtcwGlowEye& eye);
  void add(ge::gen3::MeshList& list, const RtcwGlowEye& eye, uint32_t glow_material,
           uint32_t glare_material) const;

  const ge::render::Glows& lamp_set() const { return lamps_; }

 private:
  ge::render::Glows lamps_, beams_, finds_;
  std::vector<ge::render::Glow> told_;        // the frame's lamps
  std::vector<ge::render::GlowBody> bodies_;  // and who stands about
};

}  // namespace shooters_edge::client
