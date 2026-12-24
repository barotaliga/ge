// THE LIGHT IN A MAP'S FOG, as the window keeps it (render/living_fog.hpp): the engine's passes,
// and the light in the map's air (relight/air.hpp), which is worked out once a map on a thread of
// its own, the first time a frame has a fog to light. A map with no fog pays for none of it.
//
// ge:summary The window's lit fog: the living fog's passes, its map's air and its fade-in
// ge:keywords living-fog distance-fog r_fog r_fog_density air-field world-draw fog-light
// ge:skill brush shooter
// ge:test tests/shooters_edge_living_test.cpp
#pragma once

#include <atomic>
#include <future>
#include <memory>

#include "brush/living.hpp"
#include "relight/air.hpp"
#include "render/living_fog.hpp"

namespace shooters_edge::client {

struct AirFog {
  AirFog() = default;
  AirFog(const AirFog&) = delete;  // `job` reads this one where it stands
  AirFog& operator=(const AirFog&) = delete;
  ~AirFog() { stop = true; }  // the work ends within a few hundredths of a second

  std::atomic<bool> stop{false};
  std::future<ge::relight::AirField> job;
  std::shared_ptr<const ge::brush::LivingLight> light;  // what that air is worked out from
  ge::relight::AirField air;                            // the air the renderer has
  double near[3] = {0, 0, 0};  // the light round the eye, eased: the fog's while it has none
  bool near_read = false;      // and it was read on the last frame
  bool ready = false;          // and it has one of this map's
  bool wait = false;           // a lab's world: the air waited for and shown whole at once
  double shown = 0;            // the share of the fog's colour that is its light, 0..1
  double last_s = 0;           // the last frame's clock
  double eye[3] = {0, 0, 0};   // and eye, m
  bool kept = false;           // the last frame drew it
  ge::render::LivingFog fog;   // made at the first frame that asks (`fog.slices` 0: not yet)
};

}  // namespace shooters_edge::client
