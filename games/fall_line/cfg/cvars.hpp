// FALL LINE'S CVARS: every setting the game lets a cfg change, and the struct each writes into.
// The app execs its cfgs (console/cfg.hpp's startup order) into a `Settings` before it opens the
// window and makes the frame, then reads the struct; the play executable registers the same cvars
// so `ge cvar` and `ge cfg` answer for the game without a screen. Everything else Fall Line reads
// stays a constant in code (docs/console.md § Tiers).
//
//   vid_width vid_height vid_vsync      the window (A, latched: read at startup)
//   r_taa r_scale r_occlusion r_shadowsize r_bloom r_snow r_trails r_spray r_precip
//   r_precip_density r_splashes r_wet r_lightning r_weather r_clouds r_sunsize r_moonsize
//   r_lights r_lights_shadows r_fog r_fog_quality
//                                       the picture (A, latched: the frame is made once)
//   r_sharpen r_sunrays r_flare r_vignette r_chromatic r_grain r_lensdirt r_motionblur r_ao
//   r_ao_radius r_dof r_dof_focus
//   r_contrast r_saturation r_temperature r_tint r_gamma
//                                       the lens, the film and the grade's knobs (A, latched)
//   cl_view                             the camera: a rung or a still view (A)
//   cam_chase_dist cam_chase_up fov_speed cam_blend v_motion v_shake, and the first
//   person's (fov v_eyeheight v_bob* cl_roll* v_kick* v_idlescale v_landdip, read by no
//   rung of Fall Line's)                 the camera's settings (engine/camera/cvars.hpp, A)
//   volume s_wind s_effects s_mute s_thunder
//                                       the sound's faders, and the storm's thunder heard (A)
//   scr_format scr_quality scr_chroma   F12's screenshots (engine/capture/screenshot.hpp, A)
//   sv_seed sv_hour                     the run's map and hour (the server's, server info)
//   sv_weather sv_snowfall sv_snowline sv_fog sv_wind sv_wind_dir sv_cover sv_clouds_density
//   sv_skyrate sv_clouds_height sv_clouds_thickness sv_clouds_speed sv_storm
//                                       the sky over the run, picked by hand, and how fast its
//                                       hour runs (the server's, server info; sim/sky.hpp)
//   sv_skytype sv_skyair sv_skydust sv_sunsize sv_sun2 sv_planet sv_planet_dir sv_planet_el
//   sv_ring sv_nebula sv_skystars sv_skyglow
//                                       the kind of sky (render/sky_style.hpp's types) and its
//                                       knobs (the server's, server info; app/sky_type.hpp)
//   sv_lethal sv_armyfire sv_helis sv_paras
//                                       the hunt: whether the army shoots to kill, fires at all,
//                                       and sends its helicopters and paramotors (the server's)
//
// ge:summary Fall Line's cvars: the window, the picture, the camera, the sound, the map, the hunt
// ge:keywords fall-line cvars settings cfg vid_width r_taa r_bloom r_shadowsize cl_view volume
// ge:keywords s_mute sv_seed sv_hour add_cvars register_cvars sv_weather sv_snowfall sv_fog
// ge:keywords sv_wind sv_wind_dir sv_cover sv_clouds_density sv_skyrate r_clouds
// ge:keywords r_lights r_lights_shadows lamps
// ge:keywords sv_clouds_thickness sv_skytype sky-type sky-knobs cam_chase_dist v_motion r_precip
// ge:keywords r_precip_density r_splashes r_wet sv_snowline rain sv_clouds_height sv_clouds_speed
// ge:keywords sv_storm r_lightning s_thunder thunderstorm
// ge:keywords r_sunsize r_moonsize disc-size
// ge:keywords sv_lethal sv_armyfire sv_helis sv_paras hunt army
// ge:keywords r_sharpen r_sunrays r_flare r_vignette r_chromatic r_grain r_lensdirt r_contrast
// ge:keywords r_saturation r_temperature r_tint r_gamma post-effects
// ge:keywords r_motionblur r_ao r_dof r_dof_focus depth-of-field scr_format scr_quality scr_chroma
// ge:skill console sim
// ge:test tests/fall_line_cvars_test.cpp
#pragma once

#include <cstdint>
#include <string>

#include "camera/cvars.hpp"
#include "capture/screenshot.hpp"
#include "console/console.hpp"

namespace fall_line::cfg {

struct Settings {
  // The window.
  int32_t width = 1280, height = 720;
  bool vsync = true;
  // The picture: app/frame.hpp's FrameOptions, the player's half of it.
  // r_quality: custom (the settings below rule), low, medium, high, top, auto or 0..1 (the
  // quality ladder's picture, app/ladder.hpp's quality_pick, over the ladder's rows below);
  // r_budget: the GPU ms a frame `auto` fits.
  std::string quality = "custom";
  double budget_ms = 8.3;
  bool taa = true;
  double scale = 1.0;
  bool occlusion = true;
  uint32_t shadow_size = 2048;
  double bloom = 0.04;
  bool snow = true, trails = true, spray = true, weather = true;
  bool precip = true, splashes = true, wet = true;  // what falls, the rain's splashes, wet ground
  bool lights = true, light_shadows = true;         // the lamps after dark, their shadows
  bool lightning = true;                            // a thunderstorm's flashes and channels drawn
  bool fog_drawn = true;        // r_fog: the map's mists and the fog in areas drawn
  uint32_t fog_quality = 2;     // r_fog_quality: the froxels, 0 low .. 3 top (app/mists.hpp)
  bool reflections = true;      // r_reflections: the scene mirrored in the wet ground
  double precip_density = 1.0;  // the share of the falling particles, 0.25..2
  double clouds = 1.0;          // the share of the cloud march's steps; 0: no layer drawn
  double disc_sun = 1.0, disc_moon = 1.0;  // r_sunsize r_moonsize: the discs drawn larger, 0.5..20
  // The lens and the film, each 0..1 (0: off), and the grade's knobs (render/grade.hpp).
  double sharpen = 0.3, sunrays = 0.5, flare = 0, vignette = 0.25, chromatic = 0, grain = 0,
         lensdirt = 0, motionblur = 0;
  double ao = 0.6, ao_radius = 1.5;  // the ambient occlusion's strength (0: off) and reach, m
  double dof = 0, dof_focus = 0;     // depth of field's strength (0: off), its focus (0: subject)
  double contrast = 1, saturation = 1, temperature = 0, tint = 0, gamma = 1;
  // The camera.
  std::string view = "chase";
  ge::camera::CameraCvars camera;  // the camera's settings, in metres (no cl_camera: cl_view)
  // The sound: sound/mix.hpp's Faders.
  float volume = 0.8f, wind = 1, effects = 1;
  bool mute = false;
  bool thunder = true;  // a thunderstorm's thunder heard
  // The run.
  double seed = 38;
  double hour = -1;  // the map's own start hour when negative
  // The sky over the run (sim/sky.hpp): a weather word or "map", then each kept where negative.
  std::string sky = "map";
  double fall = -1, fog = -1;
  double snowline = -1;  // the snow line, a share of the mountain's height (rain under it)
  double storm = -1;     // a thunderstorm's strength, 0 none .. 1 severe (-1: the map's)
  double air = -1, air_from = -1;  // the mean wind, m/s at 10 m; the heading it blows from, deg
  double cover = -1;               // the broken sky's cloud cover, 0..1
  double thick = -1;               // how dense the clouds are, 0 thin .. 1 thick
  double cloud_height = -1;        // the lowest layer's base over the floor, m
  double cloud_thickness = -1;     // the lowest layer's height from its base to its top, m
  double cloud_speed = -1;         // the clouds' share of the wind aloft (1: the true wind)
  double sky_rate = 0;             // the sky's hours per hour of the run (0: the hour stands)
  // The kind of sky (render/sky_style.hpp's type names) and its knobs, each kept where negative
  // (render/sky_style.hpp's SkyKnobs; angles in degrees).
  std::string cloud_kinds = "map";  // sv_clouds: the kinds of cloud drawn (map: the map's)
  std::string sky_type = "earth";
  std::string moons = "type";  // sv_moons: the moons over the sky (app/sky_type.hpp)
  double sky_air = -1, sky_dust = -1, sun_size = -1, sun2 = -1;
  double planet = -1, planet_dir = -1, planet_el = -1, ring = -1;
  double nebula = -1, sky_stars = -1, sky_glow = -1;
  // The hunt (sim/hunt_cfg.hpp hands them to a run's wanted level and army).
  bool lethal = true;  // the army shoots to kill; off, it chases him down and arrests him
  bool army_fire = true;
  bool helis = true;
  bool paras = true;
  // F12's screenshots (the window's writer reads them each time one is handed in).
  ge::capture::ScreenshotSettings screenshot;
};

// Every cvar above, bound to `s`'s fields (which take the defaults now).
void add_cvars(ge::console::Console& c, Settings& s);

// The play contract's hook (engine/play/game.hpp): the cvars on a Settings the console keeps.
void register_cvars(ge::console::Console& c);

}  // namespace fall_line::cfg
