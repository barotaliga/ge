// `secli demos find`, `fetch`, `play` and `sources`: recordings in a player's folder and at a hub
// of his, a stand-in on the loopback, found by who met, by map and by player; one at the hub
// fetched and the window's command for it; a demo whose map is not there said before it starts;
// and a question nothing fits answered with nothing.
//
// ge:summary Test: secli finds demos here and at a hub, fetches one, and says what one needs to play
// ge:keywords test secli demos-find demos-fetch demos-play demos-sources versus map-missing
// ge:skill agent-interface replay testing
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "assets/sha256.hpp"
#include "check.hpp"
#include "cli/game/gamecli.hpp"
#include "core/json_read.hpp"
#include "net/file_server.hpp"
#include "shooters_edge/cli/spec.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
namespace gc = ge::gamecli;
namespace gn = ge::net;
namespace sc = shooters_edge::client;

namespace {

// A hub on this machine: paths to bytes.
struct Site {
  gn::FileServer server;
  std::map<std::string, std::string> files;
  std::atomic<int> asked{0};
  std::atomic<bool> over{false};
  std::thread hand;
  bool open() {
    std::string why;
    if (!gn::file_server_open(
            server, gn::loopback_v4(0), {},
            [this](const std::string& path, std::vector<uint8_t>& out) {
              asked++;
              const auto f = files.find(path);
              if (f == files.end()) return false;
              out.assign(f->second.begin(), f->second.end());
              return true;
            },
            why)) {
      ge::test::skip("no loopback TCP socket here: " + why);
      return false;
    }
    hand = std::thread([this] {
      for (double now_s = 0; !over; now_s += 0.001) {
        gn::file_server_step(server, now_s);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
    });
    return true;
  }
  std::string address() const {
    return "hub:127.0.0.1:" + std::to_string(server.listener.local.port);
  }
  ~Site() {
    over = true;
    if (hand.joinable()) hand.join();
    gn::file_server_close(server);
  }
};

std::string match(const std::string& map) {
  const std::vector<uint8_t> b = sc::write_multiview_match(sc::highlight_match(map));
  return {b.begin(), b.end()};
}

struct Desk {
  fs::path root = fs::temp_directory_path() / "ge_secli_demos_find";
  std::string out;
  ge::core::FlatJson j;
  Desk() {
    ge::test::clear_dir(root);
    fs::create_directories(root / "q1" / "id1" / "maps");
    fs::create_directories(root / "bin");
    std::ofstream(root / "q1" / "id1" / "maps" / "dm3.bsp") << "a map";
  }
  ~Desk() { ge::test::clear_dir(root); }

  int run(std::vector<std::string> args) {
    const std::string home = (root / "home").string();
#ifdef _WIN32
    _putenv_s("APPDATA", home.c_str());
#else
    setenv("HOME", home.c_str(), 1);
    setenv("XDG_DATA_HOME", home.c_str(), 1);
#endif
    for (const std::string& a :
         {"--fs_basedir_q1=" + (root / "q1").string(), "--state=" + (root / "state").string(),
          "--logs=" + (root / "logs").string(), std::string("--json")})
      args.push_back(a);
    const int rc = gc::run(shooters_edge::cli::spec(), args, out, (root / "bin").string());
    std::string error;
    j.clear();
    if (!ge::core::read_flat(out, j, error, true)) ge::test::fail(__FILE__, __LINE__, error + out);
    return rc;
  }
  std::string text(const std::string& at) { return j["result." + at].text; }
  double number(const std::string& at) { return j["result." + at].number; }
};

}  // namespace

TEST(demos_are_found_by_what_they_are_here_and_at_a_source) {
  Site site;
  if (!site.open()) return;
  Desk d;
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
  CHECK_MSG(d.text("demos.0.fits") == "within the file's name" && d.text("sources.0.source") == relay,
            d.out);

  CHECK_MSG(d.run({"demos", "sources", "remove", site.address(), "--game=quake"}) == 0, d.out);
  CHECK_MSG(d.run({"demos", "sources"}) == 0 && d.j.count("result.sources.0.source") == 0, d.out);
  CHECK_MSG(d.j.count("result.known.0.source") == 1, d.out);
}

TEST(the_games_own_topics_of_the_players_skill_may_ship) {
  const std::vector<std::string> faults = gc::skill_faults(shooters_edge::cli::spec());
  for (const std::string& f : faults) CHECK_MSG(false, f);
}
