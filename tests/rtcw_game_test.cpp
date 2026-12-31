// Tests: Return to Castle Wolfenstein's game state on the server (games/shooters_edge/games/rtcw/
// server/rtcw_game.hpp): a level begun holds a slot for every entity and player, and single
// player's half only in single player.
//
// ge:summary Tests of Return to Castle Wolfenstein's game state: a level begun in each game type
// ge:keywords test rtcw rtcw-game rtcw_game_begin sp-entity clients
// ge:skill testing shooter
// ge:test tests/rtcw_game_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"
#include "check.hpp"

namespace sv = shooters_edge::server;
namespace gc = ge::classic;

namespace {

TEST(a_single_player_level_begins_with_every_slot_and_its_half_of_each_entity) {
  sv::RtcwGame g;
  g.level_time = 500;
  g.sp.resize(3);
  sv::rtcw_game_begin(g, gc::kRtcwGameSingle, 2);
  CHECK(g.single() && g.skill == 2);
  CHECK(g.level_time == 0 && g.previous_time == 0 && g.start_time == 0);
  CHECK(g.ents.size() == size_t(gc::kRtcwMaxEntities));
  CHECK(g.clients.size() == size_t(sv::kRtcwGameClients));
  CHECK(g.sp.size() == g.ents.size());
  CHECK(g.sp[10].number == -1);  // nothing spawned yet
  CHECK(g.space == nullptr);
}

TEST(a_multiplayer_level_has_room_for_every_entity_of_the_map) {
  sv::RtcwGame g;
  sv::rtcw_game_begin(g, 5, 0);
  CHECK(!g.single());
  CHECK(g.sp.size() == g.ents.size());
  CHECK(g.ents.size() == size_t(gc::kRtcwMaxEntities));
}

}  // namespace
