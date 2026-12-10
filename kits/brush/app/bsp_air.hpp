// THE AIR OVER A BSP MAP: the wind that blows a map's flames, sparks and pools, and the hour the
// sun stands at, turned by the server's cvars.
//
//   sv_wind         m/s    the mean wind, 10 m over open ground
//   sv_wind_dir      deg    the bearing it blows FROM (0 the map's +z, clockwise from above)
//   sv_gust         0..1   the gusts' strength (the speed's deviation over its mean)
//   sv_hour         -1..24 the hour the sun stands at (-1: the map's own, picked from its sky)
//
// No rain, snow or storm falls on a BSP map: the classic levels keep the sky they were made with.
//
// ge:summary The air over a BSP map: the wind's and the sun's hour's cvars, the wind at a time
// ge:keywords air wind gusts bsp cvars sv_wind sv_wind_dir sv_gust sv_hour time-of-day
// ge:keywords add_air_cvars wind_air
// ge:skill brush render
// ge:test tests/brush_air_test.cpp
#pragma once

#include "console/cvar.hpp"

namespace ge::brush::app {

// The values the cvars write, in their own units.
struct AirCvars {
  double wind = 4, wind_from = 210, gust = 0.25;
  double hour = -1;  // the sun's hour, 0 .. 24 (bsp_sky.hpp's at_hour); -1 the map's own pick
};

// Register the air's cvars on `cvars` (the server's), bound to `out`.
void add_air_cvars(console::Cvars& cvars, AirCvars& out);

// The wind's velocity at `t` s over the open map (m/s: the mean from sv_wind_dir, its gusts and
// veer): what a fire's flames and sparks are blown by.
void wind_air(const AirCvars& c, double t, double out[3]);

}  // namespace ge::brush::app
