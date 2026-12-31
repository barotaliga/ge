// WHAT THIS GAME'S WEAPONS LEAVE UNDER ANOTHER GAME'S RULES, drawn as at home: a rocket's smoke, a
// blast's fire and burn, what a round knocks off a wall and the hole it leaves, blood, and the
// tesla's lightning, which looks for its own ends from the gun's mouth.
//
//   fx.read(read);
//   fx.step(frame, hand, now_ms);     // hand: the viewer's gun as it was just drawn
//   fx.add_marks(list, now_ms); ... the frame's models ...; fx.add(list, eye, now_ms);
//
// - The rules tell where a shot struck and no more (`FxFrame::lent_hits`), each once; a bolt is
//   told for as long as it is alight. Nobody's gun but the viewer's is known: another's round
//   comes from off the wall it struck.
// - A missile is known by its model alone, so the way it flew since the last frame is its path.
// - Under a modern switch the shared effects show it, and this leaves it out (rtcw_shared_fx.hpp).
//
// ge:summary This game's blasts, bullet hits, blood, smoke and lightning in another game's level
// ge:keywords rtcw classic-remix lent-hits draws_hits tesla lightning explosion bullet-hole
// ge:keywords rocket-smoke missile-trail
// ge:skill render classic
// ge:test tests/rtcw_tracer_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <vector>

#include "bsp/trace.hpp"
#include "core/prng.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_air.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_hits.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effects.hpp"

namespace shooters_edge::client {

// What a lent hit is to this game's own hits: by the weapon the rules told, or, where they told
// none (another program's server, a recording of one), by its missile's model (`rocket_model`)
// and, of the viewer's own, the weapon in hand (`held`).
RtcwHitKind rtcw_lent_kind(const LentHit& hit, bool rocket_model, int32_t held);

class RtcwLentFx {
 public:
  // The viewer's gun this frame.
  struct Hand {
    int32_t weapon = 0;
    std::array<float, 3> mouth{};
  };

  void read(const ThingsRead& r);
  static ge::bsp::app::MeshRoom room();
  bool flies(int modelindex) const;
  void step(const ThingsFrame& f, const Hand& hand, const RtcwGlowEye& eye, int32_t now_ms);
  // How a missile the frame shows lies in the air: nose first, rolling as it goes.
  ge::gen3::FigureAxes lies(const Placed& missile, int32_t now_ms) const;
  void add_marks(ge::gen3::MeshList& list, int32_t now_ms) const;
  void add(ge::gen3::MeshList& list, const RtcwGlowEye& eye, int32_t now_ms);
  std::span<const ge::bsp::app::MovingLight> lights() const { return lights_; }

 private:
  struct Flown {
    std::array<float, 3> at{};
    int32_t seen_ms = 0;
    std::array<float, 3> speed{};  // units a second, of the last move seen
    bool moves = false;
  };

  std::optional<RtcwSceneHit> told_of(const LentHit& hit, const Hand& hand);
  void take_hits(const FxFrame& fx, const Hand& hand);
  void take_flights(const FxFrame& fx, bool smoke, int32_t now_ms);
  void take_bolt(const LentHit& bolt, const Hand& hand);
  void add_light(const RtcwTrailLight& light);

  std::vector<RtcwTrailKind> trails_;  // by the rules' model number
  std::unique_ptr<ge::bsp::BrushTracer> brushes_;
  const ge::bsp::Map* map_ = nullptr;
  RtcwAirDrawn air_;
  RtcwHitsDrawn hits_;
  RtcwEffects effects_;
  ge::core::Rng dice_{1};
  int32_t turn_ = 0;                             // hits told so far
  std::unordered_map<int32_t, Flown> flown_;     // missiles in the air, by entity
  std::unordered_map<int32_t, bool> on_bodies_;  // by its holder: a bolt ended off any wall
  std::vector<RtcwSceneFlight> flights_;         // the frame's, as all below
  std::vector<RtcwSceneHit> told_;
  std::vector<RtcwMuzzle> muzzles_;
  std::vector<RtcwBoltTarget> struck_;
  std::vector<ge::bsp::app::MovingLight> lights_;
};

}  // namespace shooters_edge::client
