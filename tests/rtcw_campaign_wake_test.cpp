// Characters that wait asleep until a level script wakes them (rtcw_campaign_host.hpp).
//
// ge:summary Test: a campaign script wakes a sleeping character once there is room, and uses things
// ge:keywords test rtcw cast alertentity wake asleep trigger-spawn relay campaign-frame
// ge:skill shooter testing
#include <vector>

#include "check.hpp"
#include "gen3/space.hpp"
#include "rtcw_campaign_crowd.hpp"

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using rtcw_crowd::Crowd;

namespace {

constexpr const char* kScript = R"(player
{
	trigger ambush
	{
		alertentity sleeper
		alertentity Karl
		alertentity bell
	}
}
hans
{
	spawn
	{
		trigger player ambush
	}
}
otto
{
	spawn
	{
		objectivemet 3
	}
}
)";

constexpr int32_t kAllIn = 200;  // the third character joins after the crowd's own frames

// Hans, awake; Otto and Karl asleep; a relay; and the player at `player`.
Crowd ambush(ge::shooter::Vec3f player) {
  const std::vector<sv::RtcwSpawnPairs> blocks = {
      {{"classname", "worldspawn"}},
      {{"classname", "ai_soldier"},
       {"ainame", "otto"},
       {"origin", "0 300 0"},
       {"spawnflags", "1"},
       {"targetname", "sleeper"}},
      {{"classname", "ai_soldier"}, {"ainame", "karl"}, {"origin", "0 600 0"}, {"spawnflags", "1"}},
      {{"classname", "ai_soldier"}, {"ainame", "hans"}, {"origin", "0 0 0"}},
      {{"classname", "target_relay"}, {"targetname", "bell"}, {"origin", "0 0 0"}},
      {{"classname", "info_player_start"}, {"origin", "200 0 0"}}};
  return Crowd(blocks, kScript, player);
}

const sv::RtcwCampaignCast& cast(const Crowd& w, size_t n) { return w.c.casts.at(n); }

}  // namespace

TEST(a_script_wakes_who_sleeps_and_uses_what_does_not) {
  Crowd w = ambush({200, 0, 0});
  w.run(kAllIn);
  for (const auto& f : w.c.faults) CHECK_MSG(false, f);
  for (size_t n : {size_t{0}, size_t{1}}) {
    CHECK(!cast(w, n).setup.inactive);
    CHECK(w.game.ents[static_cast<size_t>(cast(w, n).slot)].r.linked);
  }
  CHECK(w.c.mission.met == 4);  // otto heard his spawn
  CHECK(w.c.alerts.size() == 1);
  CHECK(w.game.sp[static_cast<size_t>(w.c.alerts.at(0).entity)].target_name == "bell");
  w.run(50);
  CHECK(w.c.cast_fresh[static_cast<size_t>(cast(w, 0).slot)]);
}

TEST(a_sleeper_waits_until_nobody_stands_where_it_appears) {
  Crowd w = ambush({10, 300, 0});
  w.game.ents[0].r.contents = gc::kRtcwBody;
  w.game.ents[0].r.linked = true;
  ge::gen3::space_link(*w.space, w.game.ents[0]);
  w.run(kAllIn);
  const auto otto = static_cast<size_t>(cast(w, 0).slot);
  CHECK(!cast(w, 1).setup.inactive);
  CHECK(cast(w, 0).setup.inactive);
  CHECK(w.c.waking[otto] && !w.game.ents[otto].r.linked && w.c.mission.met == 0);
  w.place(0, {200, 0, 0});
  ge::gen3::space_link(*w.space, w.game.ents[0]);
  w.run(50);
  CHECK(!cast(w, 0).setup.inactive && !w.c.waking[otto] && w.c.mission.met == 4);
  CHECK(w.game.ents[otto].r.linked);
}
