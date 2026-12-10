// kits/brush/app/bsp_air.hpp: the air over a BSP map. Its cvars are registered with the server's
// tier and their ranges and write the values it reads; the wind blows from the bearing it is set
// from, at about its mean, and a still air is still.
//
// ge:summary Tests for the air over a BSP map: the cvars, the wind's bearing and strength
// ge:keywords test brush bsp air wind cvars sv_wind sv_wind_dir sv_hour wind_air
// ge:skill brush testing
#include <cmath>

#include "brush/app/bsp_air.hpp"
#include "check.hpp"
#include "console/cvar.hpp"

namespace {

namespace ba = ge::brush::app;
namespace con = ge::console;

}  // namespace

TEST(the_cvars_are_registered_on_the_server_and_write_the_values) {
  con::Cvars cvars;
  ba::AirCvars c;
  ba::add_air_cvars(cvars, c);
  for (const char* name : {"sv_wind", "sv_wind_dir", "sv_gust", "sv_hour"}) {
    CHECK(cvars.find(name) != nullptr);
    CHECK((cvars.find(name)->flags & con::kServer) != 0);
  }
  for (const char* gone : {"sv_weather", "sv_precip", "sv_rain", "r_precip", "r_lightning"})
    CHECK(cvars.find(gone) == nullptr);
  cvars.set("sv_wind", "12", con::Source::local);
  cvars.set("sv_gust", "3", con::Source::local);  // clamped to its range
  cvars.set("sv_hour", "13", con::Source::local);
  CHECK(std::fabs(c.wind - 12) < 1e-12);
  CHECK(std::fabs(c.gust - 1) < 1e-12);
  CHECK(std::fabs(c.hour - 13) < 1e-12);
}

TEST(the_wind_blows_from_its_bearing_and_a_still_air_is_still) {
  ba::AirCvars c;
  c.wind = 10;
  c.wind_from = 0;  // from the map's +z: blowing toward -z
  c.gust = 0;
  double air[3];
  ba::wind_air(c, 5, air);
  CHECK(air[2] < -5);
  CHECK(std::fabs(air[0]) < 5);
  c.wind = 0;
  ba::wind_air(c, 5, air);
  CHECK(std::fabs(air[0]) + std::fabs(air[1]) + std::fabs(air[2]) < 1e-9);
}
