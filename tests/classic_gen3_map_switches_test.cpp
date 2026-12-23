// The third generation's map picture settings (games/shooters_edge/classic/
// gen3_map_switches.hpp) over a game's own switches: the defaults registered are the fields', the
// cheats are refused without cheats, and the walls' brightness moves our light.
//
// ge:summary Tests: the third generation's map picture settings over a game's switches
// ge:keywords test gen3 map-switches add_gen3_map_cvars bind_gen3_texture_light r_intensity cheats
// ge:skill classic console testing
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/classic/gen3_map_switches.hpp"

namespace con = ge::console;
namespace gc = ge::classic;

TEST(registering_the_settings_leaves_every_switch_at_its_default) {
  con::Console c;
  gc::Gen3MapSwitches on;
  gc::add_gen3_map_cvars(c.cvars(), on);
  const gc::Gen3MapSwitches fresh;
  CHECK(on.near_units == fresh.near_units && on.curve_error == fresh.curve_error);
  CHECK(on.subdivisions == fresh.subdivisions && on.wall_films == fresh.wall_films);
  CHECK(on.map_bright_bits == fresh.map_bright_bits && on.bright_bits == fresh.bright_bits);
  CHECK(on.ambient_scale == fresh.ambient_scale && on.directed_scale == fresh.directed_scale);
  CHECK(on.lod_scale == fresh.lod_scale && on.lod_bias == fresh.lod_bias);
  CHECK(on.draw_world && on.detail_stages && !on.vertex_light && on.show_images == 0);
}

TEST(a_saved_setting_moves_its_switch_and_a_cheat_waits_for_cheats) {
  con::Console c;
  gc::Gen3MapSwitches on;
  gc::add_gen3_map_cvars(c.cvars(), on);
  c.execute("r_nocurves 1; r_showtris 1; r_lodbias 2; r_detailtextures 0\n");
  CHECK(!on.no_curves && !on.show_tris && on.lod_bias == 2 && !on.detail_stages);
  c.execute("sv_cheats 1; r_nocurves 1; r_showtris 1\n");
  CHECK(on.no_curves && on.show_tris);
}

TEST(a_game_whose_skies_name_a_sun_may_leave_it_out) {
  con::Console c;
  gc::Gen3MapSwitches on;
  gc::add_gen3_sun_cvar(c.cvars(), on);
  CHECK(on.draw_sun);
  c.execute("r_drawSun 0\n");
  CHECK(!on.draw_sun);
}

TEST(the_walls_brightness_is_our_light_twice_over) {
  con::Console c;
  double light = 2;
  gc::bind_gen3_texture_light(c.cvars(), light);
  c.execute("r_intensity 1.5\n");
  CHECK(light == 3);
  c.execute("r_intensity 9\n");  // held to the range
  CHECK(light == 5);
}
