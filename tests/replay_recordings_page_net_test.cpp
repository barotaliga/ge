// Tests recordings on the net against a file server of the test's own: nothing asked before the
// page opens, the lists among the player's files, ENTER fetching and playing, a file that is not
// what the site said, a zip looked into, the folders' list and an address typed there.
//
// ge:summary Tests the recordings page's sites on the net: list, fetch, play, refusals, addresses
// ge:keywords test recordings-page net-recordings demo_sources fetch-and-play add-from-the-net
// ge:skill ui replay net testing
#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "assets/sha256.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "console/words.hpp"
#include "net/file_server.hpp"
#include "replay/recordings_page.hpp"
#include "temp_dir.hpp"
#include "vfs/zip.hpp"

using namespace ge::replay;
namespace fs = std::filesystem;

namespace {

std::vector<uint8_t> bytes_of(const std::string& s) { return {s.begin(), s.end()}; }

// A site on this machine: paths to bytes, and what was asked of it.
struct Site {
  ge::net::FileServer server;
  std::map<std::string, std::string> files;
  std::vector<std::string> asked;
  std::mutex lock;
  std::atomic<bool> over = false;
  std::thread hand;
  bool open() {
    std::string why;
    ge::net::FileServeOptions how;
    if (!ge::net::file_server_open(
            server, ge::net::loopback_v4(0), how,
            [this](const std::string& path, std::vector<uint8_t>& out) {
              const std::lock_guard hold(lock);
              asked.push_back(path);
              const auto f = files.find(path);
              if (f == files.end()) return false;
              out = bytes_of(f->second);
              return true;
            },
            why)) {
      ge::test::skip("no loopback TCP socket here: " + why);
      return false;
    }
    hand = std::thread([this] {
      double now_s = 0;
      while (!over) {
        ge::net::file_server_step(server, now_s += 0.001);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
      }
    });
    return true;
  }
  std::string address() const { return "127.0.0.1:" + std::to_string(server.listener.local.port); }
  size_t times(const std::string& path) {
    const std::lock_guard hold(lock);
    return static_cast<size_t>(std::count(asked.begin(), asked.end(), path));
  }
  ~Site() {
    over = true;
    if (hand.joinable()) hand.join();
    ge::net::file_server_close(server);
  }
};

struct Desk {
  fs::path folder;
  ge::console::Console con;
  RecordingLibrary library;
  LibrarySettings settings;
  NetRecordings net;
  RecordingsPage page;
  RecordingsResult last = RecordingsResult::none;
  explicit Desk(const std::string& name) : folder(fs::temp_directory_path() / name) {
    ge::test::clear_dir(folder);
    fs::create_directories(folder);
    settings = {.library = &library, .own = {folder.string()}, .folders = ""};
    add_library_settings(con, settings);
    page.add_settings(con.cvars());
    net.add_settings(con.cvars());
  }
  ~Desk() { ge::test::clear_dir(folder); }
  void begin(const Site& site, const std::string& sources) {
    con.cvars().set("demo_sources", sources, ge::console::Source::local);
    NetRecordingsSetup s;
    s.folder = (folder / "net-demos").string();
    s.reading.endings = {".rec"};
    s.reading.archive_org = s.reading.github = s.reading.github_files = "http://" + site.address();
    s.reading.by_name = [](const std::string& file, RecordingFacts& f) {
      f.map = file.substr(0, file.find('.'));
    };
    s.library = &library;
    net.set(std::move(s));
  }
  void open() {
    RecordingsSetup s;
    s.library = &library;
    s.settings = &settings;
    s.cvars = &con.cvars();
    s.net = &net;
    page.open(std::move(s));
  }
  void press(bool RecordingsInput::*key) {
    RecordingsInput in;
    in.*key = true;
    last = page.input(in);
  }
  void type(std::string text) {
    RecordingsInput in;
    in.typed = std::move(text);
    last = page.input(in);
  }
  // Frames until `is`, ten seconds at most.
  template <class T>
  bool until(const T& is) {
    for (int i = 0; i < 5000; i++) {
      last = page.input({});
      if (is()) return true;
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return false;
  }
  bool listed(size_t n) {
    return until([&] { return !net.asking() && page.count() == n; });
  }
  void pick(const std::string& name) {
    press(&RecordingsInput::home);
    for (size_t i = 0; i < page.count() && page.selection()->name != name; i++)
      press(&RecordingsInput::down);
    CHECK(page.selection()->name == name);
  }
};

bool holds(const std::string& text, const std::string& part) {
  return text.find(part) != std::string::npos;
}

}  // namespace

TEST(the_setting_for_the_sites_has_words_the_console_reads) {
  ge::console::Console con;
  NetRecordings net;
  net.add_settings(con.cvars());
  for (const ge::console::Cvar* v : con.cvars().sorted())
    CHECK_MSG(ge::console::words_fault(*v).empty(), v->name + ": " + ge::console::words_fault(*v));
}

TEST(a_relay_is_asked_when_the_page_opens_and_enter_fetches_and_plays) {
  Site site;
  if (!site.open()) return;
  site.files["demo_filenames.txt"] = "keep.rec\nwell.rec\n";
  site.files["demos/keep.rec"] = "the match";
  Desk d("ge_net_page_1");
  d.begin(site, "relay:" + site.address());
  for (int i = 0; i < 5; i++) d.net.step();
  CHECK(site.asked.empty());
  d.open();
  CHECK(d.listed(2));
  CHECK(d.page.selection()->map == "keep" || d.page.selection()->map == "well");
  d.pick("keep.rec");
  CHECK(holds(d.page.foot(), "at " + site.address()));
  d.press(&RecordingsInput::accept);
  CHECK(d.last == RecordingsResult::none);
  CHECK(d.until([&] { return d.last == RecordingsResult::play; }));
  const fs::path file = d.page.chosen().path;
  CHECK(fs::exists(file) && fs::file_size(file) == 9 && file.filename() == "keep.rec");
  CHECK(holds(file.string(), "net-demos"));
  CHECK(!fs::exists(file.string() + ".part"));
  CHECK(d.page.count() == 2 && d.page.selection()->name == "keep.rec");
  // The library's own reading of it takes the row over, and it stays picked.
  d.library.set_folders({d.folder.string()});
  d.library.set_extensions({".rec"});
  d.library.set_settling(0);
  d.library.set_reader(
      [](const std::string&, RecordingFacts& f, std::string&) {
        f.mode = "read";
        return true;
      },
      "1");
  d.library.run_now();
  d.press(&RecordingsInput::home);
  d.pick("keep.rec");
  CHECK(d.page.count() == 2 && d.page.selection()->mode == "read");
  // Another visit soon after asks nothing.
  d.open();
  CHECK(d.listed(2) && site.times("demo_filenames.txt") == 1);
}

TEST(a_demo_that_is_no_longer_picked_only_comes) {
  Site site;
  if (!site.open()) return;
  site.files["demo_filenames"] = "a.rec\nb.rec\n";
  site.files["demos/a.rec"] = "aa";
  Desk d("ge_net_page_2");
  d.begin(site, "relay:" + site.address());
  d.open();
  CHECK(d.listed(2));
  d.pick("a.rec");
  d.press(&RecordingsInput::accept);
  d.pick("b.rec");
  bool played = false;
  CHECK(d.until([&] {
    played = played || d.last == RecordingsResult::play;
    return fs::exists(d.folder / "net-demos" / ("127.0.0.1_" + site.address().substr(10)) /
                      "a.rec") &&
           d.net.coming() == 0;
  }));
  for (int i = 0; i < 20; i++) {
    d.press(&RecordingsInput::page_up);
    played = played || d.last == RecordingsResult::play;
  }
  CHECK(!played);
  // One the site does not have after all.
  d.pick("b.rec");
  d.press(&RecordingsInput::accept);
  CHECK(d.until([&] { return holds(d.page.foot(), "could not be fetched"); }));
  CHECK(holds(d.page.foot(), "404"));
}

TEST(a_hubs_file_is_held_to_its_digest_and_an_item_is_looked_into) {
  Site site;
  if (!site.open()) return;
  const auto row = [](const std::string& map, const std::string& file, const std::string& sha) {
    return R"({"sha256":")" + sha + R"(","map":")" + map +
           R"(","server":"s","start":86400,"file":")" + file +
           R"(","kind":"demo","players":[{"name":"ann","score":3},{"name":"bo","score":1}]})";
  };
  const std::string good = ge::assets::sha256_hex(bytes_of("good"));
  site.files["v1/demos"] = R"({"total":2,"page":1,"pages":1,"demos":[)" +
                           row("one", "/d/one.rec", good) + "," + row("two", "/d/two.rec", good) +
                           "]}";
  site.files["d/one.rec"] = "good";
  site.files["d/two.rec"] = "evil";
  const std::vector<uint8_t> zip =
      ge::vfs::write_stored_zip({{"day/deep.rec", bytes_of("deep match")}, {"x.txt", {1}}});
  site.files["download/old/all.zip"] = std::string(zip.begin(), zip.end());
  site.files["metadata/old"] =
      R"({"files":[{"name":"all.zip","size":")" + std::to_string(zip.size()) + R"("}]})";
  Desk d("ge_net_page_3");
  d.begin(site, "hub:" + site.address() + ";archive:old");
  d.open();
  CHECK(d.listed(3));
  d.pick("1970-01-02 0000 one.rec");
  CHECK(d.page.cell(d.page.selected(), RecordingColumn::score) == "3-1");
  d.press(&RecordingsInput::accept);
  CHECK(d.until([&] { return d.last == RecordingsResult::play; }));
  d.pick("1970-01-02 0000 two.rec");
  d.press(&RecordingsInput::accept);
  CHECK(d.until([&] { return holds(d.page.foot(), "not the file the site says"); }));
  d.pick("deep.rec");
  d.press(&RecordingsInput::accept);
  CHECK(d.until([&] { return d.last == RecordingsResult::play; }));
  CHECK(fs::exists(d.folder / "net-demos" / "old" / "all.zip_day" / "deep.rec"));
  CHECK(fs::file_size(d.page.chosen().path) == 10);
}

TEST(sites_stand_in_the_folders_list_and_an_address_is_typed_there) {
  Site site;
  if (!site.open()) return;
  site.files["demo_filenames"] = "a.rec\n";
  Desk d("ge_net_page_4");
  d.begin(site, "");
  d.open();
  d.press(&RecordingsInput::folders);
  CHECK(d.page.view() == RecordingsView::folders && d.page.takes_sites());
  d.press(&RecordingsInput::down);
  d.press(&RecordingsInput::accept);
  CHECK(d.page.typing());
  d.type("not one");
  d.press(&RecordingsInput::accept);
  CHECK(d.page.note() == "An address has no spaces in it." && d.page.typing());
  d.press(&RecordingsInput::remove);
  d.type("relay:" + site.address() + "x");
  d.press(&RecordingsInput::erase);
  d.press(&RecordingsInput::accept);
  CHECK(!d.page.typing() && d.page.folders().size() == 2 && d.page.folders()[1].site);
  CHECK(d.con.cvars().find("demo_sources")->value == "relay:" + site.address());
  CHECK(d.until([&] { return d.page.folders()[1].says == "1 DEMO"; }));
  // The same one again is refused.
  d.press(&RecordingsInput::end);
  d.press(&RecordingsInput::accept);
  d.type("relay:" + site.address());
  d.press(&RecordingsInput::accept);
  CHECK(d.page.note() == "That one is listed already.");
  d.press(&RecordingsInput::back);
  // As a place, and taken off.
  d.press(&RecordingsInput::back);
  d.press(&RecordingsInput::left);
  CHECK(d.page.place() == site.address() && d.page.count() == 1);
  d.press(&RecordingsInput::folders);
  d.press(&RecordingsInput::up);
  d.press(&RecordingsInput::remove);
  CHECK(d.page.folders().size() == 1 && d.con.cvars().find("demo_sources")->value.empty());
}

TEST(a_site_asked_a_question_hears_the_search_once_it_stands_still) {
  Desk d("ge_net_page_5");
  std::mutex lock;
  std::vector<std::string> heard;
  NetRecordingsSetup s;
  s.folder = (d.folder / "net-demos").string();
  s.reading.endings = {".rec"};
  s.reading.known = {{"league:", "Matches of the league"}};
  s.reading.own = {{.word = "league:",
                    .find = [&](const SiteGet&, const RecordingSite&, std::string_view words,
                                SiteListing& out, std::string&) {
                      const std::lock_guard hold(lock);
                      heard.emplace_back(words);
                      out.recordings.resize(1);
                      out.recordings[0].url = "http://127.0.0.1/keep.rec";
                      out.recordings[0].facts.name = "keep.rec";
                      return true;
                    }}};
  s.library = &d.library;
  d.net.set(std::move(s));
  d.open();
  // The known one is offered where an address is typed.
  d.press(&RecordingsInput::folders);
  d.press(&RecordingsInput::end);
  d.press(&RecordingsInput::accept);
  CHECK(d.page.typing() && !d.page.note().empty());
  d.press(&RecordingsInput::down);
  CHECK(d.page.address() == "league:" && d.page.note() == "Matches of the league");
  d.press(&RecordingsInput::accept);
  CHECK(d.con.cvars().find("demo_sources")->value == "league:");
  d.press(&RecordingsInput::back);
  for (const char* letter : {"f", "k", "e", "e"}) d.type(letter);
  CHECK(d.until([&] { return d.page.count() == 1; }));
  const std::lock_guard hold(lock);
  CHECK(heard == std::vector<std::string>{"kee"});
}
