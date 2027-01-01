// engine/hub/finer.hpp and busy_strip.hpp: a plain pack's finer files. The first ask waits while
// the game is asked off the pages' thread; the list grows while there is more; a hub started again
// answers from what it kept; a bad name is left out; the button stands only where a game makes
// some; what the hub is busy with is on its pages while it runs and leaves no trace after.
//
// ge:summary Test: finer files listed by the hub, asked again while more comes, the busy strip
// ge:keywords test hub finer files list more wait restart names busy strip button
// ge:skill net testing
#include "hub/finer.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "check.hpp"
#include "hub/archive.hpp"
#include "hub/busy_strip.hpp"
#include "hub/content.hpp"
#include "hub/http.hpp"
#include "hub/pages.hpp"
#include "mod/sha256.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "web/file_list.hpp"
#include "web/finer.hpp"

using namespace ge::hub;
namespace fs = std::filesystem;
namespace gw = ge::web;

namespace {

using Bytes = std::vector<uint8_t>;
using Files = std::vector<std::pair<std::string, Bytes>>;
bool has(const std::string& s, const std::string& part) { return s.find(part) != s.npos; }

struct Fixture {
  fs::path dir = fs::temp_directory_path() / "ge-hub-finer-test";
  HubSpec s;
  Archive archive;
  Site site;
  Files made;  // what the game has made so far
  bool any = true, more = true;
  int asked = 0;
  std::vector<std::string> names;
  std::string sha;  // the map's plain pack

  Fixture() {
    ge::test::clear_dir(dir);
    fs::create_directories(dir / "viewer");
    std::string error;
    Bytes pak;
    CHECK(
        ge::vfs::write_pak({{"maps/yard.bsp", {1, 2}}, {"textures/wall.wal", {3}}}, &pak, &error));
    std::ofstream(dir / "viewer" / "pak0.pak", std::ios::binary)
        .write(reinterpret_cast<const char*>(pak.data()), std::streamsize(pak.size()));
    std::ofstream(dir / "viewer" / "arcade_play.js") << "// the loader\n";
    CHECK(archive_open(archive, (dir / "archive").string(), error));
    s.game = "The Arcade";
    s.id = "arcade";
    s.map_files = [](std::string_view, const ge::vfs::SearchPath&, std::vector<std::string>& n,
                     std::string&) {
      n = {"maps/yard.bsp", "textures/wall.wal"};
      return true;
    };
    s.finer_files = [this](std::string_view game, std::span<const std::string> n, Files& out,
                           bool& m) {
      CHECK(game.empty());
      asked++;
      names.assign(n.begin(), n.end());
      out = made;
      m = more;
      return any;
    };
    site.archive = &archive;
    site.viewer_dir = (dir / "viewer").string();
    ContentPack pack;
    CHECK(map_content(site, s, "yard", pack, error));
    sha = pack.sha;
  }
  ~Fixture() { fs::remove_all(dir); }

  Answer list(Finer& f, int64_t at = 0) {
    site.finer = &f;
    site.unix_s = at;
    Answer a;
    CHECK(finer_answer(gw::finer_url(sha), site, a));
    return a;
  }
};

gw::FileList read(const Answer& a) {
  gw::FileList l;
  std::string error;
  CHECK(a.code == 200 && gw::read_file_list(a.body, l, error));
  return l;
}

}  // namespace

TEST(the_list_waits_grows_and_is_kept) {
  Fixture f;
  const std::string archive = (f.dir / "archive").string();
  {
    Finer finer(f.s, archive, false);
    gw::ListWait wait;
    Answer a = f.list(finer);
    CHECK(a.code == 202 && gw::read_list_wait(a.body, wait) && f.asked == 0);
    CHECK(finer.ask_waiting() == 1 && f.names.size() == 2);
    CHECK(f.list(finer, 1).code == 202 && finer.ask_waiting() == 0);  // none yet: not at once again

    Bytes noise(4000);  // does not shrink: kept as it is
    uint32_t x = 1;
    for (uint8_t& b : noise) b = static_cast<uint8_t>((x = x * 1664525u + 1013904223u) >> 24);
    f.made = {{"textures/wall.png", noise}, {"gfx/board.tga", Bytes(9000, 5)}};
    CHECK(f.list(finer, kFinerAgainS).code == 202 && finer.ask_waiting() == 1);
    gw::FileList l = read(f.list(finer, kFinerAgainS + 1));
    CHECK(l.more && l.pack.empty() && l.files.size() == 2);
    // Each file is served by its hash as the page takes it, the one packed and the other not.
    for (size_t i = 0; i < 2; i++) {
      Answer one;
      CHECK(content_answer(gw::file_url(l.files[i].sha), f.site, one) && one.code == 200);
      CHECK((one.body.size() == l.files[i].bytes) == (i == 0));
      Bytes plain;
      CHECK(gw::plain_file(l.files[i], Bytes(one.body.begin(), one.body.end()), plain));
      CHECK(plain == f.made[i].second);
    }
    CHECK(has(finer.take_said().at(0), "2 finer files"));
    f.made.push_back({"textures/door.png", {9}});
    f.more = false;
    f.list(finer, 3 * kFinerAgainS);
    finer.ask_waiting();
    l = read(f.list(finer, 5 * kFinerAgainS));
    CHECK(!l.more && l.files.size() == 3 && finer.ask_waiting() == 0);  // whole: not asked again
  }
  // The hub started again: the kept list at once, and the game asked behind it.
  f.made.push_back({"textures/sky.png", {8}});
  Finer finer(f.s, archive, false);
  CHECK(read(f.list(finer)).files.size() == 3 && finer.ask_waiting() == 1);
  CHECK(read(f.list(finer)).files.size() == 4);
}

TEST(none_bad_names_and_other_paths) {
  Fixture f;
  f.any = false;
  Finer none(f.s, (f.dir / "archive").string(), false);
  f.list(none);
  none.ask_waiting();
  CHECK(f.list(none, 1000).code == 404 && none.ask_waiting() == 0);

  f.any = true;
  f.more = false;
  f.made = {{"../up.png", {1}}, {std::string(56, 'a'), {1}}, {"/etc/x", {1}},
            {"a\nb", {1}},      {std::string(55, 'b'), {1}}, {std::string(55, 'b'), {2}}};
  Finer finer(f.s, (f.dir / "archive").string(), false);
  f.list(finer);
  finer.ask_waiting();
  CHECK(read(f.list(finer)).files.size() == 1);
  CHECK(has(finer.take_said().at(0), "5 finer files left out"));

  Answer a;
  CHECK(finer_answer("/content/" + std::string(64, '0') + ".finer", f.site, a) && a.code == 404);
  CHECK(!finer_answer("/content/" + f.sha + ".files", f.site, a));
  CHECK(!finer_answer("/content/../../" + f.sha + ".finer", f.site, a));
  f.site.finer = nullptr;
  CHECK(finer_answer(gw::finer_url(f.sha), f.site, a) && a.code == 404);
}

TEST(the_worker_asks_off_the_pages_thread) {
  Fixture f;
  f.more = false;
  f.made = {{"textures/wall.png", {1, 2, 3}}};
  Finer finer(f.s, (f.dir / "archive").string());
  Answer a = f.list(finer);
  for (int i = 0; i < 500 && a.code == 202; i++) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
    a = f.list(finer);
  }
  CHECK(read(a).files.size() == 1);
}

TEST(the_flag_and_the_settings_row_stand_where_a_game_makes_some) {
  Fixture f;
  Poller p;
  std::string page = hub_answer(p, f.s, "/play/yard", 0, f.site).body;
  CHECK(!has(page, "id=\"finer\"") && has(page, "--finer") && has(page, "saveData"));
  CHECK(has(page, "class=\"tools top\"") && has(page, "href=\"/settings\""));
  page = hub_answer(p, f.s, "/settings", 0, f.site).body;  // its one row, for a game with no other
  CHECK(has(page, "Upscaled graphics") && has(page, "localStorage.setItem(\"finer\""));
  f.s.finer_files = nullptr;
  page = hub_answer(p, f.s, "/play/yard", 0, f.site).body;
  CHECK(has(page, "id=\"theatre\"") && !has(page, "--finer") && !has(page, "/settings"));
  CHECK(hub_answer(p, f.s, "/settings", 0, f.site).code == 404);
}

TEST(the_strip_says_what_runs_and_leaves_no_trace) {
  Answer a;
  a.type = "text/html";
  a.body = "<main></main><footer>x</footer>";
  const std::string bare = a.body;
  show_busy(a, {});
  CHECK(a.body == bare);
  show_busy(a, {{"Upscaling <Alpha>'s textures", 0.426}, {"Reading demos", -1}});
  CHECK(has(a.body, "&lt;Alpha&gt;") && has(a.body, "value=\"42\"") && has(a.body, "42%"));
  CHECK(has(a.body, "Reading demos</span><progress></progress>"));
  CHECK(a.body.find("id=\"busy\"") < a.body.find("<footer>"));
  Answer game;  // a page with the game on it watches from the start
  game.type = "text/html";
  game.body = "<script>Module.geFiner=true</script><footer>x</footer>";
  show_busy(game, {});
  CHECK(has(game.body, "id=\"busy\" role=\"status\" hidden"));
  Answer rows;
  CHECK(busy_answer("/busy", {}, rows) && rows.code == 200 && rows.body.empty());
  CHECK(!busy_answer("/busy2", {}, rows));
}
