// LOAD and SAVE opened by a console command (games/shooters_edge/menu/game_menu.hpp): the page
// says it is coming before the frame that opens it, so the window reads the slots' lines first.
//
// Then a save's picture: the first file the game names that its files hold, on the save's row.
//
// ge:summary Tests LOAD opened by a command (the slots' lines read first) and the saves' pictures
// ge:keywords test menu load-game save-slots menu_load pushmenu toggling save-picture
// ge:skill ui testing
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "assets/tga.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "save/file.hpp"
#include "save/picture.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
#include "shooters_edge/menu/save_pictures.hpp"
#include "shooters_edge/q2/menu/q2_pages.hpp"

namespace sm = shooters_edge::menu;

// A page a command opens (`menu_load`, `pushmenu loadgame`) says so before the frame that opens
// it, so the window reads the slots' lines first and a save made since shows.
TEST(a_command_opening_load_lets_the_window_read_the_slots_first) {
  ge::console::Console con;
  sm::GameMenu g;
  g.add_cvars(con);
  g.set_table(sm::q2_menu());
  sm::Host host{.console = &con, .table = &sm::q2_menu()};
  host.saves.assign(sm::slot_names(sm::q2_menu()).size(), {});
  CHECK(!g.toggling());
  for (const char* line : {"menu_load", "pushmenu loadgame"}) {
    con.execute(line);
    CHECK_MSG(g.toggling(), line);
    host.saves[3] = "the outer base";  // what the window reads when it is told
    g.update({}, false, host, 0.016);
    CHECK(!g.toggling() && g.open() && g.main().top().id == "load");
    const ge::ui::Page* load = g.main().page("load");
    const ge::ui::Item* slot = load != nullptr ? load->find("save3") : nullptr;
    CHECK(slot != nullptr && slot->text == "the outer base");
    g.hide();
    host.saves[3].clear();
  }
}

namespace {

std::vector<std::string> pictures_of(std::string_view slot, std::string_view line) {
  return {"shots/" + std::string(slot) + ".tga", "shots/" + std::string(line) + ".tga"};
}

void put_picture(const std::filesystem::path& file, int size) {
  std::filesystem::create_directories(file.parent_path());
  const std::vector<uint8_t> tga = ge::assets::encode_tga(
      {size, size, std::vector<uint8_t>(static_cast<size_t>(size * size * 4), 255)});
  std::ofstream(file, std::ios::binary)
      .write(reinterpret_cast<const char*>(tga.data()), static_cast<std::streamsize>(tga.size()));
}

}  // namespace

TEST(a_saves_row_carries_the_first_picture_its_game_names_that_the_files_hold) {
  const std::filesystem::path root =
      std::filesystem::temp_directory_path() / "se_menu_save_pictures";
  std::filesystem::remove_all(root);
  put_picture(root / "id1" / "shots" / "save1.tga", 4);
  put_picture(root / "id1" / "shots" / "base.tga", 8);
  ge::classic::content::SearchPath files;
  std::string error;
  CHECK_MSG(ge::vfs::add_directory(&files.vfs, (root / "id1").string(), "id1", &error), error);

  ge::console::Console con;
  sm::GameMenu g;
  g.add_cvars(con);
  sm::MenuTable table = sm::q2_menu();
  table.save_pictures = pictures_of;
  g.set_table(table, files);
  sm::Host host{.console = &con, .table = &table};
  host.saves.assign(sm::slot_names(table).size(), {});
  host.saves[1] = "base";  // its own picture
  host.saves[2] = "base";  // the one that stands in
  host.saves[3] = "cave";  // none
  g.show(host, "load");
  const auto size = [&](const char* id) {
    const ge::ui::Image* p = g.main().page("load")->find(id)->picture;
    return p != nullptr ? p->width : 0;
  };
  CHECK(size("save1") == 4 && size("save2") == 8 && size("save3") == 0 && size("save4") == 0);
  const ge::ui::Image* kept = g.main().page("load")->find("save2")->picture;
  host.saves[1].clear();
  g.show(host, "load");
  CHECK(size("save1") == 0 && g.main().page("load")->find("save2")->picture == kept);

  // The picture the save itself holds comes before the files the game names, and a save written
  // again shows its new one.
  files.own = (root / "own").string();
  const auto save = [&](int width, int height) {
    std::vector<uint8_t> bytes;
    ge::save::FileWriter w(bytes, {});
    const std::vector<uint8_t> rgba(static_cast<size_t>(width * height * 4), 128);
    ge::save::put_picture(w, width, height, rgba);
    CHECK_MSG(w.finish(&error), error);
    CHECK_MSG(ge::classic::content::write_save(files, "save1", bytes, error), error);
  };
  save(40, 20);
  host.saves[1] = "base";
  g.show(host, "load");
  CHECK(size("save1") == 40 && size("save2") == 8);
  save(48, 20);
  g.show(host, "load");
  CHECK(size("save1") == 48);
  table.save_pictures = nullptr;
  g.set_table(table, files);
  g.show(host, "load");
  CHECK(size("save1") == 0 && size("save2") == 0 && !g.keeps_save_pictures());
  // A game that names no files shows them once its setting is on; it is off by default.
  sm::add_save_pictures_cvar(con.cvars());
  g.show(host, "load");
  CHECK(size("save1") == 0 && !g.keeps_save_pictures());
  con.execute("scr_savepictures 1");
  g.show(host, "load");
  CHECK(size("save1") == 48 && size("save2") == 0 && g.keeps_save_pictures());
  std::filesystem::remove_all(root);
}

TEST(a_classic_page_s_room_for_a_picture_is_beside_or_under_its_rows) {
  ge::ui::Image shot;
  shot.width = 320, shot.height = 200;
  shot.rgba.assign(size_t{320} * 200 * 4, 0);
  // Rows down the left half: the picture stands right of them, in its own shape.
  const ge::ui::Rect beside = sm::save_picture_box({{100, 100, 400, 500}, {}}, shot, 1280, 720);
  CHECK(beside.x >= 500 && beside.x + beside.w <= 1280 && beside.w > 128);
  CHECK(beside.w * 200 > beside.h * 319 && beside.w * 200 < beside.h * 321);
  // Rows across the top: under them.
  const ge::ui::Rect under = sm::save_picture_box({{20, 20, 1240, 200}}, shot, 1280, 720);
  CHECK(under.y >= 220 && under.y + under.h <= 720 && under.w > 128);
  // Rows over the whole window leave no room.
  CHECK(sm::save_picture_box({{0, 0, 1280, 720}}, shot, 1280, 720).w == 0);
}
