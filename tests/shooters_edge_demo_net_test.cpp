// games/shooters_edge/client/demo_net.hpp and demo_share.hpp: a relay on the loopback added by its
// address, its recordings listed among the player's own by what their names say, one fetched on
// ENTER into the game's folder and played, one that is not there told; and a recording copied
// under a name that says who played.
//
// ge:summary Test: demos on the net listed in DEMOS, fetched and played; one copied to share
// ge:keywords test demo-net demo_sources relay fetch play share_demo recording_ending add-site
// ge:skill net replay testing
#include "shooters_edge/client/demo_net.hpp"

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "net/address.hpp"
#include "net/file_server.hpp"
#include "shooters_edge/classic/content/recording_name.hpp"
#include "shooters_edge/client/demo_share.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "temp_dir.hpp"
#include "vfs/search.hpp"

namespace cl = shooters_edge::client;
namespace fs = std::filesystem;
namespace gn = ge::net;
namespace sm = shooters_edge::menu;
using ge::ui::MenuInput;

namespace {

struct TempDir {
  explicit TempDir(const char* name) : path(fs::temp_directory_path() / name) {
    ge::test::clear_dir(path);
    fs::create_directories(path);
  }
  ~TempDir() { ge::test::clear_dir(path); }
  TempDir(const TempDir&) = delete;
  TempDir& operator=(const TempDir&) = delete;
  fs::path path;
};

struct World {
  TempDir dir{"se_demo_net"};
  gn::FileServer server;
  ge::console::Console con;
  sm::GameMenu menu;
  sm::Host host{.console = &con};
  cl::DemoNet net;
  double now = 100;

  World() {
    con.add_command("playdemo", "", [](ge::console::Console&, const ge::console::Args&) {});
    menu.add_cvars(con);
    menu.demos().set_own_folder(dir.path.string());
    net.attach(con, menu.demos());
    net.show_game("q1", {".mvd"}, (dir.path / "net-demos").string());
  }
  bool serve() {
    std::string err;
    const bool ok = gn::file_server_open(
        server, gn::loopback_v4(0), {},
        [](const std::string& path, std::vector<uint8_t>& out) {
          const std::string names =
              "4on4_red_vs_blue[dm3]20261019-1608.mvd\r\nabc duel_ada_vs_gus[dm2]261018-2210.mvd\n"
              "gone[dm6].mvd\nnotes.txt\n";
          if (path == "demo_filenames.txt")  // the plain name is not there: the other is asked
            out.assign(names.begin(), names.end());
          else if (path.starts_with("demos/duel_ada_vs_gus"))
            out.assign(20000, 'd');
          else
            return false;
          return true;
        },
        err);
    if (!ok) ge::test::skip("no loopback TCP socket here: " + err);
    return ok;
  }
  void step(const MenuInput& in = {}) {
    menu.update(in, false, host, 0.016);
    gn::file_server_step(server, now);
    net.frame(now);
    now += 0.001;
  }
  template <class Done>
  bool until(Done done) {
    for (int i = 0; i < 200000; i++) {
      if (done()) return true;
      step();
    }
    return false;
  }
  void key(bool MenuInput::*k) {
    MenuInput in;
    in.*k = true;
    step(in);
  }
};

}  // namespace

TEST(a_relays_demos_are_listed_fetched_and_played) {
  World w;
  if (!w.serve()) return;
  sm::DemosPage& page = w.menu.demos();
  const std::string at = "127.0.0.1:" + std::to_string(w.server.listener.local.port);
  w.con.execute("menu_demos");
  w.step();
  w.key(&MenuInput::up);  // SELECT FOLDER, its ADD FROM THE NET
  w.key(&MenuInput::accept);
  w.key(&MenuInput::down);
  w.key(&MenuInput::accept);
  CHECK(page.wants_text());
  MenuInput typed;
  typed.typed = "relay:" + at;
  w.step(typed);
  CHECK_MSG(page.note() == "Its address: relay:" + at + "_", page.note());
  w.key(&MenuInput::accept);
  CHECK(!page.wants_text() && page.folders()[1].name == at && page.folders()[1].site);
  CHECK(w.con.cvars().find("demo_sources")->value == "relay:" + at);
  w.key(&MenuInput::back);
  CHECK(w.until([&] { return page.count() == 3; }));
  CHECK_MSG(page.line(0).who == "red vs blue" && page.line(0).map == "dm3", page.line(0).who);
  CHECK_MSG(page.line(1).who == "ada vs gus" && page.line(1).mode == "1on1", page.line(1).who);

  while (page.selected() < 0) w.key(&MenuInput::down);
  while (page.selected() < 1) w.key(&MenuInput::down);
  CHECK(page.selection_on_net());
  MenuInput share;
  share.letter = 'x';  // shared: fetched first, then what was asked, not played
  w.step(share);
  CHECK(w.until([&] { return page.in_panel(); }));
  CHECK(!page.selection_on_net() && w.menu.take_demo().empty());
  w.key(&MenuInput::back);
  w.key(&MenuInput::accept);
  std::string plays;
  CHECK(w.until([&] {
    plays = w.menu.take_demo();
    return !plays.empty();
  }));
  CHECK_MSG(plays.starts_with((w.dir.path / "net-demos").string()) && plays.ends_with(".mvd"),
            plays);
  CHECK(fs::file_size(plays) == 20000);

  w.con.execute("menu_demos");  // fetched: the player's own now
  w.step();
  CHECK(w.until([&] { return page.count() == 2; }));
  while (page.selected() < 1) w.key(&MenuInput::down);
  w.key(&MenuInput::accept);  // the one that is no longer there
  CHECK(w.until([&] { return page.note().starts_with("It could not be fetched"); }));
}

TEST(an_address_that_is_none_is_refused) {
  World w;
  CHECK(!w.net.add("  ").empty() && !w.net.add("not an address").empty());
  CHECK(w.net.add("hub.example.org").empty() && !w.net.add("hub.example.org").empty());
  CHECK(w.net.sites() == std::vector<std::string>{"hub:hub.example.org"});
  w.net.remove("hub:hub.example.org");
  CHECK(w.net.sites().empty());
}

TEST(a_demo_is_copied_under_its_proper_name) {
  CHECK(cl::recording_ending("a/b.c/x.mvd.gz") == ".mvd.gz");
  CHECK(cl::recording_ending("2026.10.19.dem") == ".dem" && cl::recording_ending("x").empty());
  TempDir dir{"se_demo_share"};
  const fs::path from = dir.path / "a.mvd.gz";
  std::ofstream(from) << "the match";
  sm::DemosShare share{.path = from.string(), .name = "2026-10-19_red_vs_blue_dm3_4on4"};
  std::string why;
  const ge::vfs::SearchPath files;
  const std::string one = cl::share_demo(share, files, dir.path / "shared", why);
  CHECK_MSG(fs::path(one).filename() == "2026-10-19_red_vs_blue_dm3_4on4.mvd.gz", one + why);
  const std::string two = cl::share_demo(share, files, dir.path / "shared", why);
  CHECK_MSG(fs::path(two).filename() == "2026-10-19_red_vs_blue_dm3_4on4_2.mvd.gz", two + why);
  share.path += ".gone";
  CHECK(cl::share_demo(share, files, dir.path / "shared", why).empty() && !why.empty());
}

TEST(our_own_names_are_read_too) {
  ge::replay::RecordingFacts f;
  CHECK(ge::classic::facts_from_name("2026-10-19_red_vs_dark_blue_dm3_4on4_pov-ada.mvd", f));
  CHECK(f.teams.size() == 2 && f.teams[1].name == "dark_blue" && f.map == "dm3");
  CHECK(f.mode == "4on4" && f.recorder == "ada" && f.start_s > 0);
  CHECK(!ge::classic::facts_from_name("mygame.mvd", f));
}
