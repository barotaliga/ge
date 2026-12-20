// The air over a BSP map: its cvars and the wind at a time.
//
// ge:summary The air over a BSP map: the wind's and the hour's cvars bound, the wind at a time
// ge:keywords air wind bsp cvars wind_air gusts veer
// ge:skill brush render
// ge:test tests/brush_air_test.cpp
#include "brush/app/bsp_air.hpp"

#include <cstdint>
#include <string>

#include "core/math.hpp"
#include "core/num_text.hpp"
#include "wind/field.hpp"

namespace ge::brush::app {

namespace con = ge::console;

void add_air_cvars(con::Cvars& cvars, AirCvars& out) {
  struct Number {
    std::string_view name;
    double fallback, min, max;
    std::string_view help;
    std::string_view values;
    double* field;
  };
  const Number numbers[] = {
      {"sv_wind", out.wind, -1, 60,
       "How fast the wind blows on average, in metres a second, over the floors and aloft where "
       "the clouds drift.",
       "-1: the map's own (a breeze of 4 over the floors, its sky's wind aloft, the default); "
       "0..60: that speed everywhere",
       &out.wind},
      {"sv_wind_dir", out.wind_from, -1, 360,
       "The bearing the wind blows from, in degrees clockwise from the map's +z.",
       "-1: the map's own (210 over the floors, its sky's aloft, the default); 0..360: that "
       "bearing everywhere",
       &out.wind_from},
      {"sv_gust", out.gust, 0, 1, "The gusts' strength, the speed's deviation over its mean.",
       "0: a steady wind; 0..1: that share (0.25 the default)", &out.gust},
      {"sv_hour", out.hour, -1, 24,
       "The hour the sun stands at, up at 5, high in the south at noon and down at 19.",
       "-1: the map's own, picked from its sky (the default); 0..24: that hour", &out.hour},
  };
  for (const Number& n : numbers) {
    const std::string fallback = core::num::to_string(n.fallback);
    cvars.bind({.name = n.name,
                .fallback = fallback,
                .flags = con::kServer | con::kServerInfo,
                .help = n.help,
                .kind = con::CvarKind::number,
                .min = n.min,
                .max = n.max,
                .values = n.values},
               n.field);
  }
}

double ground_wind(const AirCvars& c) { return c.wind < 0 ? kGroundWind : c.wind; }

double ground_from(const AirCvars& c) { return c.wind_from < 0 ? kGroundFrom : c.wind_from; }

void air_over_sky(const AirCvars& c, SkyPick& pick) {
  if (c.wind >= 0) pick.wind = c.wind;
  if (c.wind_from >= 0) pick.wind_from = c.wind_from * core::kPi / 180;
}

void wind_air(const AirCvars& c, double t, double out[3]) {
  constexpr double kDeg = core::kPi / 180;
  constexpr uint32_t kGustSeed = 0x77e47e5u;
  wind::Field f;
  f.mean = ground_wind(c);
  f.from = ground_from(c) * kDeg;
  wind::lay_gusts(f, kGustSeed, c.gust);
  const wind::Air air = wind::open_at(f, t);
  out[0] = air.x;
  out[1] = air.y;
  out[2] = air.z;
}

}  // namespace ge::brush::app
