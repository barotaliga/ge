// WHAT HITS LEAVE, AS MESHES: the marks pressed onto the map, the rings on water and the streaks of
// rounds in flight (rtcw_hits.hpp says when and how each looks; its puffs and ribbons are drawn
// with the missiles').
//
//   drawn.read(read);                                   // with the world: the materials
//   drawn.step(scene, map, tracer, muzzles, trails, dice, eye);
//   drawn.add_marks(list, now), drawn.add_flying(list, eye, now);  // at most `room()`
//
// A mark is cut to the map once, as it is made, and kept for its life: 20 seconds in the
// campaign, 10 in a match, the second half spent fading. Past `kMostPoints` the oldest go.
//
// ge:summary Return to Castle Wolfenstein's bullet holes, burns, water rings and tracers as meshes
// ge:keywords rtcw return-to-castle-wolfenstein marks decals bullet-hole burn-mark ripple tracer
// ge:keywords placed-mesh client gpu
// ge:skill render
// ge:test tests/rtcw_hits_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "bsp/mark_cut.hpp"
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_spent.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_tracer.hpp"

namespace shooters_edge::client {

// Where the gun of an entity on this frame ends.
struct RtcwMuzzle {
  int32_t entity = 0;
  float at[3] = {};
};

// A cut mark at the end of an open mesh, `vertex` and `corner` its first and moved past it.
void put_rtcw_cut(const ge::gen3::MeshList::Open& open, const ge::bsp::MarkCut& cut,
                  const float (&way)[3], const uint8_t (&rgba)[4], uint32_t* vertex,
                  size_t* corner);
// How many of a mesh's indices it takes.
size_t rtcw_cut_corners(const ge::bsp::MarkCut& cut);

// A square of half side `half` lying level round `at`, its picture whole, seen from
// above; white and opaque, for what lies on water takes both from its corners.
void put_rtcw_flat(const ge::gen3::MeshList::Open& open, const std::array<float, 3>& at,
                   float half);

class RtcwHitsDrawn {
 public:
  void read(const ThingsRead& r);
  static ge::bsp::app::MeshRoom room();
  void step(const RtcwScene& scene, std::span<const RtcwSceneHit> told, const ge::bsp::Map& map,
            const RtcwTracer& tracer, std::span<const RtcwMuzzle> muzzles,
            const std::function<bool(int32_t, RtcwHitBody*)>& body, RtcwTrails& trails,
            ge::core::Rng& dice, const RtcwGlowEye& eye);
  // What flies or lies about let go, as the clock jumped; the marks on the walls stay.
  void forget() { forget_rtcw_hits(hits_); }
  void press(const RtcwMarkAsked& asked, const ge::bsp::Map& map, int32_t now_ms);
  // What those who fired throw out, after the step.
  void spend(std::span<const RtcwShooter> shooters, const RtcwTracer& tracer, RtcwTrails& trails,
             int32_t now_ms, ge::core::Rng& dice);
  std::span<const RtcwHits::Piece> pieces() const { return hits_.pieces; }
  // The marks lie under everything that shines or smokes: added before it.
  void add_marks(ge::gen3::MeshList& list, int32_t now_ms) const;
  void add_flying(ge::gen3::MeshList& list, const RtcwGlowEye& eye, int32_t now_ms) const;

  // The player's settings, before the frame's step.
  void set(const RtcwEffects& effects) { hits_.effects = effects; }

 private:
  struct Mark {
    RtcwMarkKind kind = RtcwMarkKind::kRound;
    int32_t since_ms = 0;
    float way[3] = {};
    ge::bsp::MarkCut cut;
  };

  RtcwHits hits_;
  std::vector<Mark> marks_;  // the oldest first
  size_t points_ = 0;        // of them all
  std::array<uint32_t, kRtcwMarkKinds> mark_materials_{};
  uint32_t ring_material_ = 0, streak_material_ = 0, slick_material_ = 0;
};

}  // namespace shooters_edge::client
