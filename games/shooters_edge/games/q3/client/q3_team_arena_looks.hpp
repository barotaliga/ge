// TEAM ARENA'S POWERS AND BLASTS IN THE PICTURE: what its holdables and persistent powers show on
// the players who carry them, and what their events leave (q3_effects.hpp keeps those alive).
//
// - **Persistent powers** (scout, guard, doubler, ammo regen): the power's own piece of armour,
//   worn over the torso, as the torso stands.
// - **The kamikaze carried**: three skulls circling the torso, each on its own path, a trail
//   behind each; on a dead carrier, one skull bobbing over the body.
// - **Invulnerability**: the sphere round its holder, grown over a quarter second when it starts
//   and shrunk over a quarter second when it ends; drawn for the holder's own eyes too.
// - **A medkit used**: its cross rising through the player from below its waist for half a
//   second, seen by its user too.
// - **A kamikaze's blast** (q3_kamikaze_look): the first wave, the ball of fire, the second wave
//   turned at random by its place and moment.
// - **A sphere struck**: the hit's flare, turned as the event's angles say, for a second.
// - **A juiced sphere**: the sphere swelling and squatting (q3_juiced_look) until its holder
//   bursts.
//
// The models are the pack's own; a game without them (the base game) draws none of this.
//
//   Q3TeamArenaLooks looks;
//   looks.read(read);                                        // with the things
//   looks.add_around(frame, scene, figure, eyes, list, room);  // each figure, its own too
//   looks.add_worn(frame, scene, figure, torso, eyes, list, room);  // each figure drawn
//   looks.add_blasts(frame, scene, eyes, list, room);        // once a frame
//
// ge:summary Team Arena's powers on players and its blasts drawn: skulls, sphere, waves, juiced
// ge:keywords q3 team-arena kamikaze kamikaze-skulls invulnerability-sphere persistent-powerup
// ge:keywords scout guard doubler ammo-regen juiced shield-impact kamikaze-blast shockwave
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_effects_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <unordered_map>

#include "bsp/app/material_draw.hpp"
#include "morph/model.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/client/q3_thing_read.hpp"

namespace shooters_edge::client {

class Q3TeamArenaLooks {
 public:
  void read(const ThingsRead& r);
  // The most a frame of them comes to.
  Q3ThingSize room() const { return room_; }
  // The invulnerability sphere round `fig`, while it holds it or has just let it go, and the
  // cross of a medkit it has just used.
  void add_around(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                  const ge::classic::app::Q3FrameEyes& eyes, ge::classic::app::Q3MeshList& list,
                  const ge::bsp::app::MeshRoom& most);
  // What `fig` wears about its torso: its persistent power, the kamikaze's skulls.
  void add_worn(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
                const ge::morph::TagPose& torso, const ge::classic::app::Q3FrameEyes& eyes,
                ge::classic::app::Q3MeshList& list, const ge::bsp::app::MeshRoom& most);
  // The scene's blasts, sphere hits and juiced spheres.
  void add_blasts(const ThingsFrame& f, const Q3Scene& scene,
                  const ge::classic::app::Q3FrameEyes& eyes, ge::classic::app::Q3MeshList& list,
                  const ge::bsp::app::MeshRoom& most);

 private:
  enum Part : uint8_t {
    kScout,
    kGuard,
    kDoubler,
    kAmmoRegen,
    kSkull,
    kSkullTrail,
    kSphere,
    kBall,
    kWave,
    kHit,
    kJuiced,
    kMedkit,
    kPartCount
  };
  bool place(const ThingsFrame& f, const ge::classic::app::Q3FrameEyes& eyes,
             ge::classic::app::Q3MeshList& list, const ge::bsp::app::MeshRoom& most, Part part,
             const ge::classic::app::Q3ModelOnFrame& on);
  void skulls(const ThingsFrame& f, const Q3Scene& scene, const Q3SceneFigure& fig,
              const ge::morph::TagPose& torso, const ge::classic::app::Q3FrameEyes& eyes,
              ge::classic::app::Q3MeshList& list, const ge::bsp::app::MeshRoom& most);

  std::array<Q3Thing, kPartCount> parts_{};
  std::array<bool, kPartCount> read_{};
  Q3ThingSize room_;
  // When each figure's sphere (by entity) went up, and when it was last seen up, ms.
  struct Sphere {
    int32_t up_ms = -1, last_ms = -1;
  };
  std::unordered_map<int32_t, Sphere> spheres_;
};

}  // namespace shooters_edge::client
