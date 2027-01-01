// games/shooters_edge/hub/cards.hpp: the game half of the hub's match cards. A record names its
// classic game by its `*game` key (none when it names none or one not known); a map's still is
// taken from its first intermission spot by its `mangle` (Quake) or `angles` (Quake II), else the
// first deathmatch spawn at the eye's height looking its `angle`, else the player's start, else
// the world's middle. A camera that names a target looks at it.
//
// ge:summary Test: the hub cards' game half (the record's game, the still's camera)
// ge:keywords test shooters-edge hub match-card still intermission mangle angles spawn game-of
// ge:skill net testing
#include "shooters_edge/hub/cards.hpp"

#include <cmath>
#include <cstring>

#include "check.hpp"

namespace cl = shooters_edge::client;
namespace sh = shooters_edge::hub;

namespace {

ge::bsp::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  ge::bsp::Entity e;
  e.pairs = std::move(pairs);
  return e;
}

}  // namespace

TEST(game_of_reads_the_records_key) {
  ge::net::Status s;
  CHECK(sh::hub_game_of(s).empty());  // none named: no game told, never Quake
  s.keys = {{"fraglimit", "20"}, {"*game", "q2"}};
  CHECK(sh::hub_game_of(s) == "q2");
  s.keys = {{"*game", "../q9"}};
  CHECK(sh::hub_game_of(s).empty());
}

TEST(still_view_prefers_the_intermission_spot) {
  ge::bsp::Map m;
  m.entities.push_back(entity({{"classname", "worldspawn"}}));
  m.entities.push_back(
      entity({{"classname", "info_player_deathmatch"}, {"origin", "10 20 30"}, {"angle", "90"}}));
  sh::StillView v = sh::still_view(m);
  CHECK(v.from == "info_player_deathmatch" && v.origin[2] == 52 && v.yaw == 90 && v.pitch == 0);
  m.entities.push_back(
      entity({{"classname", "info_intermission"}, {"origin", "1 2 3"}, {"mangle", "15 180 0"}}));
  m.entities.push_back(
      entity({{"classname", "info_intermission"}, {"origin", "7 7 7"}, {"mangle", "0 0 0"}}));
  v = sh::still_view(m);
  CHECK(v.from == "info_intermission" && v.origin[0] == 1 && v.origin[2] == 3);
  CHECK(v.pitch == 15 && v.yaw == 180);
  ge::bsp::Map q2;
  q2.entities.push_back(entity(
      {{"classname", "info_player_intermission"}, {"origin", "5 6 7"}, {"angles", "20 270 0"}}));
  v = sh::still_view(q2);
  CHECK(v.from == "info_player_intermission" && v.pitch == 20 && v.yaw == 270 && v.origin[2] == 7);
  CHECK(sh::still_view(ge::bsp::Map{}).from.empty());
}

TEST(a_spot_that_shows_nothing_has_the_spawns_behind_it) {
  ge::bsp::Map m;
  m.entities.push_back(entity({{"classname", "info_player_start"}, {"origin", "1 0 0"}}));
  m.entities.push_back(entity({{"classname", "info_player_deathmatch"}, {"origin", "2 0 0"}}));
  m.entities.push_back(entity({{"classname", "info_player_intermission"}, {"origin", "3 0 0"}}));
  m.entities.push_back(entity({{"classname", "item_health"}, {"origin", "4 0 0"}}));
  const std::vector<cl::StillView> v = cl::still_views(m);
  CHECK(v.size() == 3 + 3 * 3 + 2);
  CHECK(v[0].origin[0] == 3 && v[1].origin[0] == 2 && v[2].origin[0] == 1);
  CHECK(v[1].origin[2] == 22);
  // Then the same places turned round, then over what lies in the map.
  CHECK(v[3].origin[0] == 3 && v[3].yaw == 180);
  CHECK(v.back().origin[0] == 4 && v.back().from == "item_health");
  CHECK(!cl::still_views(ge::bsp::Map{}).empty());

  // An even dark wall is as good as black though every pixel has a little light; a dark hall with a
  // lamp in it is not.
  std::vector<uint8_t> picture(4 * 100, 12);
  CHECK(cl::still_lit(picture) < cl::kStillBlack);
  for (int i = 0; i < 4 * 5; i++) picture[size_t(i)] = 90;
  CHECK(cl::still_lit(picture) >= cl::kStillBlack);
  CHECK(cl::still_lit({}) == 0);
}

TEST(of_a_map_s_spots_for_each_side_s_win_the_plain_one_is_the_still_s) {
  ge::bsp::Map m;
  const auto spot = [&](const char* origin, const char* flags) {
    m.entities.push_back(entity(
        {{"classname", "info_player_intermission"}, {"origin", origin}, {"spawnflags", flags}}));
  };
  spot("1 0 0", "1");
  spot("2 0 0", "2");
  CHECK(sh::still_view(m).origin[0] == 1);  // none plain: the first
  spot("3 0 0", "0");
  CHECK(sh::still_view(m).origin[0] == 3);
}

TEST(a_camera_with_a_target_looks_at_it) {
  ge::bsp::Map m;
  m.entities.push_back(entity({{"classname", "info_player_intermission"},
                               {"origin", "0 0 100"},
                               {"angle", "45"},
                               {"target", "t10"}}));
  // The entity it names is not in the map: its own angle.
  sh::StillView v = sh::still_view(m);
  CHECK(v.yaw == 45 && v.pitch == 0);
  m.entities.push_back(
      entity({{"classname", "info_notnull"}, {"targetname", "t10"}, {"origin", "0 -100 0"}}));
  v = sh::still_view(m);
  CHECK(v.origin[2] == 100);
  CHECK(std::fabs(v.yaw + 90) < 1e-3f);
  CHECK(std::fabs(v.pitch - 45) < 1e-3f);  // down
}
