// The window's place names (games/shooters_edge/client/chat/place_names.hpp): places added where
// the player stands, removed nearest first, saved under the game folder in the shared format and
// read back by name and when the map starts; the same map again keeps unsaved edits; a name that
// would leave the folder refused; no game, no adding; a place reaches loc_dist (500 units in every
// classic game); Quake II's `$loc_here` and `$loc_there`; a file in any letter case; `%l` in chat;
// the view watched answers where the player stands and looks, nothing played none.
//
// ge:summary Tests the window's place names: added, removed, saved, read at map start
// ge:keywords test shooters-edge place-names addloc saveloc loadloc removeloc map_started loc_dist
// ge:keywords loc_here loc_there place-macros
// ge:skill shooter console testing
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

#include "bsp/read.hpp"
#include "bsp/survey.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/chat/place_seen.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/world/face_hit.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "shooters_edge/games/q2/client/q2_adapter.hpp"
#include "temp_dir.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

namespace {

std::string read_all(const fs::path& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()};
}

}  // namespace

TEST(places_are_made_in_the_game_saved_and_read_when_the_map_starts) {
  const fs::path game = fs::temp_directory_path() / "ge_se_place_names";
  ge::test::clear_dir(game);
  ge::console::Console con;
  cl::PlaceNames p;
  p.game_dir = game;
  cl::SearchPath files;
  bool playing = false;
  ge::shooter::Vec3f here{0, 0, 0};
  cl::add_place_commands(con, p, cl::qw_adapter(), files, [&](ge::shooter::Vec3f& at) {
    at = here;
    return playing;
  });
  cl::map_started(p, cl::qw_adapter(), files, "dm2");
  con.execute("addloc quad");
  CHECK(p.locs.points.empty());  // no game playing
  playing = true;
  here = {100, 200, 24};
  con.execute("addloc quad");
  here = {-50, 0, 24};
  con.execute("locations_add \"$loc_name_ra room\"");
  CHECK(p.locs.points.size() == 2);
  con.execute("saveloc dm2");
  CHECK_MSG(read_all(game / "locs" / "dm2.loc") ==
                " 800 1600  192 quad\n-400    0  192 $loc_name_ra room\n",
            read_all(game / "locs" / "dm2.loc"));
  con.execute("saveloc ../x");
  CHECK(!fs::exists(game / "x.loc"));
  // The nearest goes.
  here = {90, 190, 24};
  con.execute("removeloc");
  CHECK(p.locs.points.size() == 1 && p.locs.points[0].name == "ra room");
  // The same map again keeps the edit; another map and back reads the saved file.
  cl::map_started(p, cl::qw_adapter(), files, "dm2");
  CHECK(p.locs.points.size() == 1);
  cl::map_started(p, cl::qw_adapter(), files, "dm4");
  CHECK(p.locs.points.empty());
  cl::map_started(p, cl::qw_adapter(), files, "dm2");
  CHECK(p.locs.points.size() == 2);
  con.execute("clearlocs");
  CHECK(p.locs.points.empty());
  con.execute("loadloc dm2");
  CHECK(p.locs.points.size() == 2);
  // tp_loadlocs 0: nothing read at a map's start.
  con.execute("tp_loadlocs 0");
  cl::map_started(p, cl::qw_adapter(), files, "dm4");
  cl::map_started(p, cl::qw_adapter(), files, "dm2");
  CHECK(p.locs.points.empty());
}

TEST(q2_s_loc_sub_commands_edit_the_same_places) {
  const fs::path game = fs::temp_directory_path() / "ge_se_place_names_two";
  ge::test::clear_dir(game);
  ge::console::Console con;
  cl::PlaceNames p;
  p.game_dir = game;
  cl::SearchPath files;
  ge::shooter::Vec3f here{0, 0, 0};
  cl::add_place_commands(con, p, cl::q2_adapter(), files, [&](ge::shooter::Vec3f& at) {
    at = here;
    return true;
  });
  cl::map_started(p, cl::q2_adapter(), files, "q2dm1");
  con.execute("loc add red armor");
  CHECK(p.locs.points.size() == 1 && p.locs.points[0].raw == "red armor");
  here = {10, 0, 0};
  con.execute("loc set mega health");
  CHECK(p.locs.points.size() == 1 && p.locs.points[0].raw == "mega health");
  con.execute("loc save");
  CHECK(fs::exists(game / "locs" / "q2dm1.loc"));
  // A place reaches 500 units in this game: farther off, there is none to rename or remove.
  CHECK(p.range != nullptr && p.range->value == "500");
  here = {600, 0, 0};
  con.execute("loc set far away");
  con.execute("loc del");
  CHECK(p.locs.points.size() == 1 && p.locs.points[0].raw == "mega health");
  con.execute("loc_dist 0");
  con.execute("loc del");
  CHECK(p.locs.points.empty());
}

TEST(a_classic_place_reaches_500_units_too) {
  ge::console::Console con;
  cl::PlaceNames p;
  p.game_dir = fs::temp_directory_path() / "ge_se_place_names_three";
  cl::SearchPath files;
  cl::add_place_commands(con, p, cl::qw_adapter(), files, [](ge::shooter::Vec3f& at) {
    at = {9000, 0, 0};
    return true;
  });
  CHECK(p.range != nullptr && p.range->value == "500");
  p.locs.points.push_back({.name = "start", .at = {0, 0, 0}, .raw = "start"});
  con.execute("removeloc");
  CHECK(p.locs.points.size() == 1);  // too far off
  con.execute("loc_dist 0");
  con.execute("removeloc");
  CHECK(p.locs.points.empty());
}

TEST(q2_s_macros_name_where_the_player_is_and_looks) {
  ge::console::Console con;
  cl::PlaceNames p;
  p.game_dir = fs::temp_directory_path() / "ge_se_place_names_four";
  cl::SearchPath files;
  bool playing = false;
  ge::shooter::Vec3f here{0, 0, 0}, looked{0, 0, 0};
  cl::add_place_commands(con, p, cl::q2_adapter(), files, [&](ge::shooter::Vec3f& at) {
    at = here;
    return playing;
  });
  p.looked_at = [&](ge::shooter::Vec3f& at) {
    at = looked;
    return playing;
  };
  p.locs.points.push_back({.name = "red armor", .at = {0, 0, 0}, .raw = "red armor"});
  p.locs.points.push_back({.name = "quad", .at = {2000, 0, 0}, .raw = "quad"});
  CHECK(con.expand_text("at $loc_here") == "at unknown");  // no game
  playing = true;
  looked = {1900, 0, 0};
  CHECK(con.expand_text("at $loc_here, see ${loc_there}") == "at red armor, see quad");
  here = {1000, 0, 0};  // past loc_dist from both
  CHECK(con.expand_text("$loc_here") == "unknown");
}

TEST(the_first_game_has_the_place_macros_too) {
  ge::console::Console con;
  cl::PlaceNames p;
  cl::SearchPath files;
  cl::add_place_commands(con, p, cl::qw_adapter(), files, [](ge::shooter::Vec3f& at) {
    at = {0, 0, 0};
    return true;
  });
  CHECK(con.expand_text("$loc_here") == "unknown");  // no point read yet
}

TEST(a_loc_file_is_found_whatever_its_letter_case) {
  const fs::path game = fs::temp_directory_path() / "ge_se_place_names_five";
  ge::test::clear_dir(game);
  fs::create_directories(game / "LOCS");
  std::ofstream(game / "LOCS" / "DM6.Loc") << "0 0 0 tower\n";
  ge::console::Console con;
  cl::PlaceNames p;
  p.game_dir = game;
  cl::SearchPath files;
  cl::add_place_commands(con, p, cl::qw_adapter(), files, [](ge::shooter::Vec3f& at) {
    at = {0, 0, 0};
    return true;
  });
  cl::map_started(p, cl::qw_adapter(), files, "dm6");
  CHECK(p.locs.points.size() == 1 && p.locs.points[0].name == "tower");
  ge::test::clear_dir(game);
}

TEST(a_chat_line_s_percent_l_becomes_the_place_the_player_is_in) {
  ge::console::Console con;
  cl::PlaceNames p;
  cl::SearchPath files;
  bool playing = true;
  ge::shooter::Vec3f here{10, 0, 0};
  cl::add_place_commands(con, p, cl::qw_adapter(), files, [&](ge::shooter::Vec3f& at) {
    at = here;
    return playing;
  });
  p.locs.points.push_back({.name = "ra room", .at = {0, 0, 0}, .raw = "ra room"});
  CHECK(cl::fill_place_codes(p, "safe %l, 100%") == "safe ra room, 100%");
  here = {4000, 0, 0};
  CHECK(cl::fill_place_codes(p, "help %l") == "help someplace");
  playing = false;
  CHECK(cl::fill_place_codes(p, "%l%l") == "someplacesomeplace");
}

TEST(loc_trace_passes_over_a_place_behind_a_wall) {
  ge::console::Console con;
  cl::PlaceNames p;
  cl::SearchPath files;
  cl::add_place_commands(con, p, cl::qw_adapter(), files, [](ge::shooter::Vec3f& at) {
    at = {0, 0, 0};
    return true;
  });
  p.clear_line = [](ge::shooter::Vec3f, ge::shooter::Vec3f to) { return to.x > 50; };
  p.locs.points.push_back({.name = "other side", .at = {20, 0, 0}, .raw = "other side"});
  p.locs.points.push_back({.name = "this side", .at = {200, 0, 0}, .raw = "this side"});
  CHECK(p.trace != nullptr && p.trace->value == "0");
  CHECK(cl::fill_place_codes(p, "%l") == "other side");
  con.execute("loc_trace 1");
  CHECK(cl::fill_place_codes(p, "%l") == "this side");
}

TEST(the_view_watched_answers_where_the_player_stands_and_looks) {
  ge::console::Console con;
  cl::PlaceNames p;
  cl::Listen listen;
  cl::PlaceSeen seen;
  cl::SearchPath files;
  cl::add_place_queries(con, p, listen, seen, cl::qw_adapter(), files);
  ge::shooter::Vec3f at{1, 2, 3};
  CHECK(!p.looked_at(at));                      // nothing watched, no game played
  CHECK(p.clear_line({0, 0, 0}, {100, 0, 0}));  // no map: nothing in the way
  seen.on = true;
  seen.at = {10, 20, 30};
  seen.angles = {0, 90, 0};  // looking along +y, no map read
  CHECK(p.looked_at(at));
  CHECK_MSG(at.x > 9.99f && at.x < 10.01f && at.y > cl::kLookReach + 19 &&
                at.y < cl::kLookReach + 21 && at.z == 30,
            std::to_string(at.x) + " " + std::to_string(at.y) + " " + std::to_string(at.z));
}

TEST(cl_surface_names_the_texture_straight_ahead) {
  for (const ge::bsp::Family fam : {ge::bsp::Family::v29, ge::bsp::Family::v38}) {
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), fam, &bytes, &error), error);
    ge::bsp::Map m;
    CHECK_MSG(ge::bsp::read_bsp(bytes, &m, &error), error);
    // In the hall (0..512, 0..384, 0..256): down to its floor, across to its east wall.
    const std::string floor = cl::surface_ahead(m, {256, 100, 100}, {256, 100, 0});
    CHECK_MSG(floor == "flagstone 0" || floor == "fixture/flagstone 0", floor);  // 38: a path
    const std::string wall = cl::surface_ahead(m, {256, 100, 100}, {512, 100, 100});
    CHECK_MSG(wall == "brick 0" || wall == "fixture/brick 0", wall);
    CHECK(cl::surface_ahead(m, {256, 100, 100}, {300, 100, 100}) == " 0");  // nothing near
  }
}

TEST(loc_draw_stands_a_marker_at_each_place_within_reach) {
  ge::console::Console con;
  cl::PlaceNames p;
  cl::SearchPath files;
  bool playing = true;
  cl::add_place_commands(con, p, cl::qw_adapter(), files, [&playing](ge::shooter::Vec3f& at) {
    at = {0, 0, 0};
    return playing;
  });
  p.locs.points.push_back({.name = "near", .at = {100, 0, 0}, .raw = "near"});
  p.locs.points.push_back({.name = "far", .at = {400, 0, 0}, .raw = "far"});
  p.locs.points.push_back({.name = "out", .at = {900, 0, 0}, .raw = "out"});  // past loc_dist 500
  std::vector<cl::PlaceMarker> marks;
  CHECK(p.draw != nullptr && p.draw->value == "0" && !cl::place_markers(p, 0, marks));
  con.execute("loc_draw 1");
  const double quarter = 3.14159265358979 / 20;  // a quarter of the 0.63 s swing: the bob's top
  CHECK(cl::place_markers(p, quarter, marks) && marks.size() == 2);
  CHECK(marks[0].nearest && !marks[1].nearest);
  CHECK_MSG(marks[0].at.z > 9.99f && marks[0].at.z < 10.01f && marks[0].light.z == 0,
            std::to_string(marks[0].at.z));
  CHECK(marks[1].at.x == 400 && marks[1].at.z == 0);
  con.execute("loc_dist 0");  // no limit
  CHECK(cl::place_markers(p, 0, marks) && marks.size() == 3);
  playing = false;
  CHECK(!cl::place_markers(p, 0, marks) && marks.empty());
}

TEST(pruneloc_tidies_a_dense_place_file_on_a_real_map) {
  std::vector<uint8_t> bytes;
  std::string error;
  const ge::bsp::Fixture fixture = ge::bsp::sample_fixture();
  CHECK_MSG(ge::bsp::write_bsp(fixture, ge::bsp::Family::v29, &bytes, &error), error);
  ge::bsp::Map m;
  CHECK_MSG(ge::bsp::read_bsp(bytes, &m, &error), error);
  ge::console::Console con;
  cl::PlaceNames p;
  cl::SearchPath files;
  cl::add_place_commands(con, p, cl::qw_adapter(), files, [](ge::shooter::Vec3f& at) {
    at = {256, 192, 40};
    return true;
  });
  // Every room marked every 32 units at waist height, each point by its room's name.
  for (const ge::bsp::FixtureRoom& r : fixture.rooms)
    for (int y = r.min[1] + 16; y < r.max[1]; y += 32)
      for (int x = r.min[0] + 16; x < r.max[0]; x += 32)
        ge::classic::add_loc(p.locs, {float(x), float(y), float(r.min[2] + 40)}, r.name);
  con.execute("loc_dist 0");
  const std::vector<std::array<float, 3>> open = ge::bsp::open_spots(m, 32);
  std::vector<ge::shooter::Vec3f> spots;
  spots.reserve(open.size());
  for (const auto& o : open) spots.push_back({o[0], o[1], o[2]});
  p.spots = [&spots] { return spots; };
  std::vector<std::string> before;
  before.reserve(spots.size());
  for (const auto& s : spots) before.push_back(ge::classic::loc_name_at(p.locs, s));
  const size_t was = p.locs.points.size();
  con.execute("pruneloc");
  const size_t now = p.locs.points.size();
  CHECK_MSG(spots.size() > 1000 && was > 400 && now * 4 < was,
            std::to_string(spots.size()) + " spots, " + std::to_string(was) + " -> " +
                std::to_string(now));
  size_t moved = 0;
  for (size_t i = 0; i < spots.size(); ++i)
    moved += ge::classic::loc_name_at(p.locs, spots[i]) != before[i] ? 1 : 0;
  CHECK(moved == 0);
  std::printf("pruneloc on the fixture: %zu spots, %zu places -> %zu\n", spots.size(), was, now);
}

// The line on the screen: in an area the map marks, near a place of its file or its own, and
// nothing where neither is or nobody plays; the map drawn is read as it starts.
TEST(the_screen_says_which_place_the_player_stands_in) {
  ge::bsp::Map m;
  m.entities.push_back({{{"classname", "info_null"},
                         {"_place", "the vault"},
                         {"_place_mins", "0 0 0"},
                         {"_place_maxs", "64 64 64"}}});
  m.entities.push_back({{{"classname", "info_null"}, {"_place", "ra"}, {"origin", "400 0 0"}}});
  cl::PlaceNames p;
  cl::SearchPath files;
  cl::map_started(p, cl::qw_adapter(), files, "built", &m);
  CHECK(cl::place_line(p).empty());  // nobody plays
  ge::shooter::Vec3f here{32, 32, 24};
  bool playing = true;
  p.where = [&](ge::shooter::Vec3f& at) {
    at = here;
    return playing;
  };
  CHECK_MSG(cl::place_line(p) == "You are in the vault", cl::place_line(p));
  here = {380, 0, 24};
  CHECK_MSG(cl::place_line(p) == "You are near ra", cl::place_line(p));
  playing = false;
  CHECK(cl::place_line(p).empty());
}
