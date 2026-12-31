// Return to Castle Wolfenstein's effect settings (games/rtcw/client/rtcw_effects.hpp).
//
// ge:summary Tests of Return to Castle Wolfenstein's effect settings and what -1 leaves the game
// ge:keywords test rtcw rtcw_effects add_rtcw_effect_cvars cg_brasstime cg_marktime
// ge:skill testing console
#include "shooters_edge/games/rtcw/client/rtcw_effects.hpp"

#include "check.hpp"
#include "console/console.hpp"

namespace {

namespace cl = shooters_edge::client;
using ge::classic::RtcwRelease;

TEST(rtcw_effect_settings_leave_the_campaign_and_a_match_their_own_until_told) {
  ge::console::Console c;
  cl::RtcwEffects on;
  on.glows = 0;  // left behind
  cl::add_rtcw_effect_cvars(c.cvars(), on);
  CHECK(on.glows == 1 && on.shadows == 1 && on.particles && on.glows_reach == 1536);
  CHECK(cl::rtcw_case_ms(on, RtcwRelease::kSingle) == 1250);
  CHECK(cl::rtcw_case_ms(on, RtcwRelease::kMulti) == 2500);
  CHECK(cl::rtcw_mark_ms(on, RtcwRelease::kSingle) == 20000);
  CHECK(cl::rtcw_mark_ms(on, RtcwRelease::kMulti) == 10000);
  CHECK(on.streak_chance == 0.4f && on.streak_long == 160 && on.turn_rate == 0.1f && on.scenery);
  c.execute("cg_brassTime 600");
  c.execute("cg_marktime 0");
  c.execute("cg_coronas 7");
  c.execute("cg_wolfparticles 0");
  CHECK(on.particles_reach == 1024 && on.particles_thin == 0 && on.blink_ms == 100);
  c.execute("cg_particleDist 300");
  c.execute("cg_particleLOD 4");
  c.execute("cg_blinktime 250");
  CHECK(on.particles_reach == 300 && on.particles_thin == 4 && on.blink_ms == 250);
  CHECK(cl::rtcw_case_ms(on, RtcwRelease::kMulti) == 600);
  CHECK(cl::rtcw_mark_ms(on, RtcwRelease::kSingle) == 0);
  CHECK(on.glows == 2 && !on.particles);
}

}  // namespace
