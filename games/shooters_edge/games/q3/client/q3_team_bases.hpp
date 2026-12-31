// TEAM ARENA'S BASES IN THE CLASSIC PICTURE: the markers its maps stand at each side's base and
// in the middle (q3_scene.hpp's `bases`), drawn as what the match's game makes of them.
//
// - **Capture the Flag, One Flag**: a flag's stand in its side's colour, white in the middle.
// - **Overload**: the obelisk's foot; over it the lights and, 56 units up, the target, both
//   tinted from white towards red as its health goes; just hit, the energy round it in the same
//   tint. Destroyed, the target is gone and the lights stay dark until five seconds before it
//   stands again; then they brighten and the target grows from nothing, spinning as it comes.
// - **Harvester**: the skull generator, in red or blue by its side; the middle one is the
//   obelisk the cubes come out of.
// - Any other game draws nothing of them, nor does a map read with none of them.
//
//   Q3TeamBases bases;
//   bases.read(read);                         // at the world's read, with the things' own
//   bases.add(frame, scene, eyes, list, room);  // each frame
//
// ge:summary Team Arena's bases drawn: flag stands, Overload's obelisks, Harvester's generators
// ge:keywords q3 team-arena team-base obelisk overload harvester skull-generator flag-stand
// ge:keywords obelisk-respawn obelisk-health classic-picture
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <unordered_map>

#include "bsp/app/material_draw.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/client/q3_thing_read.hpp"

namespace shooters_edge::client {

class Q3TeamBases {
 public:
  // The models the map's markers may be drawn as; nothing when it has none.
  void read(const ThingsRead& r);
  // The most a frame's bases come to.
  Q3ThingSize room() const { return room_; }
  // The scene's bases added to `list` while they fit in `most`.
  void add(const ThingsFrame& f, const Q3Scene& scene, const ge::classic::app::Q3FrameEyes& eyes,
           ge::classic::app::Q3MeshList& list, const ge::bsp::app::MeshRoom& most);

 private:
  enum Part : uint8_t {
    kRedStand,
    kBlueStand,
    kMiddleStand,
    kFoot,
    kTarget,
    kLights,
    kEnergy,
    kRedGenerator,
    kBlueGenerator,
    kMiddleObelisk,
    kPartCount
  };
  bool place(const ThingsFrame& f, const ge::classic::app::Q3FrameEyes& eyes,
             ge::classic::app::Q3MeshList& list, const ge::bsp::app::MeshRoom& most, Part part,
             const ge::classic::app::Q3ModelOnFrame& on);

  std::array<Q3Thing, kPartCount> parts_{};
  std::array<bool, kPartCount> read_{};
  Q3ThingSize room_;
  // Overload: when each destroyed obelisk (by entity) was first seen down, ms.
  std::unordered_map<int32_t, int32_t> down_since_;
};

}  // namespace shooters_edge::client
