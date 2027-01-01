// `secli demos find`, `fetch`, `play` and `sources`: recordings in a player's folder and at a hub
// of his, a stand-in on the loopback, found by who met, by map and by player; one at the hub
// fetched and the window's command for it; a demo whose map is not there said before it starts;
// and a question nothing fits answered with nothing.
//
// ge:summary Test: secli finds demos here and at a hub, fetches one, says what one needs to play
// ge:keywords test secli demos-find demos-fetch demos-play demos-sources versus map-missing
// ge:skill agent-interface replay testing
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "assets/sha256.hpp"
#include "check.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge_cli_demos_desk.hpp"

namespace fs = std::filesystem;
namespace sc = shooters_edge::client;

using shooters_edge::test::Desk;
using shooters_edge::test::Site;

namespace {

std::string match(const std::string& map) {
  const std::vector<uint8_t> b = sc::write_multiview_match(sc::highlight_match(map));
  return {b.begin(), b.end()};
}

}  // namespace

TEST(demos_are_found_by_what_they_are_here_and_at_a_source) {
  Site site;
  if (!site.open()) return;
  Desk d{"ge_secli_demos_find"};
  const std::string dm2 = match("dm2"), dm3 = match("dm3");
  const auto row = [](const char* id, const char* map, const char* a, const char* b,
                      const std::string& bytes) {
    return std::string(R"({"id":")") + id + R"(","kind":"demo","plays":"q1","map":")" + map +
           R"(","mode":"duel","start":903124800,"size":)" + std::to_string(bytes.size()) +
           R"(,"sha256":")" +
           ge::assets::sha256_hex(std::vector<uint8_t>(bytes.begin(), bytes.end())) +
           R"(","file":"/d/)" + id + R"(.mvd","players":[{"name":")" + a +
           R"(","score":12},{"name":")" + b + R"(","score":3}]})";
  };
  site.files["v1/demos"] = R"({"total":2,"page":1,"pages":1,"demos":[)" +
                           row("nine", "dm3", "9", "dr", dm3) + "," +
                           row("final", "dm2", "ann", "bo", dm2) + "]}";
  site.files["d/nine.mvd"] = dm3;
  site.files["d/final.mvd"] = dm2;
  std::ofstream(d.root / "q1" / "id1" / "mine.mvd", std::ios::binary) << dm3;
  fs::last_write_time(d.root / "q1" / "id1" / "mine.mvd",
                      fs::file_time_type::clock::now() - std::chrono::hours(24));

  // Nothing is asked of a source before there is one.
  CHECK_MSG(d.run({"demos", "find", "alpha"}) == 0, d.out);
  CHECK_MSG(d.number("found") == 1 && d.text("demos.0.map") == "dm3", d.out);
  CHECK(d.j["result.demos.0.here"].boolean && site.asked == 0);

  CHECK_MSG(d.run({"demos", "sources", "add", site.address(), "--game=quake"}) == 0, d.out);
  CHECK(d.run({"demos", "sources", "add", site.address(), "--game=quake"}) == 1);
  CHECK(d.run({"demos", "sources", "add", "nowhere at all", "--game=quake"}) == 2);
  CHECK_MSG(d.run({"demos", "sources"}) == 0 && d.text("sources.0.source") == site.address(),
            d.out);

  // Who met, by both names either way round.
  CHECK_MSG(d.run({"demos", "find", "9", "vs", "dr"}) == 0 && d.number("found") == 1, d.out);
  CHECK_MSG(d.text("demos.0.fits") == "both names", d.out);
  CHECK(!d.j["result.demos.0.here"].boolean);
  CHECK_MSG(d.run({"demos", "find", "bo vs ann"}) == 0 && d.number("found") == 1, d.out);
  CHECK_MSG(d.text("demos.0.fits") == "both names", d.out);
  CHECK_MSG(d.run({"demos", "find", "--map=dm3", "--player=dr"}) == 0 && d.number("found") == 1,
            d.out);
  // What is not there is not answered with what is.
  CHECK_MSG(d.run({"demos", "find", "9 vs ann"}) == 0 && d.number("found") == 0, d.out);
  CHECK_MSG(d.run({"demos", "find", "9 vs dr", "--here"}) == 0 && d.number("found") == 0, d.out);

  // The first of the last search, fetched and played.
  CHECK_MSG(d.run({"demos", "find", "9 vs dr"}) == 0, d.out);
  CHECK_MSG(d.run({"demos", "play", "1", "--dry-run"}) == 0, d.out);
  const std::string file = d.text("file");
  CHECK_MSG(fs::exists(file) && fs::file_size(file) == dm3.size(), d.out);
  CHECK_MSG(d.text("command").find("-playdemo") != std::string::npos, d.out);
  CHECK(d.text("demo.map") == "dm3");
  // It is here now, among his own.
  CHECK_MSG(d.run({"demos", "find", "alpha", "--here"}) == 0 && d.number("found") == 2, d.out);
  CHECK_MSG(d.run({"demos", "play", "2", "--dry-run"}) == 0, d.out);
  CHECK_MSG(d.number("demo.number") == 2 && d.text("demo.play") == "secli demos play 2", d.out);

  // A map the player has not: said, and started all the same only when told to.
  CHECK_MSG(d.run({"demos", "find", "ann vs bo"}) == 0, d.out);
  CHECK_MSG(d.run({"demos", "fetch", "1"}) == 0 && d.j["result.fetched"].boolean, d.out);
  CHECK_MSG(d.run({"demos", "play", "1", "--dry-run"}) == 1, d.out);
  CHECK_MSG(d.out.find("dm2") != std::string::npos, d.out);
  CHECK_MSG(d.run({"demos", "play", "1", "--dry-run", "--anyway"}) == 0, d.out);

  // A list of files names who met in their names alone.
  site.files["demo_filenames"] = "x9vsdr8.mvd\nx99vsdr.mvd\n";
  const std::string relay = "relay" + site.address().substr(3);
  CHECK_MSG(d.run({"demos", "find", "9 vs dr", "--source=" + relay}) == 0, d.out);
  CHECK_MSG(d.number("found") == 1 && d.text("demos.0.name").ends_with("x9vsdr8.mvd"), d.out);
  CHECK_MSG(
      d.text("demos.0.fits") == "within the file's name" && d.text("sources.0.source") == relay,
      d.out);

  CHECK_MSG(d.run({"demos", "sources", "remove", site.address(), "--game=quake"}) == 0, d.out);
  CHECK_MSG(d.run({"demos", "sources"}) == 0 && d.j.count("result.sources.0.source") == 0, d.out);
  CHECK_MSG(d.j.count("result.known.0.source") == 1, d.out);
}
