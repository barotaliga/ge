// Shooter's Edge's main menu over files: enhanced pictures drawn at the classic sizes; OPTIONS ▸
// SCREENSHOTS looking through the screenshots and deleting one after asking; DEMOS listing a
// folder's recordings, refusing one the check refuses and playing one it passes, and the recordings
// inside the packs under a place of their own.
//
// ge:summary Tests the main menu's file pages: enhanced pictures, screenshots, demos in folders and
// ge:summary packs
// ge:keywords test menu enhanced-pictures screenshots gallery menu_screenshots demos menu_demos
// ge:keywords take_demo
// ge:skill ui testing

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>
#include "check.hpp"
#include "console/console.hpp"
#include "console/view.hpp"
#include "forward/routes.hpp"
#include "lab/png.hpp"
#include "net/sim_network.hpp"
#include "net/tcp_socket.hpp"
#include "net/transport.hpp"
#include "shooters_edge/classic/rulesets.hpp"
#include "shooters_edge/menu/classic_art.hpp"
#include "shooters_edge/menu/classic_console.hpp"
#include "shooters_edge/menu/classic_view.hpp"
#include "shooters_edge/menu/episodes.hpp"
#include "shooters_edge/menu/figures.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/q1/menu/q1_carved_letters.hpp"
#include "shooters_edge/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/q2/menu/q2_pages.hpp"
#include "shooters_edge/q2/menu/q2_plate_letters.hpp"
#include "ui/raster.hpp"
#include "vfs/pak.hpp"
#include "vfs/search.hpp"

namespace {

namespace sm = shooters_edge::menu;

using namespace ge::ui;

// A console like the window's: the commands the menu's rows need, the mouse's cvars.
struct World {
  ge::console::Console con;
  std::vector<std::string> ran;
  double sensitivity = 0.066;
  bool invert = false;
  std::string hud = "classic";
  World() {
    for (const char* c : {"map", "sv", "quit", "toggleconsole"})
      con.add_command(c, "", [this, c](ge::console::Console&, const ge::console::Args& a) {
        ran.push_back(std::string(c) + (a.size() > 1 ? " " + a.rest(0) : ""));
      });
    con.cvars().bind({.name = "sensitivity", .fallback = "0.066"}, &sensitivity);
    con.cvars().bind({.name = "m_invert", .fallback = "0", .kind = ge::console::CvarKind::boolean},
                     &invert);
    con.cvars().bind(
        {.name = "hud_style", .fallback = "classic", .kind = ge::console::CvarKind::text}, &hud);
  }
};

const Item* item(const Menu& m, std::string_view page, std::string_view id) {
  const Page* p = m.page(page);
  return p ? p->find(id) : nullptr;
}

sm::FindFile fixture_find(const std::map<std::string, std::vector<uint8_t>, std::less<>>& files) {
  return [&files](std::string_view path, std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(path);
    if (it == files.end()) return {};
    return it->second;
  };
}

}  // namespace

TEST(enhanced_pictures_draw_at_the_classic_sizes) {
  // An upgrade with four times the pixels for the glyph sheet and the main strip; every other
  // picture is the pack's, scaled up nearest to the same density.
  const auto files = sm::q1_menu_fixture_files();
  std::vector<std::string> asked;
  const sm::PictureUpgrade upgrade = [&asked](std::string_view name, int w, int h, Image* out) {
    asked.emplace_back(name);
    if (name != "conchars" && name != "gfx/mainmenu") return uint32_t{0};
    *out = make_image(w * 4, h * 4, {1, 1, 1, 1});
    return uint32_t{4};
  };
  sm::ClassicArt plain, art;
  std::string error;
  CHECK_MSG(sm::load_q1_menu_art(fixture_find(files), &plain, &error), error);
  CHECK_MSG(sm::load_q1_menu_art(fixture_find(files), &art, &error, upgrade), error);
  CHECK(art.density == 4 && plain.density == 1);
  CHECK(art.glyphs.width == 512 && art.glyphs.height == 512);
  // The pictures by the cache's names: the gfx/ pictures under gfx/, the wad's by their own.
  CHECK(std::find(asked.begin(), asked.end(), "gfx/qplaque") != asked.end());
  CHECK(std::find(asked.begin(), asked.end(), "num_0") != asked.end());
  for (std::string_view n : sm::q1_menu_picture_names()) {
    const Image* a = art.find(n);
    const Image* p = plain.find(n);
    CHECK_MSG(a != nullptr && p != nullptr && a->width == 4 * p->width &&
                  art.width_of(*a) == static_cast<float>(p->width),
              std::string(n));
  }
  // The same layout as the pack's own.
  World w;
  sm::GameMenu g;
  g.add_cvars(w.con);
  sm::Host host{.console = &w.con, .maps = {"start", "e1m1"}};
  g.set_art(std::move(art));
  g.show(host, "main");
  const sm::ClassicLayout a = sm::layout_classic(g.main(), g.art(), 1280, 720);
  const sm::ClassicLayout b = sm::layout_classic(g.main(), plain, 1280, 720);
  CHECK(a.items.size() == b.items.size() && a.items[0].w == b.items[0].w);
  DrawList dl;
  dl.begin(1280, 720);
  g.draw(dl, 1280, 720, 0.25);
  for (const std::string& p : g.problems()) CHECK_MSG(false, p);
}

TEST(screenshots_page_looks_through_and_deletes_the_screenshots) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_se_menu_gallery";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir, ec);
  for (const char* name :
       {"shooters_edge-2026-11-05-101500.png", "shooters_edge-2026-11-05-101501.png"}) {
    const std::vector<uint8_t> rgba(size_t{32} * 18 * 4, 200);
    CHECK(ge::lab::write_file((dir / name).string(), ge::lab::encode_png_rgb(32, 18, rgba)));
  }
  World w;
  w.con.add_command("screenshot", "", [](ge::console::Console&, const ge::console::Args&) {});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.set_screenshots(dir.string());
  sm::Host host{.console = &w.con, .maps = {"start"}};
  g.show(host, "options");
  CHECK(!item(g.main(), "options", "screenshots")->disabled);  // lit: the console has `screenshot`
  CHECK(g.main().focus("screenshots"));
  MenuInput accept;
  accept.accept = true;
  g.update(accept, false, host, 0.016);
  CHECK(g.in_gallery() && g.gallery().count() == 2);
  CHECK(g.gallery().current()->name == "shooters_edge-2026-11-05-101501.png");  // newest first
  for (const auto& [width, height] :
       {std::pair{1280, 720}, std::pair{390, 844}, std::pair{844, 390}}) {
    DrawList dl;
    dl.begin(width, height);
    g.draw(dl, width, height, 0);
    for (const std::string& p : g.problems()) CHECK_MSG(false, p);
  }
  MenuInput del;
  del.del = true;
  g.update(del, false, host, 0.016);
  CHECK(g.gallery().mode() == ge::capture::GalleryMode::confirm);
  g.update(accept, false, host, 0.016);
  CHECK(g.gallery().count() == 1 && !fs::exists(dir / "shooters_edge-2026-11-05-101501.png"));
  MenuInput back;
  back.back = true;
  g.update(back, false, host, 0.016);
  CHECK(!g.in_gallery() && g.open() && g.main().top().id == "options");
  w.con.execute("menu_screenshots");
  g.update({}, false, host, 0.016);
  CHECK(g.open() && g.in_gallery());
}

TEST(demos_lists_a_folder_s_recordings_and_plays_one_that_checks) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_se_menu_demos";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir / "older");
  for (const char* name : {"good.mvd.gz", "bad.dem", "notes.zip", "readme.txt"})
    std::ofstream(dir / name) << name;
  const std::vector<std::string> kExt = {".mvd", ".dem"};
  World w;
  w.con.add_command("playdemo", "", [](ge::console::Console&, const ge::console::Args&) {});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.demos().set_extensions(kExt);
  g.demos().set_game_places({{"GAME", dir.string()}});
  std::vector<std::string> checked;
  g.demos().set_check([&](const std::string& path, std::string& facts, std::string& why) {
    checked.push_back(path);
    if (path.ends_with("bad.dem")) {
      why = "not a demo: no format starts like this";
      return false;
    }
    facts = "MULTIVIEW";
    return true;
  });
  sm::Host host{.console = &w.con};
  g.show(host);
  CHECK(!item(g.main(), "main", "demos")->disabled);  // lit: the console has `playdemo`
  CHECK(g.main().focus("demos"));
  MenuInput accept;
  accept.accept = true;
  g.update(accept, false, host, 0.016);
  CHECK(g.in_demos());
  // The game's folder first: `..`, the folder, the two recordings; never the zip of nothing or
  // the readme.
  const auto& rows = g.demos().browser().entries();
  CHECK(rows.size() == 4);
  CHECK(rows[1].name == "older" && rows[1].folder);
  for (const auto& [width, height] :
       {std::pair{1280, 720}, std::pair{390, 844}, std::pair{844, 390}}) {
    DrawList dl;
    dl.begin(width, height);
    g.draw(dl, width, height, 0);
    for (const std::string& p : g.problems()) CHECK_MSG(false, p);
  }
  // The arrows to the row named `name`.
  const auto select = [&](std::string_view name) {
    int at = -1;
    for (size_t i = 0; i < rows.size(); i++)
      if (rows[i].name == name) at = static_cast<int>(i);
    CHECK(at >= 0);
    for (int guard = 0; guard < 8 && g.demos().browser().selected() != at; guard++) {
      MenuInput step;
      (g.demos().browser().selected() < at ? step.down : step.up) = true;
      g.update(step, false, host, 0.016);
    }
    CHECK(g.demos().browser().selection()->name == name);
  };
  // A file the check refuses: the reason shown, nothing played, the page still up.
  select("bad.dem");
  g.update(accept, false, host, 0.016);
  CHECK(g.in_demos() && g.take_demo().empty());
  CHECK(g.demos().browser().note().find("not a demo") == 0);
  // One it passes: handed to the window, the menu closed, the folder kept for next time.
  select("good.mvd.gz");
  CHECK(g.demos().browser().note().empty());
  g.update(accept, false, host, 0.016);
  CHECK(!g.open());
  CHECK(g.take_demo() == (dir / "good.mvd.gz").string());
  CHECK(w.con.cvars().find("menu_demo_dir")->value == dir.string());
  // `menu_demos` opens it again, on that folder; BACKSPACE goes up a folder; ESC back to the root.
  w.con.execute("menu_demos");
  g.update({}, false, host, 0.016);
  CHECK(g.open() && g.in_demos() && g.demos().browser().dir() == dir.string());
  MenuInput del;
  del.del = true;
  g.update(del, false, host, 0.016);
  CHECK(g.demos().browser().dir() == dir.parent_path().string());
  CHECK(g.demos().browser().selection()->name == dir.filename().string());
  MenuInput back;
  back.back = true;
  g.update(back, false, host, 0.016);
  CHECK(!g.in_demos() && g.open() && g.main().top().id == "main");
  fs::remove_all(dir, ec);
}

TEST(demos_lists_the_recordings_inside_the_packs_under_a_place_of_their_own) {
  namespace fs = std::filesystem;
  const fs::path dir = fs::temp_directory_path() / "ge_se_menu_packed_demos";
  std::error_code ec;
  fs::remove_all(dir, ec);
  fs::create_directories(dir / "game");
  fs::create_directories(dir / "home");
  World w;
  w.con.add_command("playdemo", "", [](ge::console::Console&, const ge::console::Args&) {});
  sm::GameMenu g;
  g.add_cvars(w.con);
  g.demos().set_extensions({".dem"});
  g.demos().set_game_places({{"GAME", (dir / "game").string()}});
  g.demos().set_player_places({{"HOME", (dir / "home").string()}});
  g.demos().set_packed({{.name = "one.dem", .path = "demos/one.dem", .bytes = 2048},
                        {.name = "two.dem", .path = "demos/two.dem", .bytes = 4096}});
  int checks = 0;
  g.demos().set_check([&](const std::string&, std::string&, std::string&) {
    checks++;
    return true;
  });
  sm::Host host{.console = &w.con};
  w.con.execute("menu_demos");
  g.update({}, false, host, 0.016);
  CHECK(g.in_demos() && !g.demos().in_packs());
  // PACKS stands after the game's places; RIGHT from the game's folder lists it.
  const std::vector<std::string> names = {"GAME", "PACKS", "HOME"};
  CHECK(g.demos().place_names() == names && g.demos().place() == 0);
  MenuInput right, left, down, accept;
  right.right = true, left.left = true, down.down = true, accept.accept = true;
  g.update(right, false, host, 0.016);
  CHECK(g.demos().in_packs() && g.demos().place() == 1 && g.demos().rows().size() == 2);
  for (const auto& [width, height] :
       {std::pair{1280, 720}, std::pair{390, 844}, std::pair{844, 390}}) {
    DrawList dl;
    dl.begin(width, height);
    g.draw(dl, width, height, 0);
    for (const std::string& p : g.problems()) CHECK_MSG(false, p);
  }
  // On to the next folder and back; the row chosen in the packs is kept.
  g.update(down, false, host, 0.016);
  g.update(right, false, host, 0.016);
  CHECK(!g.demos().in_packs() && g.demos().place() == 2);
  g.update(left, false, host, 0.016);
  CHECK(g.demos().in_packs() && g.demos().selection()->name == "two.dem");
  // ENTER plays it by its name in the packs, unchecked, and no folder is remembered for it.
  g.update(accept, false, host, 0.016);
  CHECK(!g.open() && g.take_demo() == "demos/two.dem" && checks == 0);
  CHECK(w.con.cvars().find("menu_demo_dir")->value.empty());
  // With nothing packed there is no such place.
  g.demos().set_packed({});
  w.con.execute("menu_demos");
  g.update({}, false, host, 0.016);
  CHECK(g.demos().place_names().size() == 2);
  g.update(right, false, host, 0.016);
  CHECK(!g.demos().in_packs() && g.demos().place() == 1);
  fs::remove_all(dir, ec);
}
