// engine/serverlist/map_pictures.hpp: when a map's picture is made, what is kept, what is thrown
// away.
//
// ge:summary Tests maps' pictures: made after a moment, one at a time, kept, damaged, stand-ins
// ge:keywords test map-pictures map-picture-cache side-process lru stand-in part-file
// ge:skill net ui testing
#include "serverlist/map_pictures.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"

using namespace ge;
using serverlist::MapPictures;
namespace fs = std::filesystem;

namespace {

// A folder, and a "program" that a test ends by hand. A file that reads is "ok".
struct Bench {
  fs::path folder = fs::temp_directory_path() / "ge_map_pictures_test";
  MapPictures pictures;
  int64_t now = 0;
  std::vector<std::string> started, asked;
  std::string out;
  bool runs = false, stopped = false, playing = false;
  int64_t bytes = 100;

  Bench() { fs::remove_all(folder); }
  ~Bench() {
    pictures.close();
    fs::remove_all(folder);
  }
  serverlist::MapPicturesSetup setup() {
    serverlist::MapPicturesSetup s;
    s.folder = folder.string();
    s.held = 2;
    s.map_bytes = [this](const std::string& map) {
      asked.push_back(map);
      return map == "lacked" ? int64_t{-1} : bytes;
    };
    s.stand_in = [](const std::string& map) {
      return map == "small" ? std::optional(ui::make_image(4, 4, {})) : std::nullopt;
    };
    s.read = [](std::span<const uint8_t> file) {
      return file.size() == 2 && file[0] == 'o' ? std::optional(ui::make_image(64, 36, {}))
                                                : std::nullopt;
    };
    s.start = [this](const std::string& map, const std::string& to) {
      started.push_back(map);
      out = to;
      runs = true;
      return 7L;
    };
    s.running = [this](long) { return runs; };
    s.stop = [this](long) {
      stopped = true;
      runs = false;
    };
    return s;
  }
  void write(const std::string& to, const char* text) {
    std::ofstream(to, std::ios::binary) << text;
  }
  const ui::Image* look(const std::string& map, int frames = 1) {
    const ui::Image* got = nullptr;
    for (int i = 0; i < frames; i++) {
      now += 50'000;
      pictures.want(map);
      pictures.frame(now, playing);
      got = pictures.want(map);
    }
    return got;
  }
  void draw(const char* text = "ok") {
    write(out, text);
    runs = false;
  }
  size_t files() const {
    size_t n = 0;
    std::error_code none;
    for (const auto& e : fs::directory_iterator(folder, none)) n += e.is_regular_file() ? 1 : 0;
    return n;
  }
};

}  // namespace

TEST(one_is_made_after_a_moment_and_kept) {
  Bench b;
  b.pictures.open(b.setup());
  // Passing over rows makes none.
  for (int i = 0; i < 20; i++) b.look("map" + std::to_string(i), 2);
  CHECK(b.started.empty());
  CHECK(b.look("dm2", 10) == nullptr);
  CHECK(b.started == std::vector<std::string>({"dm2"}));
  // One at a time, and a half-written file is not read.
  b.write(b.out, "o");
  CHECK(b.look("dm3", 10) == nullptr && b.look("dm2") == nullptr);
  CHECK(b.started.size() == 1);
  b.draw();
  const ui::Image* got = b.look("dm2");
  CHECK(got != nullptr && got->width == 64);
  CHECK(b.files() == 1 && fs::exists(b.folder / "dm2-100-v1.png"));
  // Another visit finds it and makes nothing; a changed map and a better way get new ones.
  b.pictures.open(b.setup());
  CHECK(b.look("dm2", 10) != nullptr && b.started.size() == 1);
  b.bytes = 101;
  b.pictures.open(b.setup());
  CHECK(b.look("dm2", 10) == nullptr && b.started.size() == 2);
  b.bytes = 100;
  serverlist::MapPicturesSetup better = b.setup();
  better.version = 2;
  b.pictures.open(better);
  CHECK(b.look("dm2", 10) == nullptr && b.started.size() == 3);
}

TEST(a_damaged_file_is_made_again_and_one_that_fails_is_not) {
  Bench b;
  fs::create_directories(b.folder);
  b.write((b.folder / "dm2-100-v1.png").string(), "damaged");
  b.pictures.open(b.setup());
  CHECK(b.look("dm2", 10) == nullptr && b.started.size() == 1);
  CHECK(!fs::exists(b.folder / "dm2-100-v1.png"));
  b.draw("junk");
  CHECK(b.look("dm2", 30) == nullptr);
  CHECK(b.started.size() == 1 && b.files() == 0);
}

TEST(none_is_made_in_a_match_and_closing_leaves_nothing) {
  Bench b;
  b.pictures.open(b.setup());
  b.playing = true;
  b.look("dm2", 20);
  CHECK(b.started.empty());
  b.playing = false;
  b.look("dm2", 10);
  b.write(b.out, "o");
  b.playing = true;
  b.look("dm2");
  CHECK(b.stopped && !b.pictures.making() && b.files() == 0);
  b.playing = false;
  b.look("dm2", 10);
  CHECK(b.started.size() == 2);
  b.write(b.out, "o");
  b.stopped = false;
  b.pictures.close();
  CHECK(b.stopped && b.files() == 0);
}

TEST(a_stand_in_serves_and_a_map_he_lacks_is_asked_for_once) {
  Bench b;
  b.pictures.open(b.setup());
  const ui::Image* small = b.look("small");
  CHECK(small != nullptr && small->width == 4);
  b.look("small", 10);
  b.draw();
  CHECK(b.look("small")->width == 64);
  b.asked.clear();
  CHECK(b.look("lacked", 50) == nullptr);
  CHECK(b.asked.size() == 1 && b.started.size() == 1);
}

TEST(the_least_recently_wanted_leaves_the_memory_first) {
  Bench b;
  fs::create_directories(b.folder);
  for (const char* m : {"a", "b", "c"})
    b.write((b.folder / (std::string(m) + "-100-v1.png")).string(), "ok");
  b.pictures.open(b.setup());
  b.look("a");
  b.look("b");
  b.look("a");
  b.look("c");
  CHECK(b.pictures.want("a") != nullptr && b.pictures.want("c") != nullptr);
  CHECK(b.pictures.want("b") == nullptr);
  CHECK(b.look("b") != nullptr && b.started.empty());
}

TEST(a_name_never_leads_out_of_the_folder) {
  const auto name = [](std::string_view map) { return MapPictures::file_name(map, 5, 1); };
  CHECK(name("Aerowalk") == "aerowalk-5-v1.png");
  for (const char* bad : {"../../etc/passwd", "/abs", "c:\\x", "a/b", "..", "nul\n"}) {
    const std::string n = name(bad);
    CHECK(n.find('/') == std::string::npos && n.find('\\') == std::string::npos);
    CHECK(n.find("..") == std::string::npos && n.find(':') == std::string::npos);
  }
  CHECK(name("a/b") != name("a_b") && name("a/b") != name("a\\b"));
  CHECK(name(std::string(5000, 'a')).size() < 100);
  CHECK(name("").empty());
}
