// Return to Castle Wolfenstein's map light settings (games/rtcw/client/rtcw_cvars_map.hpp): the
// display's share of the light is none until its ramp is used, and another game's values go.
//
// ge:summary Tests of Return to Castle Wolfenstein's map light settings
// ge:keywords test rtcw add_rtcw_map_cvars r_overbrightbits r_ignorehwgamma r_ambientscale
// ge:skill testing console
#include "shooters_edge/games/rtcw/client/rtcw_cvars_map.hpp"

#include "check.hpp"
#include "console/console.hpp"

namespace {

TEST(the_display_takes_no_share_of_the_light_until_its_ramp_is_used) {
  ge::console::Console c;
  ge::classic::Q3FxSwitches on;
  on.bright_bits = 2;
  on.show_tris = true;  // another game's, left behind
  shooters_edge::client::add_rtcw_map_cvars(c.cvars(), on);
  CHECK(!on.show_tris);
  CHECK(on.map_bright_bits == 2 && on.bright_bits == 0);
  CHECK(on.ambient_scale == 0.5f && on.directed_scale == 1.0f);
  c.execute("r_overBrightBits 2");
  CHECK(on.bright_bits == 0);  // kept, and still none shown
  c.execute("r_ignorehwgamma 0");
  CHECK(on.bright_bits == 2);
  c.execute("r_overBrightBits 1");
  CHECK(on.bright_bits == 1);
  c.execute("r_ignorehwgamma 1");
  CHECK(on.bright_bits == 0);
  c.execute("r_mapOverBrightBits 3");
  CHECK(on.map_bright_bits == 3);
  CHECK(on.picture_gamma == 1.3f);
  c.execute("r_gamma 1");
  CHECK(on.picture_gamma == 1);
  c.execute("r_subdivisions 8");  // its generation's
  CHECK(on.subdivisions == 8);
  CHECK(on.draw_sun);
  c.execute("r_drawSun 0");
  CHECK(!on.draw_sun);
}

}  // namespace
