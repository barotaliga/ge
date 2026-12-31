// THE PLAYER'S OWN WEAPON DRAWN AMONG A LEVEL'S THINGS: what the frame tells of it
// (`RtcwScene::hand`, rtcw_held.hpp), its models read with the level's and placed before the eye.
//
//   RtcwHeldThings hand;
//   hand.read(read);                         // with the level's other things
//   hand.room()                              // the most it adds to a frame
//   hand.step(told, frame, now_ms);          // each frame; none in a scene or with no weapon
//   hand.pose().muzzle                       // where its flash hangs, when `drawn()`
//   hand.add(told, frame, list);             // once every light of the frame is known
//
// It is drawn in the eye's own view alone, before everything the world has there, and lit where
// the player stands. Its clips and turning parts keep their clocks here from frame to frame; a
// clock that goes back (a recording wound back, a new level) starts them afresh.
//
// ge:summary Return to Castle Wolfenstein's held weapon read and placed in the frame before the eye
// ge:keywords rtcw rtcw_held_things first-person view-weapon frame-things held muzzle meshes
// ge:skill render
// ge:test tests/rtcw_held_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <vector>

#include "bsp/app/material_draw.hpp"
#include "core/prng.hpp"
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_held.hpp"

namespace shooters_edge::client {

class RtcwHeldThings {
 public:
  void read(const ThingsRead& r);
  void read(const RtcwWornThings& worn);  // after the first: room for the others' models
  ge::bsp::app::MeshRoom room() const { return room_; }
  // Whether the packs open hold a model of `weapon` for the hand.
  bool has(int32_t weapon) const {
    const auto n = static_cast<size_t>(weapon);
    return weapon > 0 && n < weapons_.size() && !weapons_[n].looks.empty();
  }
  // False when nothing is in the hand to see.
  // `worn`: another game's view model drawn in this one's place, at the same spot (null: none).
  bool step(const RtcwHeldTold& told, const ThingsFrame& f, int32_t now_ms,
            const RtcwWornThing* worn = nullptr, bool bare = false);
  void add(const RtcwHeldTold& told, const ThingsFrame& f, ge::gen3::MeshList& list) const;
  bool drawn() const { return drawn_; }  // by the last `step`
  const RtcwHeldPose& pose() const { return pose_; }

 private:
  // A weapon's models each with its materials, in one order: gun, flash, scope, sleeve, the six
  // parts.
  struct Weapon {
    RtcwHeldModel held;
    std::vector<std::pair<const ge::gen3::LodModel*, ge::gen3::ModelLook>> looks;
  };

  void put_worn(const RtcwWornThing& worn, const RtcwHeldTold& told, const ge::morph::TagPose& at,
                int32_t now_ms, bool between, bool bare);
  void true_ways();

  std::vector<Weapon> weapons_;  // by weapon; one with no model has no looks
  ge::bsp::app::MeshRoom room_;
  RtcwHeldClock clock_;
  int32_t weapon_ = 0, last_ms_ = 0;  // what the clock runs for
  RtcwHeldPose pose_;
  ge::core::Rng dice_ = ge::core::make_rng(7);
  bool drawn_ = false;
  WornHand hand_;                        // on another game's view model
  const RtcwWornThing* worn_ = nullptr;  // drawn by the last `step` in the weapon's place
};

}  // namespace shooters_edge::client
