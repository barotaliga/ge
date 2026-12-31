// The held guns' lasting sounds (games/rtcw/client/rtcw_gun_voices.hpp): a flamethrower hisses
// while it is held, roars while it burns and a little after; the venom's barrels are heard as they
// start and stop; the tesla zaps a few times a second.
//
// ge:summary Test: flamethrower hiss, jet and roar, venom winding up and down, tesla zaps
// ge:keywords test rtcw rtcw_gun_voices flamethrower venom tesla loop zap spin
// ge:skill audio testing
#include <algorithm>
#include <string>
#include <string_view>

#include "check.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_gun_voices.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_fire.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;

struct Hand {
  gc::RtcwEntityState told;
  cl::RtcwGunHolder gun{.at = {0, 0, 50}, .body = true};
  cl::RtcwGunVoices voices;
  ge::core::Rng dice = ge::core::make_rng(5);
  int32_t now = 1000;

  explicit Hand(int32_t weapon) {
    gun.weapon = weapon;
    told.number = 3;
  }
  void step(bool fires, float turn = 0) {
    now += 50;
    told.flags = fires ? gc::kRtcwFlagBurns : 0;
    gun.told = &told;
    gun.angles[1] += turn;
    cl::step_rtcw_gun_voices(voices, {&gun, 1}, now, dice);
  }
  const cl::RtcwGunLoop* loop(std::string_view part) const {
    for (const cl::RtcwGunLoop& l : voices.loops)
      if (l.file.find(part) != std::string_view::npos) return &l;
    return nullptr;
  }
};

}  // namespace

TEST(rtcw_a_flamethrower_hisses_then_roars_and_dies_out) {
  Hand h(gc::kRtcwWeaponFlamethrower);
  h.step(false);
  h.step(false);
  CHECK(h.voices.loops.size() == 1);
  CHECK(h.loop("fl_blow") != nullptr && h.loop("fl_blow")->volume < 0.2f);
  h.step(true);
  CHECK(h.voices.loops.size() == 3);
  CHECK(h.loop("fl_stream") != nullptr);
  CHECK(h.loop("fl_fire") != nullptr && h.loop("fl_fire")->at[0] == 250);
  h.step(true, 5);
  CHECK(h.loop("fl_blow") != nullptr && h.loop("fl_blow")->volume == 1);
  h.step(false);
  CHECK(h.loop("fl_fire") != nullptr && h.loop("fl_stream") == nullptr);
  for (int n = 0; n < 20; ++n) h.step(false);
  CHECK(h.voices.loops.size() == 1);
}

TEST(rtcw_the_venom_winds_up_and_down_once_each) {
  Hand h(gc::kRtcwWeaponVenom);
  int up = 0, down = 0;
  for (int n = 0; n < 40; ++n) {
    h.step(n >= 10 && n < 30);
    for (const cl::RtcwGunCue& c : h.voices.cues) {
      up += c.name.find("venomsu") != std::string_view::npos;
      down += c.name.find("venomsd") != std::string_view::npos;
      CHECK(c.entity == 3);
    }
  }
  CHECK(up == 1 && down == 1);
}

TEST(rtcw_the_tesla_zaps_three_to_five_times_a_second) {
  Hand h(gc::kRtcwWeaponTesla);
  size_t cues = 0;
  for (int n = 0; n < 60; ++n) {
    h.step(true);
    cues += h.voices.cues.size();
  }
  CHECK_MSG(cues / 2 >= 7 && cues / 2 <= 15, std::to_string(cues));
}
