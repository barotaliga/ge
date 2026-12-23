// AIRLINERS AND THEIR TRAILS: the flights crossing a sky ten kilometres up, as points on their
// great straight lines, a pure function of a seed and the time, so every client and every replay
// sees the same ones and nothing is kept between frames.
//
// - A FLIGHT is dealt whole: where its line passes the eye's ground (to 32 km off), its heading
// (most
//   along one of two airways, the rest any), its height (9.6 to 12.2 km), its speed (225 to
//   260 m/s), its size, and how damp its air is. It flies kFlightReach each way past the eye and is
//   dealt again; the slots are staggered, so one leaves as another comes.
// - ITS TRAIL is drawn back from it by age: a pair of dense threads a wing apart that merge in a
// few
//   seconds, spread as damp air lets them (a few hundred metres in ten minutes), lumpy as the wake
//   rolls up, carried off by the wind aloft. In dry air it is a dash that melts within a minute.
// - AT NIGHT it is its lights: a red beacon, white strobes in pairs, the steady green, red and
//   white of its wings and tail.
//
// A game asks for them (`FrameView::traffic`, none by default). They are drawn at the end of the
// sky pass, before the cloud, so every cloud lies in front of them (render/aircraft.wgsl).
//
// ge:summary Airliners over a sky and their trails: dealt off a seed and the time, one mesh
// ge:keywords render aircraft airplane airliner contrail vapour-trail flight air-traffic strobe
// ge:keywords beacon navigation-lights flights_at most-flights
// ge:skill render
// ge:test tests/render_aircraft_test.cpp
#pragma once

#include <vector>

#include "gpu/device.hpp"
#include "render/view.hpp"

namespace ge::render {

// How far past the eye's ground a flight comes and goes, m.
inline constexpr double kFlightReach = 95000;

struct Flight {
  double position[3];  // world m, at the time asked for (y over the world's 0)
  double heading;      // rad, a world heading
  double speed;        // m/s
  double span;         // the wings', m (its length about the same)
  double trail_s;      // the age its trail is gone at, s
  double spread;       // the trail's width at a minute old, m
  double phase;        // 0..1, its lights' and its lumps' own
};

// The flights in the air at `time` s round `eye` (world m), `traffic.flights` of them at most.
std::vector<Flight> flights_at(const AirTraffic& traffic, double time, const double eye[3]);

// The pass's buffer: a header, then kMostFlights rows of three vec4 (render/aircraft.wgsl's
// `Craft`).
inline constexpr int kFlightFloats = 12;
wgpu::Buffer create_flight_buffer(gpu::Device& device);
// Fills it for this frame; how many flights to draw.
int write_flights(const wgpu::Queue& queue, const wgpu::Buffer& buffer, const FrameView& view);
// The vertices one flight is drawn with (render/aircraft.wgsl).
inline constexpr uint32_t kFlightVertices = 40 * 6 + 6 + 5 * 6;

}  // namespace ge::render
