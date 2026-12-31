// The night scope's view (rtcw_night.hpp).
//
// ge:summary The night scope's fog pushed out and its figures' light
// ge:keywords rtcw rtcw_night night-scope snooperscope fog ambient
// ge:skill render classic
// ge:test tests/rtcw_night_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_night.hpp"

#include <algorithm>

#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {

namespace ba = ge::bsp::app;
namespace gc = ge::classic;

bool rtcw_sees_by_night(gc::RtcwRelease release, int32_t weapon, int32_t health) {
  if (release == gc::RtcwRelease::kMulti) return weapon == gc::kRtcwMpWeaponSnooperscope;
  return weapon == gc::kRtcwWeaponSnooperscope && health > 0;
}

void rtcw_night_fog(ba::FrameFog& fog) {
  constexpr float kFurther = 1000;
  for (ba::DistanceFog* f : {&fog.air, &fog.sky, &fog.scene.fog}) {
    if (f->form != ba::FogForm::linear) continue;
    f->start = f->end;
    f->end += kFurther;
  }
}

void rtcw_night_light(ba::EntityLight& light) {
  std::ranges::fill(light.ambient, float{kRtcwNightLight});
  std::ranges::fill(light.ambient_bytes, kRtcwNightLight);
}

}  // namespace shooters_edge::client
