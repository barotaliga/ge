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

TEST(the_maps_own_wind_is_a_breeze_over_the_floors_and_leaves_the_sky_its_own) {
  con::Cvars cvars;
  ba::AirCvars c;
  ba::add_air_cvars(cvars, c);
  CHECK(c.wind < 0 && c.wind_from < 0);  // the map's own by default
  CHECK(std::fabs(ba::ground_wind(c) - ba::kGroundWind) < 1e-12);
  CHECK(std::fabs(ba::ground_from(c) - ba::kGroundFrom) < 1e-12);
  ba::SkyPick sky = ba::pick_sky({}, "e1m1");
  ba::night_over(sky, "e1m1");
  const double own = sky.wind, own_from = sky.wind_from;
  ba::air_over_sky(c, sky);
  CHECK_BITS(sky.wind, own);
  CHECK_BITS(sky.wind_from, own_from);
  // Set, the wind is the same over the floors and aloft, where the clouds drift on it.
  cvars.set("sv_wind", "20", con::Source::local);
  cvars.set("sv_wind_dir", "90", con::Source::local);
  ba::air_over_sky(c, sky);
  CHECK(std::fabs(sky.wind - 20) < 1e-12);
  CHECK(std::fabs(sky.wind_from - 3.14159265358979323846 / 2) < 1e-12);
  CHECK(std::fabs(ba::ground_wind(c) - 20) < 1e-12);
  CHECK(std::fabs(ba::ground_from(c) - 90) < 1e-12);
}
