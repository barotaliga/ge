// What drawn effects tell the playback (shooters_edge/rtcw/client/rtcw_effect_told.cpp): sounds
// taken once, the hums that stay, and how a ghost's touch darkens the view.
//
// ge:summary Drawn effects' sounds are taken once, hums stay, and a ghost's touch goes dark
// ge:summary and clears
// ge:keywords rtcw rtcw_effect_told effect-sound hum spirit view-dark rtcw_hud_dark test
// ge:skill testing
#include "shooters_edge/rtcw/client/rtcw_effect_told.hpp"
#include "check.hpp"
#include "shooters_edge/rtcw/hud/rtcw_hud.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;

TEST(rtcw_an_effects_sound_is_taken_once_and_a_hum_stays) {
  cl::RtcwEffectsTold& told = cl::rtcw_effects_told();
  told = {};
  for (int32_t n = 0; n < 40; ++n) told.hear({.name = "sound/world/block.wav", .entity = n});
  told.hurt({.whom = 0, .by = 9, .what = cl::RtcwEffectBlow::kSpirit});
  told.hums = {{.name = "sound/zombie/attack/spirit_loop.wav", .cause = 3}};
  told.hums_ms = 500;
  told.dark_ms = 500;
  const cl::RtcwEffectsTold first = cl::rtcw_take_effects_told();
  CHECK(first.sounds.size() == cl::RtcwEffectsTold::kMostSounds);
  CHECK(!first.sounds.empty() && first.sounds.back().entity == 39);
  CHECK(first.hurts.size() == 1 && first.hurts.front().by == 9);
  CHECK(first.hums.size() == 1 && first.dark_ms == 500);
  const cl::RtcwEffectsTold next = cl::rtcw_take_effects_told();
  CHECK(next.sounds.empty() && next.hurts.empty() && next.dark_ms == -1);
  CHECK(next.hums.size() == 1 && next.hums_ms == 500);
  told = {};
}

TEST(rtcw_a_ghosts_touch_goes_black_and_clears) {
  hud::RtcwHudMemory m;
  CHECK(hud::rtcw_hud_dark(m, 1000) == 0);
  m.dark_since = 1000;
  CHECK(hud::rtcw_hud_dark(m, 1050) == 0);
  CHECK(hud::rtcw_hud_dark(m, 1100) == 1 && hud::rtcw_hud_dark(m, 1500) == 1);
  CHECK(hud::rtcw_hud_dark(m, 2500) == 0.5F);
  CHECK(hud::rtcw_hud_dark(m, 3500) == 0);
  // Touched again while it clears: no lighter than it was till it is black again.
  m.dark_from = hud::rtcw_hud_dark(m, 2500);
  m.dark_since = 2500;
  CHECK(hud::rtcw_hud_dark(m, 2550) == 0.5F && hud::rtcw_hud_dark(m, 2600) == 1);
}

}  // namespace
