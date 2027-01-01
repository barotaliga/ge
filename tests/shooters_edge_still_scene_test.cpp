// The player stood still for a hub's Settings page (client/tv/still_scene.hpp): a place for every
// game with a player, the player himself as the page's own bar and hand read him, and another
// map's place off the map.
//
// ge:summary Tests of the Settings page's still scene: its places, each game's player, any map
// ge:keywords still-scene settings preview still_state still_place still_player
// ge:skill net testing
#include <algorithm>
#include <set>
#include <string>

#include "check.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/tv/still_scene.hpp"

namespace cl = shooters_edge::client;

TEST(each_game_with_a_still_player_has_a_place_and_shows_him_whole) {
  for (const cl::ClientModule* m : cl::client_modules()) {
    if (m->still_player == nullptr) continue;
    const std::vector<cl::StillPlace> places = cl::still_places(m->id);
    CHECK_MSG(!places.empty(), std::string(m->id));
    if (places.empty()) continue;
    const cl::DemoState s = cl::still_state(places[0], cl::adapter_of(m->id));
    CHECK_MSG(cl::still_has_player(s), std::string(m->id));
    CHECK(s.eye.x == places[0].eye[0] && s.angles.y == places[0].yaw && s.map == places[0].map);
    CHECK(!s.eye_unset && !s.intermission);
    CHECK_MSG(cl::demo_status(s, 1).health == 87, std::string(m->id));
  }
}

TEST(a_place_is_named_once_and_a_game_with_none_has_nobody) {
  std::set<std::string> seen;
  for (const cl::StillPlace& p : cl::all_still_places())
    CHECK_MSG(seen.insert(std::string(p.game) + "/" + std::string(p.map)).second,
              std::string(p.map));
  CHECK(cl::still_places("no such game").empty());
  CHECK(!cl::still_has_player(cl::DemoState{}));
}

TEST(the_preview_s_files_are_the_map_and_the_player_and_no_sound) {
  for (const cl::ClientModule* m : cl::client_modules()) {
    const cl::GameAdapter& game = cl::adapter_of(m->id);
    const std::vector<std::string> files = cl::still_files(game, "somewhere");
    CHECK_MSG(std::ranges::find(files, "maps/somewhere.bsp") != files.end(), std::string(m->id));
    CHECK(std::ranges::none_of(files, [](const auto& f) { return f.starts_with("sound/"); }));
    if (m->still_player != nullptr && game.page_files != nullptr)
      CHECK_MSG(files.size() > game.game->held_weapons.size() + 1, std::string(m->id));
  }
}

TEST(a_map_with_no_row_is_seen_from_its_own_still_s_spot) {
  ge::bsp::Map map;
  const cl::StillPlace p = cl::still_place("q1", "somewhere", map);
  CHECK(p.game == "q1" && p.map == "somewhere");
}

TEST(a_row_that_names_a_start_stands_where_the_map_puts_a_player) {
  ge::bsp::Map map;
  ge::bsp::Entity other, start;
  other.pairs = {{"classname", "info_intermission"}, {"origin", "7 7 7"}};
  start.pairs = {{"classname", "info_player_start"}, {"origin", "10 20 30"}, {"angle", "45"}};
  map.entities = {other, start};
  const cl::StillPlace p = cl::still_place("q1", "e1m1", map);
  CHECK(p.start == "info_player_start");
  CHECK(p.eye[0] == 10 && p.eye[1] == 20 && p.eye[2] > 30 && p.yaw == 45);
}
