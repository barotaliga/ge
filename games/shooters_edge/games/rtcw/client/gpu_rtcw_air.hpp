// WHAT HANGS IN THE AIR, AS MESHES: smoke and flame as pictures turned to the eye, ribbons, a
// flamethrower's stream and lightning. When and how each looks is their own modules'
// (rtcw_trails.hpp, rtcw_puff.hpp, rtcw_flames.hpp, rtcw_bolts.hpp); here they are traced against
// the map, sorted by material and put in the frame's list.
//
//   air.read(read, release);                        // with the world, last: smoke hides flame
//   air.begin();                                    // each frame, then fill:
//   air.nozzles, air.sources                        //   what throws fire and lightning
//   air.burning, air.burning_pieces                 //   what is alight, for the sound of it
//   air.trails                                      //   what flies and hits drop puffs in
//   air.step(scene, tracer, targets, eye, classic, dice);    // air.lights() are the frame's then
//   air.add(list, eye, now);                        // at most `room()`
//
// ge:summary Smoke, flames, ribbons and lightning traced against the map and drawn as flat meshes
// ge:keywords rtcw return-to-castle-wolfenstein smoke flames ribbons lightning puffs gpu
// ge:keywords put_rtcw_flat billboard placed-mesh
// ge:skill render
// ge:test tests/rtcw_flames_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <vector>

#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_bolts.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_burning_heard.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effects.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_flames.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_puff.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_snow.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_spirits.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_tracer.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"

namespace shooters_edge::client {

// The four corners of a flat picture turned to the eye, from vertex `at` of an open mesh.
void put_rtcw_flat(const ge::gen3::MeshList::Open& open, size_t at, const float (&corners)[4][3],
                   const RtcwGlowEye& eye);

class RtcwAirDrawn {
 public:
  void read(const ThingsRead& r, ge::classic::RtcwRelease release);
  static ge::bsp::app::MeshRoom room();
  void begin();
  void step(const RtcwScene& scene, const RtcwTracer& tracer,
            std::span<const RtcwBoltTarget> targets, const RtcwGlowEye& eye, bool classic,
            ge::core::Rng& dice);
  std::span<const RtcwTrailLight> lights() const { return lights_; }
  std::span<const RtcwSpirits::Shown> spirits() const { return spirits_.shown; }
  std::span<const RtcwSpirits::Gloom> glooms() const { return spirits_.glooms; }
  std::span<const RtcwBolts::Scorch> scorches() const { return bolts_.scorches; }
  float shocked(int32_t entity, int32_t now_ms) const {
    return rtcw_shocked(bolts_, entity, now_ms);
  }
  // `on`: which particles the player has drawn (rtcw_effects.hpp).
  void add(ge::gen3::MeshList& list, const RtcwGlowEye& eye, int32_t now_ms, const RtcwEffects& on);

  RtcwTrails trails;
  std::vector<RtcwNozzle> nozzles;               // the frame's
  std::vector<RtcwBoltSource> sources;           // the frame's
  std::vector<RtcwBurning> burning;              // the frame's
  std::vector<RtcwBurningPiece> burning_pieces;  // the frame's
  std::span<const RtcwRibbon> lines;             // the frame's, laid by others; they keep it

 private:
  void step_flames(const RtcwScene& scene, const RtcwTracer& tracer, const RtcwGlowEye& eye,
                   bool classic);
  void add_ribbons(ge::gen3::MeshList& list, const RtcwGlowEye& eye, int32_t now_ms);
  void add_puffs(ge::gen3::MeshList& list, const RtcwGlowEye& eye, int32_t now_ms,
                 const RtcwEffects& on);

  ge::classic::RtcwRelease release_ = ge::classic::RtcwRelease::kSingle;
  RtcwFlames flames_;
  RtcwBolts bolts_;
  RtcwSpirits spirits_;
  std::vector<RtcwTrailLight> lights_;                         // the frame's, but the trails'
  std::array<uint32_t, kRtcwRibbonLooks> ribbon_materials_{};  // by RtcwRibbonLook
  // By `rtcw_puff_pictures`, then from `flame_materials_` on by `rtcw_flame_pictures`.
  std::vector<uint32_t> puff_materials_;
  size_t flame_materials_ = 0, snow_materials_ = 0;  // from the last on, a flake and a bubble
  RtcwSnow snow_;
  std::vector<RtcwPuffLook> puffs_;  // the frame's, by picture
  std::vector<RtcwRibbonPiece> pieces_;
  std::vector<RtcwEffectHum> hums_;  // the frame's
};

}  // namespace shooters_edge::client
