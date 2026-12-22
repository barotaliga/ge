// A spent case's solved flight: it lies on the floor it met, its arcs join, its landings are in
// order and weaken, a wall turns it back, an edge does not leave it hanging, water stops it.
//
// ge:summary Tests of the spent cases' flight solver
// ge:keywords test render casing flight bounce slide rest landing ledge water
// ge:skill render testing
#include "render/casing.hpp"

#include <cmath>

#include "check.hpp"
#include "render/casings.hpp"

namespace gr = ge::render;

namespace {

struct Room {
  double floor_ends_x = 1e9;  // past this the floor is 2 m lower
  double wall_x = 1e9;        // a wall facing -x
};

bool room_trace(void* world, const double from[3], const double to[3], gr::CasingTouch& touch) {
  const Room& r = *static_cast<const Room*>(world);
  double best = 2;
  for (const double level : {0.0, -2.0}) {
    if (from[1] < level || to[1] >= level) continue;
    const double u = (from[1] - level) / (from[1] - to[1]);
    const double x = from[0] + (to[0] - from[0]) * u;
    if ((level < 0) == (x > r.floor_ends_x) && u < best) {
      best = u;
      touch.normal[0] = 0;
      touch.normal[1] = 1;
      touch.face = level < 0 ? 2 : 1;
    }
  }
  if (from[0] <= r.wall_x && to[0] > r.wall_x) {
    const double u = (r.wall_x - from[0]) / (to[0] - from[0]);
    if (u < best) {
      best = u;
      touch.normal[0] = -1;
      touch.normal[1] = 0;
      touch.face = 3;
    }
  }
  touch.normal[2] = 0;
  if (best > 1) return false;
  for (int k = 0; k < 3; ++k) touch.at[k] = from[k] + (to[k] - from[k]) * best;
  return true;
}

gr::CasingThrow thrown(uint32_t seed) {
  gr::CasingThrow t;
  t.look = gr::casing_look("case.rifle");
  t.at[1] = 1.4;
  t.vel[0] = 2;
  t.vel[1] = 1.5;
  t.spin[1] = 20;
  t.spin[2] = 5;
  t.seed = seed;
  return t;
}

double apart(const double a[3], const double b[3]) {
  double d = 0;
  for (int k = 0; k < 3; ++k) d += (a[k] - b[k]) * (a[k] - b[k]);
  return std::sqrt(d);
}

}  // namespace

TEST(a_case_comes_to_lie_along_the_floor) {
  Room room;
  for (uint32_t seed = 0; seed < 64; ++seed) {
    const gr::CasingFlight f = gr::fly_casing(thrown(seed), room_trace, &room);
    CHECK((f.record.arc_count & gr::kCasingFalls) == 0);
    CHECK(f.landing_count >= 1);
    CHECK(f.still_s > 0.5 && f.still_s < 4);
    double at[3], way[3];
    gr::casing_at(f.record, f.still_s + 1, at, way);
    CHECK(std::abs(at[1] - f.record.radius_m) < 1e-3);
    CHECK(std::abs(way[1]) < 1e-3);
    for (uint32_t k = 1; k < f.landing_count; ++k)
      CHECK(f.landings[k].at_s > f.landings[k - 1].at_s);
    CHECK(f.landings[0].speed > f.landings[f.landing_count - 1].speed - 1e-9);
  }
}

TEST(its_arcs_join) {
  Room room;
  room.wall_x = 0.6;
  for (uint32_t seed = 0; seed < 64; ++seed) {
    const gr::CasingFlight f = gr::fly_casing(thrown(seed), room_trace, &room);
    const uint32_t n = f.record.arc_count & 0xff;
    for (uint32_t k = 1; k < n; ++k) {
      double a[3], b[3], wa[3], wb[3];
      const double t = static_cast<double>(f.record.arcs[k].from_s);
      gr::casing_at(f.record, t - 1e-5, a, wa);
      gr::casing_at(f.record, t + 1e-5, b, wb);
      // A bounce near the floor may leave a chord's own error, never a jump the eye sees.
      CHECK(apart(a, b) < 0.012);
      CHECK(apart(wa, wb) < 0.02);
    }
  }
}

TEST(a_wall_turns_it_back_and_an_edge_does_not_hold_it) {
  Room room;
  room.wall_x = 0.6;
  for (uint32_t seed = 0; seed < 32; ++seed) {
    const gr::CasingFlight f = gr::fly_casing(thrown(seed), room_trace, &room);
    CHECK(f.landings[0].face == 3);
    double at[3], way[3];
    for (double t = 0; t < 4; t += 0.05) {
      gr::casing_at(f.record, t, at, way);
      CHECK(at[0] < 0.6);
    }
  }
  Room ledge;
  ledge.floor_ends_x = 1.9;
  for (uint32_t seed = 0; seed < 64; ++seed) {
    const gr::CasingFlight f = gr::fly_casing(thrown(seed), room_trace, &ledge);
    if ((f.record.arc_count & gr::kCasingFalls) != 0) continue;
    double at[3], way[3];
    gr::casing_at(f.record, f.still_s + 1, at, way);
    const double level = at[0] > ledge.floor_ends_x ? -2 : 0;
    CHECK(std::abs(at[1] - level - f.record.radius_m) < 2e-3);
  }
}

TEST(water_stops_it_and_it_sinks) {
  Room room;
  gr::CasingThrow t = thrown(4);
  t.wet = true;
  const gr::CasingFlight f = gr::fly_casing(t, room_trace, &room);
  double at[3], way[3];
  gr::casing_at(f.record, 0.5, at, way);
  CHECK(at[0] < 0.15);
  CHECK(at[1] < 1.4 && at[1] > 0.9);
  CHECK(f.still_s > 1.8);
}

TEST(nothing_to_meet_lets_it_go) {
  const gr::CasingFlight f = gr::fly_casing(thrown(1), nullptr, nullptr);
  CHECK((f.record.arc_count & gr::kCasingFalls) != 0);
  CHECK(f.landing_count == 0);
  CHECK(f.record.over > 3 && f.record.over < 5);
}

TEST(a_flight_solved_by_the_caller_is_kept_on_the_rings_clock) {
  Room room;
  gr::Casings solved, kept;
  solved.ring.resize(solved.settings.capacity);
  kept.ring.resize(kept.settings.capacity);
  for (uint32_t k = 0; k < 2; ++k) {
    gr::CasingThrow t = thrown(k + 1);
    t.born_s = 50 + k;
    const gr::CasingFlight f = gr::add_casing(solved, t, room_trace, &room);
    gr::keep_casing(kept, gr::fly_casing(t, room_trace, &room), t.born_s);
    CHECK(kept.ring[k].born == solved.ring[k].born);
    CHECK(kept.ring[k].over == f.record.over);
  }
  CHECK(kept.added == 2 && gr::casings_live(kept));
}

TEST(every_look_is_found_by_its_name) {
  for (const gr::CasingLook& l : gr::casing_looks()) CHECK(gr::casing_look(l.id) == &l);
  CHECK(gr::casing_look("case.none") == nullptr);
}
