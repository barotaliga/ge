// The night scope's view (shooters_edge/games/rtcw/client/rtcw_night.cpp).
//
// ge:summary Tests: who sees by the night scope, its fog further out, its figures bright
// ge:keywords rtcw rtcw_night night-scope snooperscope fog ambient test
// ge:skill testing
#include "shooters_edge/games/rtcw/client/rtcw_night.hpp"
#include "check.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace {

namespace ba = ge::bsp::app;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
using Release = gc::RtcwRelease;

}  // namespace

TEST(only_the_night_scope_sees_so_and_not_for_the_campaigns_dead) {
  CHECK(cl::rtcw_sees_by_night(Release::kSingle, gc::kRtcwWeaponSnooperscope, 100));
  CHECK(!cl::rtcw_sees_by_night(Release::kSingle, gc::kRtcwWeaponSnooperscope, 0));
  CHECK(!cl::rtcw_sees_by_night(Release::kSingle, gc::kRtcwWeaponSniperrifle, 100));
  CHECK(cl::rtcw_sees_by_night(Release::kMulti, gc::kRtcwMpWeaponSnooperscope, 0));
  CHECK(!cl::rtcw_sees_by_night(Release::kMulti, gc::kRtcwMpWeaponSniperrifle, 100));
}

TEST(fog_by_distance_begins_where_it_closed_and_fog_by_density_stays) {
  ba::FrameFog fog;
  fog.air = {.form = ba::FogForm::linear, .start = 200, .end = 3000};
  fog.sky = {.form = ba::FogForm::exponential, .density = 0.01f};
  cl::rtcw_night_fog(fog);
  CHECK(fog.air.start == 3000 && fog.air.end == 4000);
  CHECK(fog.sky.density == 0.01f && fog.sky.end == 0);
  CHECK(!fog.scene.fog.on());
}

TEST(a_figure_is_nearly_white_and_keeps_its_light_from_one_side) {
  ba::EntityLight light;
  light.ambient[0] = 10;
  light.directed[1] = 40;
  cl::rtcw_night_light(light);
  CHECK(light.ambient[0] == 245 && light.ambient[2] == 245 && light.ambient_bytes[1] == 245);
  CHECK(light.directed[1] == 40);
}
