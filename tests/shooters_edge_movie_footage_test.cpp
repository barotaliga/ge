// games/shooters_edge/client/movie/movie_reel.hpp's `read_footage`: a scripted match read through
// for a film: its map and length, every player's name and place over time, one who dies gone for as
// long as he is dead and back where he comes back, a slot nobody holds left out; a file that is not
// there refused; a rocket of the match followed from shot to hit.
//
// ge:summary Test: a recording's players, places and lives read for a film's cameras
// ge:keywords test movie footage read_footage players lives respawn recording
// ge:skill shooter replay testing
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/movie/movie_reel.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q1/client/qw_adapter.hpp"
#include "vfs/search.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;

namespace {

cl::MatchScript match() {
  cl::MatchScript m;
  m.map = "tower";
  m.frames = 200;  // 10 s at 20 frames a second
  for (int p = 0; p < 2; p++) {
    cl::MatchPlayer pl;
    pl.name = p == 0 ? "ann" : "bo";
    for (int i = 0; i < m.frames; i++) {
      const bool again = p == 1 && i >= 120;  // bo comes back far away
      pl.origins.push_back({again ? 2000.0f : static_cast<float>(p * 300 + i * 2), 0, 24});
      pl.health.push_back(p == 1 && i >= 100 && i < 120 ? 0 : 100);
      pl.frags.push_back(0);
    }
    pl.weapon = {1};
    pl.armour = {0};
    m.players.push_back(pl);
  }
  cl::MatchPlayer nobody;
  nobody.origins = {{0, 0, 24}};
  nobody.health = {100};
  m.players.push_back(nobody);
  return m;
}

struct Folder {
  fs::path dir = fs::temp_directory_path() / "ge_movie_footage_test";
  Folder() {
    fs::remove_all(dir);
    fs::create_directories(dir);
  }
  ~Folder() {
    std::error_code ec;
    fs::remove_all(dir, ec);
  }
};

}  // namespace

TEST(a_match_gives_its_players_places_and_lives) {
  const Folder folder;
  const std::string file = (folder.dir / "match.mvd").string();
  const std::vector<uint8_t> bytes = cl::write_multiview_match(match());
  std::ofstream(file, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  const cl::SearchPath files;
  const cl::ReelGame game{.files = &files, .id = "qw", .adapter = &cl::qw_adapter()};
  ge::movie::Footage f;
  std::vector<int> slots;
  std::string error;
  const bool ok = cl::read_footage(game, file, f, slots, error);
  CHECK_MSG(ok, error);
  if (!ok) return;
  CHECK(f.map == "tower" && f.seconds > 9.5 && f.seconds < 10.5);
  std::vector<std::string> maps = {"maps/e1m7.bsp"};
  CHECK_MSG(cl::read_maps(game, file, maps, error), error);
  CHECK(cl::read_maps(game, file, maps, error));  // each once
  CHECK(maps == (std::vector<std::string>{"maps/e1m7.bsp", "maps/tower.bsp"}));
  CHECK(f.players.size() == 2 && slots == (std::vector<int>{0, 1}));
  CHECK(f.players[0].name == "ann" && f.players[1].name == "bo");
  const ge::movie::Taken early = ge::movie::taken_at(f.players[0], 2.0);
  CHECK(early.there && std::fabs(early.pos.x - 80) < 6 && std::fabs(early.pos.y - 24) < 0.5);
  CHECK(!ge::movie::taken_at(f.players[1], 5.5).there);  // dead
  const ge::movie::Taken back = ge::movie::taken_at(f.players[1], 7.0);
  CHECK(back.there && std::fabs(back.pos.x - 2000) < 1);
}

TEST(what_happens_is_told_in_words) {
  const Folder folder;
  const std::string file = (folder.dir / "fight.mvd").string();
  const std::vector<uint8_t> bytes = cl::write_multiview_match(cl::highlight_match());
  std::ofstream(file, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  const cl::SearchPath files;
  const cl::ReelGame game{.files = &files, .id = "qw", .adapter = &cl::qw_adapter()};
  ge::movie::Footage f;
  std::vector<int> slots;
  std::string error;
  CHECK_MSG(cl::read_footage(game, file, f, slots, error), error);
  std::string all;
  double last = -1;
  for (const ge::movie::FootageEvent& e : f.events) {
    all += e.what + "\n";
    CHECK(e.at_s >= last && e.at_s <= f.seconds);
    last = e.at_s;
  }
  CHECK_MSG(f.events.size() >= 6, all);
  CHECK_MSG(all.find(" with a rocket") != std::string::npos, all);
  CHECK_MSG(all.find(" kills in ") != std::string::npos, all);
}

TEST(a_rocket_of_the_match_is_followed) {
  const Folder folder;
  const std::string file = (folder.dir / "rocket.mvd").string();
  const std::vector<uint8_t> bytes = cl::write_multiview_match(cl::highlight_match());
  std::ofstream(file, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()),
             static_cast<std::streamsize>(bytes.size()));
  const cl::SearchPath files;
  const cl::ReelGame game{.files = &files, .id = "qw", .adapter = &cl::qw_adapter()};
  ge::movie::Footage f;
  std::vector<int> slots;
  std::string error;
  CHECK_MSG(cl::read_footage(game, file, f, slots, error), error);
  CHECK(f.flights.size() >= 4);
  if (f.flights.empty()) return;
  const int by = f.flights[0].by;  // the watched player stands where the first leaves
  CHECK(by >= 0 && f.players[static_cast<size_t>(by)].name == "watched");
  for (const ge::movie::FootageFlight& one : f.flights) {
    CHECK(one.what == "rocket" && one.frames.size() >= 2);
    for (size_t i = 1; i < one.frames.size(); i++)
      CHECK(one.frames[i].at_s > one.frames[i - 1].at_s);
    const ge::movie::Vec3 a = one.frames.front().pos, b = one.frames.back().pos;
    CHECK(std::hypot(b.x - a.x, b.y - a.y, b.z - a.z) > 50);
  }
}

TEST(a_file_that_is_not_there_is_refused) {
  const cl::SearchPath files;
  const cl::ReelGame game{.files = &files, .id = "qw", .adapter = &cl::qw_adapter()};
  ge::movie::Footage f;
  std::vector<int> slots;
  std::string error;
  CHECK(!cl::read_footage(game, "/nowhere/match.mvd", f, slots, error) && !error.empty());
}
