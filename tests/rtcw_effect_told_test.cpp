// What drawn effects tell the playback (shooters_edge/games/rtcw/client/rtcw_effect_told.cpp):
// sounds and hums into the shared box, the harm taken once, and how a ghost's touch darkens the
// view.
//
// ge:summary Drawn effects' sounds reach the shared box; a ghost's touch goes dark and clears
// ge:keywords rtcw rtcw_effect_told effect-sound hum spirit view-dark rtcw_hud_dark test
// ge:skill testing
#include "shooters_edge/games/rtcw/client/rtcw_effect_told.hpp"
#include <cmath>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/client/sound/drawn_sounds.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_loops_heard.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace hud = shooters_edge::hud;

TEST(rtcw_what_an_effect_sounds_like_goes_to_the_shared_box) {
  cl::drawn_sounds() = {};
  cl::rtcw_say(cl::RtcwEffectSound{.name = "sound/world/block.wav", .at = {1, 2, 3}, .entity = 9});
  const auto once = cl::drawn_sounds().take_once();
  CHECK(once.size() == 1 && once[0].entity == 9 && once[0].origin.y == 2);
  // Two that hum under one number are two hums, and one told again is one, as loud as told last.
  const cl::RtcwEffectHum spirit{.name = "sound/zombie/attack/spirit_loop.wav", .cause = 3};
  cl::RtcwEffectHum body{
      .name = "sound/world/firecrack1.wav", .of = cl::RtcwHummer::kBody, .cause = 3};
  cl::rtcw_say(spirit);
  cl::rtcw_say(body);
  body.loud = 0.25F;
  cl::rtcw_say(body);
  const auto hums = cl::drawn_sounds().take_hums();
  CHECK(hums.size() == 2 && hums[0].id != hums[1].id);
  // As loud beside the rest, and as far off, as everything that lasts.
  CHECK(!hums.empty() && std::abs(hums.back().volume - 0.25F * cl::kRtcwLoopLoudest) < 1e-6F);
  CHECK(!hums.empty() && std::abs(1000 / hums.back().attenuation - 1330) < 0.1F);
  // By the names the playback finds files under.
  CHECK(!hums.empty() && std::string_view(hums[0].name) == "zombie/attack/spirit_loop.wav");
}

TEST(rtcw_an_effects_harm_is_taken_once) {
  cl::RtcwEffectsTold& told = cl::rtcw_effects_told();
  told = {};
  for (int32_t n = 0; n < 40; ++n)
    told.hurt({.whom = 0, .by = n, .what = cl::RtcwEffectBlow::kSpirit});
  told.dark_ms = 500;
  const cl::RtcwEffectsTold first = cl::rtcw_take_effects_told();
  CHECK(first.hurts.size() == cl::RtcwEffectsTold::kMostHurts && first.hurts.front().by == 0);
  CHECK(first.dark_ms == 500);
  const cl::RtcwEffectsTold next = cl::rtcw_take_effects_told();
  CHECK(next.hurts.empty() && next.dark_ms == -1);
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
