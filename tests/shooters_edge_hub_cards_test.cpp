// games/shooters_edge/hub/cards.hpp: the game half of the hub's match cards. A record names its
// classic game by its `*game` key (none when it names none or one not known; a browsed server's is
// the home game's, whose masters list it); a map's still is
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
#include "hub/browse.hpp"

namespace sh = shooters_edge::hub;

namespace {

ge::brush::Entity entity(std::vector<std::pair<std::string, std::string>> pairs) {
  ge::brush::Entity e;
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

// A community server says its mod and its map and never the game: its record is Quake's all the
// same, whatever it sends more of than a record keeps, and one that names its game keeps that.
TEST(a_browsed_server_is_of_the_home_game) {
  const ge::net::ServerQuery q = sh::hub_browse_query();
  if (q.read_status == nullptr) return;  // a build whose home game has no browse
  const auto game = [&](const std::string& keys) {
    const std::string a = std::string("\xff\xff\xff\xffn", 5) + keys + "\n";
    ge::net::ServerInfo info;
    if (!q.read_status(reinterpret_cast<const uint8_t*>(a.data()), a.size(), info))
      return std::string("refused");
    return sh::hub_game_of(ge::hub::status_of(info));
  };
  CHECK(game("\\hostname\\cup duel\\*gamedir\\ktx\\map\\dm4\\maxclients\\2") == "q1");
  std::string many = "\\hostname\\long\\map\\dm3";
  for (int i = 0; i < 40; ++i) many += "\\k" + std::to_string(i) + "\\1";
  CHECK(game(many) == "q1");
  CHECK(game("\\hostname\\ours\\map\\q2dm1\\*game\\q2") == "q2");
  CHECK(game("\\hostname\\odd\\map\\dm2\\*game\\../q9") == "q1");
}

TEST(still_view_prefers_the_intermission_spot) {
  ge::brush::Map m;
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
  ge::brush::Map q2;
  q2.entities.push_back(entity(
      {{"classname", "info_player_intermission"}, {"origin", "5 6 7"}, {"angles", "20 270 0"}}));
  v = sh::still_view(q2);
  CHECK(v.from == "info_player_intermission" && v.pitch == 20 && v.yaw == 270 && v.origin[2] == 7);
  CHECK(sh::still_view(ge::brush::Map{}).from.empty());
}

TEST(of_a_map_s_spots_for_each_side_s_win_the_plain_one_is_the_still_s) {
  ge::brush::Map m;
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
  ge::brush::Map m;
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
