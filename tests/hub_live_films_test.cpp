// engine/hub/live_films.hpp and film_page.hpp: a .ges packed with the files beside it, again when
// one of them changes, and a .gesz taken as it is; what does not read left out with its line; the
// pack sent whole; the page that draws the film from one pack of two games' files; the page where
// the viewer cannot, and the one with a video too.
//
// ge:summary Test: the hub's .ges and .gesz films: packed, sent whole, drawn on their page
// ge:keywords test hub movies live-films ges gesz film-pack film_stage guest-game
// ge:skill net testing movie
#include "hub/live_films.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>

#include "check.hpp"
#include "hub/archive.hpp"
#include "hub/content.hpp"
#include "hub/movies.hpp"
#include "hub/watch.hpp"
#include "movie/pack.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "web/file_list.hpp"

using namespace ge::hub;
namespace fs = std::filesystem;

namespace {

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}
std::vector<uint8_t> bytes(const std::string& s) { return {s.begin(), s.end()}; }

void put(const fs::path& file, const std::string& text, int ago_s = 1000) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
  fs::last_write_time(file, fs::file_time_type::clock::now() - std::chrono::seconds(ago_s));
}
int64_t now_s() {
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

constexpr const char* kNight =
    "movie \"Night <watch>\"\nby \"A guard\"\ngame one\nmap yard\n\n"
    "actor tom figure player at 0 0 0\ncamera wide at 0 0 50 looks at tom\n\n"
    "scene \"One\"\n  cut to wide\n  music rain.wav\n";

Answer ask(const HubSpec& spec, const Movies& m, const std::string& target, const Site& site) {
  Answer a;
  CHECK(movies_answer(spec, &m, target, {}, site, a));
  return a;
}

}  // namespace

TEST(a_film_is_packed_sent_and_drawn_with_every_game_s_files) {
  const fs::path root = fs::temp_directory_path() / "ge_hub_live_films_test";
  ge::test::clear_dir(root);
  Movies m;
  m.dir = (root / "movies").string();
  m.live.packs = (root / "archive/films").string();
  put(root / "movies/night.ges", kNight);
  put(root / "movies/rain.wav", "drops");
  put(root / "movies/broken.ges",
      "movie \"Broken\"\nmap yard\ncamera c at 0 0 0\nscene \"One\"\n  cut to c\n  nonsense "
      "here\n");
  CHECK(movies_scan(m, now_s()));
  for (const std::string& line : m.said) std::printf("said: %s\n", line.c_str());

  // One film: its files in the pack, the other game's named as not its own.
  CHECK(m.list.size() == size_t{1});
  if (m.list.size() != 1) return;
  CHECK(m.list[0].title == std::string("Night <watch>"));
  CHECK(m.list[0].live.by == std::string("A guard"));
  CHECK(m.list[0].live.map == std::string("yard"));
  CHECK(m.list[0].files.empty());
  CHECK(m.said.size() == 1 && has(m.said[0], "broken.ges is left out: line 6"));
  ge::movie::FilmFiles pack;
  std::string error;
  CHECK(pack.open(fs::path(m.list[0].live.file), error) && pack.packed() && pack.has("rain.wav"));
  {
    // The same pack in memory, as a page has it.
    std::ifstream in(m.list[0].live.file, std::ios::binary);
    std::vector<uint8_t> all((std::istreambuf_iterator<char>(in)), {});
    ge::movie::FilmFiles fetched;
    CHECK(fetched.open("night", std::move(all), error) && fetched.text() == kNight);
    CHECK(fetched.has("rain.wav") && !fetched.open("bad", bytes("no zip"), error));
  }

  // Nothing new: the same. A file of it changed: packed again, once it has settled.
  const std::string first = m.list[0].live.sha;
  m.said.clear();
  CHECK(!movies_scan(m, now_s()) && m.said.empty());
  put(root / "movies/rain.wav", "more drops", 2);
  CHECK(!movies_scan(m, now_s()) && m.list[0].live.sha == first);
  CHECK(movies_scan(m, now_s() + 60) && m.list[0].live.sha != first);

  // The pack is sent whole, off the disk.
  HubSpec spec;
  spec.game = "Test";
  spec.id = "test";
  const Answer film = ask(spec, m, "/movie-files/night.gesz", {});
  CHECK(film.code == 200 && film.type == "application/zip" && film.file == m.list[0].live.file);
  CHECK(film.file_size == static_cast<int64_t>(fs::file_size(m.list[0].live.file)));
  CHECK(has(ask(spec, m, "/v1/movies", {}).body, "\"film\": \"/movie-files/night.gesz\"") ||
        has(ask(spec, m, "/v1/movies", {}).body, "\"film\":\"/movie-files/night.gesz\""));
  CHECK(has(ask(spec, m, "/movies", {}).body, "<span>Night &lt;watch&gt;</span>"));

  // A viewer that plays no films: the page says so and offers the film.
  Archive archive;
  CHECK(archive_open(archive, (root / "archive").string(), error));
  Site site;
  site.archive = &archive;
  site.viewer_dir = (root / "viewer").string();
  put(root / "viewer/test_viewer.js", "js");
  std::string page = ask(spec, m, "/movie/night", site).body;
  CHECK(has(page, "cannot draw films") && has(page, "Save the film (1 KB)"));
  CHECK(has(page, "movie_play night") && !has(page, "--film="));

  // One that does: one pack, the guest's files in a folder of their own.
  std::vector<uint8_t> pak;
  CHECK(ge::vfs::write_pak({{"maps/yard.bsp", bytes("yard")}, {"models/imp.mdl", bytes("imp")}},
                           &pak, &error));
  put(root / "viewer/pak0.pak", std::string(pak.begin(), pak.end()));
  int asked = 0;
  spec.film_files = [&asked](const FilmAsk& q, std::vector<FilmShare>& needs, std::string& why) {
    asked++;
    if (!has(q.film.text(), "map yard") || q.pack.empty() || q.files("one") == nullptr) {
      why = "no map";
      return false;
    }
    needs = {{"one", {"maps/yard.bsp"}, {{"film-sets/yard.ged", bytes("stands")}}},
             {"two", {"models/imp.mdl"}, {}}};
    return true;
  };
  // Made on a thread of its own: the page waits, asking again.
  CHECK(has(ask(spec, m, "/movie/night", site).body, "Getting the film ready"));
  FilmContent content;
  for (int i = 0; i < 500 && !film_content_kept(site, m.list[0].live.sha, content); i++)
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  CHECK(content.game == std::string("one"));
  CHECK(content.pack.files == size_t{3});
  std::string names;
  {
    std::ifstream list(fs::path(content_dir(site)) / content_list_path(content.pack.sha));
    names.assign(std::istreambuf_iterator<char>(list), {});
  }
  CHECK(has(names, "film-sets/yard.ged") && has(names, "maps/yard.bsp") &&
        has(names, "guests/two/models/imp.mdl"));
  // The index stands before the job is off the queue: the page may wait once more.
  for (int i = 0; i < 500; i++) {
    page = ask(spec, m, "/movie/night", site).body;
    if (!has(page, "Getting the film ready")) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  CHECK(asked == 1);
  CHECK(has(page, "--film=/movie-files/night.gesz"));
  CHECK(has(page, "--pack=/" + content_path(content.pack.sha)) && !has(page, "pak0.pak"));
  // A hub that sends only free files starts the player, which makes a staged film's level from the
  // visitor's own map; any other keeps the plain viewer.
  put(root / "viewer/test_play.js", "js");
  page = ask(spec, m, "/movie/night", site).body;
  CHECK(has(page, "/viewer/test_viewer.js\"") && !has(page, "/viewer/test_play.js\""));
  Site free_site = site;
  free_site.free_dir = (root / "free").string();
  put(root / "free/readme.txt", "free");
  for (int i = 0; i < 500; i++) {
    page = ask(spec, m, "/movie/night", free_site).body;
    if (!has(page, "Getting the film ready")) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  CHECK(has(page, "--film=/movie-files/night.gesz"));
  CHECK(has(page, "/viewer/test_play.js\"") && !has(page, "/viewer/test_viewer.js\""));
  // Read back with no look into the film: it need not be there.
  FilmContent again;
  CHECK(film_content(site, spec, m.list[0].live.sha, "nowhere.gesz", again, error));
  CHECK(again.pack.sha == content.pack.sha && again.game == "one");
  content_forget_film(site, m.list[0].live.sha);
  CHECK(!film_content(site, spec, m.list[0].live.sha, "nowhere.gesz", again, error));

  // A pack put in the folder beside the script, written later, is the film.
  fs::copy_file(m.list[0].live.file, root / "movies/night.gesz");
  CHECK(movies_scan(m, now_s() + 60));
  CHECK(m.list.size() == 1);
  CHECK(m.list[0].live.source == std::string("night.gesz"));
  CHECK(fs::path(m.list[0].live.file) == root / "movies/night.gesz");
  ge::test::clear_dir(root);
}
