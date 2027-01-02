// A TV station (engine/tv/station.hpp): recordings measured through a toy game, list files and a
// folder of them read, the station started on the simulated network, the on-air line and the
// status line.
//
// ge:summary Tests: a station's measuring, lists, folder of playlists, start, frame, status, a wait
// ge:keywords test tv station gauge list-file shelf on-air status
// ge:skill net testing
// ge:test tests/tv_station_test.cpp
#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "net/sim_network.hpp"
#include "tv/station.hpp"
#include "tv_web_server.hpp"

namespace gt = ge::tv;
namespace fs = std::filesystem;

namespace {

// The toy game's recording: parts split by '|', each "<seconds> <game> <map>"; "bad" scans badly.
struct ToyReader {
  std::vector<std::string> parts;
  size_t at = 0;
};

gt::Gauge toy_gauge(ToyReader& r) {
  gt::Gauge g;
  g.open = [&r](std::span<const uint8_t> bytes, std::string& why) {
    const std::string text(bytes.begin(), bytes.end());
    if (!text.starts_with("TOY ")) {
      why = "not a toy recording";
      return false;
    }
    r = ToyReader{};
    size_t from = 4;
    for (size_t bar; (bar = text.find('|', from)) != std::string::npos; from = bar + 1)
      r.parts.push_back(text.substr(from, bar - from));
    r.parts.push_back(text.substr(from));
    return true;
  };
  g.part = [&r](gt::GaugePart& part, std::string& why) {
    const std::string& p = r.parts[r.at];
    if (p == "bad") {
      why = "a broken part";
      return false;
    }
    const size_t a = p.find(' '), b = p.find(' ', a + 1);
    part.seconds = std::stod(p.substr(0, a));
    part.game = p.substr(a + 1, b - a - 1);
    part.map = p.substr(b + 1);
    return true;
  };
  g.advance = [&r](std::string&) {
    return ++r.at < r.parts.size() ? gt::Advance::next : gt::Advance::last;
  };
  return g;
}

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

fs::path fresh_dir(const char* name) {
  const fs::path dir = fs::temp_directory_path() / name;
  fs::remove_all(dir);
  fs::create_directories(dir);
  return dir;
}

void put(const fs::path& file, const std::string& text) { std::ofstream(file) << text; }

}  // namespace

TEST(a_recording_is_measured_part_by_part) {
  ToyReader r;
  const gt::Gauge g = toy_gauge(r);
  gt::Gauged out;
  std::string why;
  CHECK(gt::gauge_recording(g, bytes_of("TOY 1.5 q1 e1m1|2.2509 q1 e1m2"), out, why));
  CHECK(out.game == "q1" && out.map == "e1m1" && out.length_ms == 3750);
  CHECK(!gt::gauge_recording(g, bytes_of("TOY 0 q1 start"), out, why));
  CHECK(why.starts_with("the recording holds no frames"));
  CHECK(!gt::gauge_recording(g, bytes_of("TOY 3 q1 a|bad"), out, why) && why == "a broken part");
  CHECK(!gt::gauge_recording(g, bytes_of("DEMO"), out, why) && why == "not a toy recording");
}

TEST(a_list_file_measures_each_recording_once) {
  const fs::path dir = fresh_dir("ge_station_list");
  put(dir / "a.toy", "TOY 61 q1 dm2");
  put(dir / "b.toy", "TOY 0 q1 dm3");
  put(dir / "list.txt", "a.toy First\nmissing.toy\nb.toy\na.toy Again\n");
  gt::Station s;
  ToyReader r;
  s.gauge = toy_gauge(r);
  gt::NamedPlaylist p;
  std::string why;
  CHECK(s.read_list((dir / "list.txt").string(), false, p, why));
  CHECK(p.list.entries.size() == 2 && s.host.tv.library.size() == 1);
  CHECK(p.list.entries[0].length_ms == 61000 && p.list.entries[0].map == "dm2");
  bool missing = false, unplayable = false, first = false;
  for (const std::string& line : s.log) {
    missing = missing || line.ends_with("missing.toy did not open; left out");
    unplayable = unplayable || line.find("b.toy cannot be played, left out:") != std::string::npos;
    first = first || line == "1. First (q1, dm2, 1:01)";
  }
  CHECK(missing && unplayable && first);
  put(dir / "none.txt", "b.toy\n");
  CHECK(!s.read_list((dir / "none.txt").string(), false, p, why));
  CHECK(why.ends_with("names no recording that plays"));
  CHECK(!s.read_list((dir / "nowhere.txt").string(), false, p, why));
}

TEST(a_folder_of_lists_becomes_the_shelf) {
  const fs::path dir = fresh_dir("ge_station_shelf");
  put(dir / "a.toy", "TOY 5 q2 base1");
  // cup.txt is the duplicate id the shelf refuses where a disk tells case apart; written first,
  // so on a disk that does not (macOS, Windows) Cup.txt's write replaces it and keeps its title.
  put(dir / "cup.txt", "a.toy\n");
  put(dir / "Cup.txt", "title: The cup\ndescription: Finals\na.toy\n");
  put(dir / "plain.txt", "a.toy\n");
  put(dir / "empty.txt", "\n");
  put(dir / "notes.md", "a.toy\n");
  gt::Station s;
  ToyReader r;
  s.gauge = toy_gauge(r);
  CHECK(!s.read_shelf(dir.string()));
  const std::vector<gt::NamedPlaylist>& shelf = s.host.tv.shelf;
  CHECK(shelf.size() == 2);
  CHECK(shelf[0].id == "cup" && shelf[0].title == "The cup" && shelf[0].description == "Finals");
  CHECK(shelf[1].id == "plain" && shelf[1].title == "plain");
  CHECK(s.read_shelf((dir / "no-such").string()).has_value());
}

TEST(a_started_station_says_what_is_on_the_air) {
  ge::net::SimNetwork sim = ge::net::make_sim_network(2, ge::net::LinkConditions{});
  gt::Station s;
  s.protocol = "toy";
  CHECK(ge::net::open_sim_transport(s.transport, sim, ge::net::sim_address(0, 27600)));
  for (int i = 0; i < 2; ++i) {
    gt::PlaylistEntry e;
    e.sha256 = std::string(64, static_cast<char>('a' + i));
    e.name = e.title = i == 0 ? "one" : "two";
    e.length_ms = 90000;
    s.host.tv.playlist.entries.push_back(e);
  }
  gt::StationConfig config;
  config.reach.name = "toy tv";
  s.start(config, 0);
  CHECK(s.host.tv.config.name == "toy tv" && s.host.tv.playlist.entries.size() == 2);
  s.frame(0);
  CHECK(!s.log.empty() && s.log.back() == "on the air: 1. one, 0:00 of 1:30");
  s.frame(30'000'000);
  CHECK(s.log.size() == 1);
  s.frame(95'000'000);
  CHECK(s.log.back() == "on the air: 2. two, 0:05 of 1:30");
  CHECK(s.status() == "tv: a playlist of 2, on the air 2. two, viewers 0, sent 0 KiB");
  s.close(96'000'000);
}

// A hub with no recording yet is no reason to end when it is read again; the first one it gets is
// then there to browse. Read only once, it is.
TEST(a_station_waits_for_a_hubs_first_recording) {
  ge::test::WebServer web;
  if (!web.open()) return;
  std::atomic<bool> has_one = false, over = false;
  web.answer = [&](const std::string&) {
    const std::string one =
        R"({"sha256":")" + std::string(64, 'a') + R"(","kind":"demo","file":"/f","server":"s"})";
    return ge::test::http_reply(200, R"({"pages":1,"demos":[)" + (has_one ? one : "") + "]}");
  };
  const std::string hub = "hub:" + web.url("/");
  std::thread serving([&] {
    while (!over) web.serve(), std::this_thread::sleep_for(std::chrono::milliseconds(1));
  });
  gt::StationConfig config;
  config.fill.sources = {hub};
  config.fill.cache_dir = fresh_dir("ge_tv_station_wait").string();
  std::string why;
  gt::Station once;
  CHECK(!once.open(config, ge::net::loopback_v4(0), 0, why));
  CHECK(why.starts_with("no demo source listed"));
  once.close(0);

  config.fill.relist_s = 10;
  gt::Station s;
  CHECK_MSG(s.open(config, ge::net::loopback_v4(0), 0, why), why);
  CHECK(s.host.tv.shelf.empty());
  has_one = true;
  // 10 ms of the station's clock a turn.
  for (int64_t i = 0; i < 20'000 && s.host.tv.shelf.empty(); ++i) {
    s.frame(i * 10'000);
    std::this_thread::sleep_for(std::chrono::microseconds(200));
  }
  CHECK(s.host.tv.shelf.size() == 1);
  s.close(0);
  over = true;
  serving.join();
  web.close();
}

TEST(a_station_with_nothing_named_does_not_open) {
  gt::Station s;
  gt::StationConfig config;
  std::string why;
  CHECK(!s.open(config, ge::net::loopback_v4(0), 0, why));
  CHECK(why.starts_with("nothing to broadcast"));
  s.close(0);
}
