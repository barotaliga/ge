// engine/hub/files_page.hpp and hub_download: the Your files page has a row a game with the
// folders it keeps its packs in; a hub that sends only free content makes its packs of the free
// folder, names what it lacks for the page to take from the visitor's own copy, serves nothing it
// made or holds otherwise, and takes any map's name as one of the visitor's.
//
// ge:summary Test: the Your files page, and a hub that sends only free content
// ge:keywords test hub files-page free-content hub_download own-files lock config
// ge:skill net testing
#include "hub/files_page.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "hub/archive.hpp"
#include "hub/config.hpp"
#include "hub/content.hpp"
#include "hub/page_parts.hpp"
#include "hub/watch.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "web/file_list.hpp"
#include "web/lock.hpp"

using namespace ge::hub;
namespace fs = std::filesystem;

namespace {

bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

HubSpec spec() {
  HubSpec s;
  s.game = "Test Game";
  s.id = "test_game";
  s.own_folders = {"base", "more"};
  s.map_files = [](std::string_view map, const ge::vfs::SearchPath&,
                   std::vector<std::string>& names, std::string&) {
    names = {"maps/" + std::string(map) + ".bsp", "sound/a.wav", "sound/b.wav", "gfx/"};
    return true;
  };
  return s;
}

struct Fixture {
  fs::path dir = fs::temp_directory_path() / "ge-hub-free-test";
  Archive archive;
  Site site;

  Fixture() {
    ge::test::clear_dir(dir);
    fs::create_directories(dir / "viewer");
    fs::create_directories(dir / "free" / "maps");
    fs::create_directories(dir / "free" / "sound");
    for (const char* f : {"test_game_viewer.js", "test_game_play.js", "test_game_play.wasm"})
      std::ofstream(dir / "viewer" / f) << "x";
    std::vector<uint8_t> pak;
    std::string error;
    const std::string text = "bought";
    CHECK(ge::vfs::write_pak({{"maps/own.bsp", {text.begin(), text.end()}}}, &pak, &error));
    std::ofstream(dir / "viewer" / "pak0.pak", std::ios::binary)
        .write(reinterpret_cast<const char*>(pak.data()), static_cast<std::streamsize>(pak.size()));
    std::ofstream(dir / "free" / "maps" / "open.bsp") << "free map";
    std::ofstream(dir / "free" / "sound" / "a.wav") << "free sound";
    CHECK(archive_open(archive, (dir / "archive").string(), error));
    site.archive = &archive;
    site.viewer_dir = (dir / "viewer").string();
    site.free_dir = (dir / "free").string();
  }
  ~Fixture() { ge::test::clear_dir(dir); }

  ge::web::FileList list(const std::string& map) {
    Answer a;
    const HubSpec s = spec();
    CHECK(content_answer("/content/map/" + map + ".files", site, a, &s) && a.code == 200);
    ge::web::FileList out;
    std::string error;
    CHECK(ge::web::read_file_list(a.body, out, error));
    return out;
  }
};

}  // namespace

TEST(the_files_page_has_a_row_a_game) {
  Answer a;
  CHECK(files_answer(spec(), {}, "/files/?x=1", a) && a.code == 200);
  CHECK(has(a.body, "data-game=\"test_game\" data-folders=\"base more\""));
  CHECK(has(a.body, "never sent to the hub"));
  CHECK(has(nav(spec(), "Your files"), "href=\"/files\" class=\"on\""));
  HubSpec none;
  CHECK(!files_answer(none, {}, "/files", a) && !has(nav(none, ""), "/files"));
}

TEST(a_free_hub_sends_the_free_files_and_names_the_rest) {
  Fixture f;
  const ge::web::FileList open = f.list("open");
  // What it lacks by name, and every folder, of which the visitor may have more.
  CHECK(open.free && open.need.empty());
  CHECK(open.own == std::vector<std::string>({"gfx/", "sound/b.wav"}));
  bool map = false;
  for (const auto& l : open.files) map |= l.name == "maps/open.bsp";
  CHECK(map);
  // A map it lacks: the visitor's to bring, though the pack beside the viewer has it.
  const ge::web::FileList own = f.list("own"), other = f.list("other");
  CHECK(own.need == std::vector<std::string>({"maps/own.bsp"}));
  CHECK(own.pack != other.pack);
}

TEST(a_viewers_file_is_sent_again_only_when_it_changed) {
  Fixture f;
  Site site = f.site;
  const Poller p;
  const auto put = [&](const std::string& text) {
    std::ofstream(fs::path(site.viewer_dir) / "v.js", std::ios::binary) << text;
  };
  put("one");
  Answer a;
  CHECK(watch_answer(p, spec(), "/viewer/v.js", 0, site, a) && a.code == 200 && a.body == "one");
  CHECK(!a.etag.empty() && a.whole == 3 && a.max_age_s == 0);
  site.have = a.etag;
  CHECK(watch_answer(p, spec(), "/viewer/v.js", 0, site, a) && a.code == 304 && a.body.empty());
  put("another");
  CHECK(watch_answer(p, spec(), "/viewer/v.js", 0, site, a) && a.code == 200);
  CHECK(a.body == "another" && a.etag != site.have);
}

TEST(nothing_kept_while_it_sent_everything_is_served) {
  Fixture f;
  Site all = f.site;
  all.free_dir.clear();
  ContentPack pack;
  std::string error;
  CHECK(map_content(all, spec(), "own", pack, error));
  Answer a;
  CHECK(content_answer("/" + content_path(pack.sha), all, a) && a.code == 200);
  CHECK(a.lock == pack.sha);
  CHECK(content_answer("/" + content_path(pack.sha), f.site, a) && a.code == 404);
  const Poller p;
  CHECK(watch_answer(p, spec(), "/viewer/pak0.pak", 0, all, a) && a.code == 200);
  CHECK(a.lock == ge::web::viewer_lock_id("pak0.pak"));
  CHECK(watch_answer(p, spec(), "/viewer/pak0.pak", 0, f.site, a) && a.code == 404);
}

TEST(a_visitor_plays_a_map_of_their_own) {
  Fixture f;
  f.site.locked = true;
  Answer a;
  const Poller p;
  CHECK(watch_answer(p, spec(), "/play", 0, f.site, a) && has(a.body, "name=\"map\""));
  CHECK(watch_answer(p, spec(), "/play?map=own", 0, f.site, a) && a.code == 200);
  CHECK(has(a.body, "--play=own") && has(a.body, "geLocked:true,geOwnGame:\"test_game\""));
  CHECK(has(a.body, "href=\"/files\">Your files</a>"));
  CHECK(!has(a.body, "/viewer/pak0.pak"));
  CHECK(watch_answer(p, spec(), "/play?map=../x", 0, f.site, a) && a.code == 404);
  f.site.free_dir.clear();
  CHECK(watch_answer(p, spec(), "/play/none", 0, f.site, a) && a.code == 404);
}

TEST(hub_download_is_checked_and_acted_on) {
  Fixture f;
  HubOptions o;
  std::string error;
  o.viewer = "v";
  CHECK(hub_download_ready(o, error) && has(hub_download_warning(o), "hub_download 0"));
  o.ip = "127.0.0.1";
  CHECK(hub_download_warning(o).empty());
  o.download = 2;
  CHECK(!hub_download_ready(o, error) && has(error, "hub_free names no folder"));
  o.free = f.site.free_dir;
  o.content = "/games";
  o.archive = f.archive.dir;
  o.map_backends[""] = "https://maps.example";
  f.list("open");
  const fs::path index = fs::path(content_dir(f.site)) / "content" / "map-open.txt";
  CHECK(fs::exists(index));
  CHECK(hub_download_ready(o, error) && o.content == o.free && o.map_backends[""].empty());
  CHECK(!fs::exists(index));
  // A folder with a name the game reads as a word of its own is handed on in full.
  const fs::path was = fs::current_path();
  fs::create_directories(f.dir / "local");
  fs::current_path(f.dir);
  o.free = "local";
  CHECK(hub_download_ready(o, error) && fs::path(o.content).is_absolute() && o.content == o.free);
  fs::current_path(was);
  // 0: out of an empty folder, whatever hub_free says.
  o.download = 0;
  CHECK(hub_download_ready(o, error) && fs::is_empty(o.content) && o.content == o.free);
  CHECK(hub_download_warning(o).empty());
  std::ofstream(fs::path(o.content) / "pak0.pak") << "x";
  CHECK(!hub_download_ready(o, error) && has(error, "not an empty folder"));
}
