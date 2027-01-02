// The player a hub's Settings page shows on Wolfenstein's maps (client/rtcw_still_player.cpp): hurt
// a little, his machine pistol up and loaded, on a side only where the map is a match's.
//
// ge:summary Tests of Wolfenstein's still player on the hub's Settings page
// ge:keywords rtcw still_player still-scene rtcw_still_player settings preview
// ge:skill net testing
#include <string>

#include "check.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/tv/still_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"

namespace cl = shooters_edge::client;

TEST(a_soldier_of_a_match_and_of_the_campaign_holds_his_weapon_and_has_his_numbers) {
  for (const char* map : {"mp_village", "escape1"}) {
    const bool match = std::string(map).starts_with("mp_");
    const cl::DemoState s =
        cl::still_state({"rtcw", map, {}, {100, -20, 74.5F}, 5, 90}, cl::rtcw_adapter());
    CHECK_MSG(cl::still_has_player(s), std::string(map));
    CHECK(s.eye.x == 100 && s.eye.y == -20 && s.eye.z == 74.5F && s.angles.y == 90);
    CHECK(s.map == map);
    CHECK(cl::demo_status(s, 1).health == 87);
    const cl::RtcwDemoView* v = cl::rtcw_demo_view(s);
    CHECK(v != nullptr);
    if (v == nullptr) continue;
    CHECK(v->scene.hand.shown && v->scene.hand.weapon > 0 && !v->scene.hand.firing);
    CHECK((v->release == ge::classic::RtcwRelease::kMulti) == match);
    CHECK((v->match.texts != nullptr) == match);
    if (match) CHECK(v->match.texts->limit_minutes == 10);  // a minute of them gone
    CHECK(s.prints.empty());
  }
}
