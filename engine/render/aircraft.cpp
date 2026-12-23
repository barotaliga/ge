// The flights dealt and written for the pass (render/aircraft.hpp).
//
// ge:summary flights_at: airliners as a pure function of seed and time; the pass's buffer
// ge:keywords render aircraft airliner contrail flights_at write_flights airway deal
// ge:skill render
// ge:test tests/render_aircraft_test.cpp
#include "render/aircraft.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"

namespace ge::render {

std::vector<Flight> flights_at(const AirTraffic& traffic, double time, const double eye[3]) {
  std::vector<Flight> out;
  const int n = std::clamp(traffic.flights, 0, kMostFlights);
  // The two airways most of them keep to.
  core::Rng way = core::make_rng(traffic.seed * 7919u + 17u);
  const double airway = core::next(way) * core::kPi;
  for (int k = 0; k < n; ++k) {
    // The slot's turn: long enough for the slowest to cross, and a gap of its own.
    core::Rng slot = core::make_rng(traffic.seed * 104729u + static_cast<uint32_t>(k) * 31u);
    const double turn = 2 * kFlightReach / 225 + 40 + 260 * core::next(slot);
    const double at = time + turn * core::next(slot);
    const double count = std::floor(at / turn);
    core::Rng rng = core::make_rng(traffic.seed * 15485863u + static_cast<uint32_t>(k) * 7907u +
                                   static_cast<uint32_t>(static_cast<int64_t>(count)) * 611953u);
    Flight f{};
    const double kind = core::next(rng), side = core::next(rng), off = core::next(rng);
    f.heading = kind < 0.45   ? airway + 0.06 * (off - 0.5)
                : kind < 0.75 ? airway + 1.1 + 0.06 * (off - 0.5)
                              : off * 2 * core::kPi;
    if (side < 0.5) f.heading += core::kPi;
    f.speed = core::range(rng, 225, 260);
    const double away = core::range(rng, -1, 1);
    const double pass = away * std::fabs(away) * 32000;  // nearer lines more often
    const double height = core::range(rng, 9600, 12200);
    f.span = core::next(rng) < 0.6 ? 36 : 62;
    const double damp = std::clamp(traffic.trails * 1.3 + core::range(rng, -0.5, 0.35), 0.0, 1.0);
    f.trail_s = 14 + 46 * damp + 800 * damp * damp * damp;
    f.spread = 26 + 60 * damp;
    f.phase = core::next(rng);
    const double run = (at - count * turn) * f.speed - kFlightReach;
    if (run > kFlightReach) continue;  // gone, and its slot's next not dealt yet
    const double s = core::libm::sin(f.heading), c = core::libm::cos(f.heading);
    f.position[0] = eye[0] + s * run + c * pass;
    f.position[1] = height;
    f.position[2] = eye[2] + c * run - s * pass;
    out.push_back(f);
  }
  return out;
}

wgpu::Buffer create_flight_buffer(gpu::Device& device) {
  wgpu::BufferDescriptor d{};
  d.label = "sky.flights";
  d.size = static_cast<uint64_t>(kMostFlights) * kFlightFloats * sizeof(float);
  d.usage = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopyDst;
  return device.device.CreateBuffer(&d);
}

int write_flights(const wgpu::Queue& queue, const wgpu::Buffer& buffer, const FrameView& view) {
  if (view.traffic.flights <= 0) return 0;
  // Where the game's world lies says nothing of the sky: a level's is dealt round its own middle.
  const double middle[3] = {0, 0, 0};
  const std::vector<Flight> flights = flights_at(view.traffic, view.time_s, middle);
  std::array<float, static_cast<size_t>(kMostFlights) * kFlightFloats> rows{};
  for (size_t i = 0; i < flights.size(); ++i) {
    const Flight& f = flights[i];
    const double height = f.position[1] - view.altitude_m;
    const double row[kFlightFloats] = {f.position[0] - view.eye[0],
                                       height - view.eye[1],
                                       f.position[2] - view.eye[2],
                                       f.speed,
                                       core::libm::sin(f.heading),
                                       core::libm::cos(f.heading),
                                       f.span,
                                       f.trail_s,
                                       f.spread,
                                       f.phase,
                                       height,
                                       0};
    for (size_t c = 0; c < kFlightFloats; ++c) {
      rows[i * kFlightFloats + c] = static_cast<float>(row[c]);
    }
  }
  queue.WriteBuffer(buffer, 0, rows.data(), rows.size() * sizeof(float));
  return static_cast<int>(flights.size());
}

}  // namespace ge::render
