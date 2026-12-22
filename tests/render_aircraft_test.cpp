// The airliners (render/aircraft.hpp): none unless asked for, the same ones for the same seed and
// time, each keeping to its line at its speed, high and inside the sky's reach.
//
// ge:summary Tests for the airliners: off by default, the same every run, straight lines at speed
// ge:keywords test render aircraft airliner contrail flights_at deterministic
// ge:skill render testing
#include <cmath>
#include <vector>

#include "check.hpp"
#include "render/aircraft.hpp"

namespace gr = ge::render;

namespace {
constexpr double kHere[3] = {0, 0, 0};
}

TEST(a_sky_has_none_unless_asked) {
  const gr::FrameView view;
  CHECK(view.traffic.flights == 0);
  CHECK(gr::flights_at(view.traffic, 100, kHere).empty());
}

TEST(the_same_seed_and_time_give_the_same_flights) {
  gr::AirTraffic t;
  t.flights = 8;
  int seen = 0;
  for (int step = 0; step < 42; ++step) {
    const double at = 97.0 * step;
    const std::vector<gr::Flight> a = gr::flights_at(t, at, kHere),
                                  b = gr::flights_at(t, at, kHere);
    CHECK(a.size() == b.size() && a.size() <= 8);
    seen += static_cast<int>(a.size());
    for (size_t i = 0; i < a.size(); ++i) {
      CHECK_BITS(a[i].position[0], b[i].position[0]);
      CHECK(a[i].position[1] >= 9600 && a[i].position[1] <= 12200);
      CHECK(std::hypot(a[i].position[0], a[i].position[2]) < 1.2 * gr::kFlightReach);
    }
  }
  CHECK(seen > 150);  // most of the eight are up at any time
}

TEST(a_flight_keeps_to_its_line_at_its_speed) {
  gr::AirTraffic t;
  t.flights = gr::kMostFlights;
  const std::vector<gr::Flight> a = gr::flights_at(t, 500, kHere),
                                b = gr::flights_at(t, 510, kHere);
  int held = 0;
  for (const gr::Flight& f : a) {
    for (const gr::Flight& g : b) {
      if (f.phase != g.phase) continue;
      const double dx = g.position[0] - f.position[0], dz = g.position[2] - f.position[2];
      CHECK(std::fabs(std::hypot(dx, dz) - 10 * f.speed) < 1e-6);
      CHECK(std::fabs(dx * std::cos(f.heading) - dz * std::sin(f.heading)) < 1e-6);
      ++held;
    }
  }
  CHECK(held > 6);
}
