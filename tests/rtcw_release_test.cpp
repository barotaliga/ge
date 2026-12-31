// Tests: Return to Castle Wolfenstein's releases
// (games/shooters_edge/games/rtcw/defs/rtcw_release.hpp). The two programs speak different
// protocols and record demos named by them; the maps carry version 47; each program loads the base
// pack and its own packs and never the other's; a multiplayer server plays the four team games as
// asked and the objective game for anything else.
//
// ge:summary Tests of Return to Castle Wolfenstein's releases: protocols, demos, map version,
// ge:summary packs, game types
// ge:keywords rtcw wolfenstein release protocol demo-extension map-version packs game-types
// ge:skill classic testing
// test-links: ge_classic
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "check.hpp"

using namespace ge::classic;

TEST(rtcw_releases_speak_their_own_protocols) {
  CHECK(rtcw_protocol(RtcwRelease::kSingle) == 49);
  CHECK(rtcw_protocol(RtcwRelease::kMulti) == 60);
  CHECK(rtcw_demo_extension(RtcwRelease::kSingle) == "dm_49");
  CHECK(rtcw_demo_extension(RtcwRelease::kMulti) == "dm_60");
  CHECK(kRtcwMapVersion == 47);
  CHECK(kRtcwBaseFolder == "main");
}

TEST(rtcw_each_release_loads_its_packs) {
  for (auto r : {RtcwRelease::kSingle, RtcwRelease::kMulti})
    CHECK(rtcw_release_loads(r, "pak0.pk3"));
  CHECK(rtcw_release_loads(RtcwRelease::kSingle, "sp_pak1.pk3"));
  CHECK(rtcw_release_loads(RtcwRelease::kSingle, "sp_pak2.pk3"));
  CHECK(!rtcw_release_loads(RtcwRelease::kSingle, "mp_pak0.pk3"));
  CHECK(rtcw_release_loads(RtcwRelease::kMulti, "mp_pak0.pk3"));
  CHECK(rtcw_release_loads(RtcwRelease::kMulti, "mp_pak2.pk3"));
  CHECK(!rtcw_release_loads(RtcwRelease::kMulti, "sp_pak1.pk3"));
  CHECK(rtcw_release_loads(RtcwRelease::kMulti, "zz_mymap.pk3"));
}

TEST(rtcw_multiplayer_plays_the_team_games) {
  for (int32_t t = kRtcwGameObjective; t <= kRtcwGameCaptureHold; ++t)
    CHECK(rtcw_multi_game_type(t) == t);
  for (int32_t t : {-1, 0, 1, int(kRtcwGameSingle), 3, 4, 9, 100})
    CHECK(rtcw_multi_game_type(t) == kRtcwGameObjective);
}
