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
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu.hpp"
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
  const ge::ui::Page& load = *g.main().page("load");
  const auto size = [&](const char* id) {
    const ge::ui::Image* p = load.find(id)->picture;
    return p != nullptr ? p->width : 0;
  };
  CHECK(size("save1") == 4 && size("save2") == 8 && size("save3") == 0 && size("save4") == 0);
  const ge::ui::Image* kept = load.find("save2")->picture;
  host.saves[1].clear();
  g.show(host, "load");
  CHECK(size("save1") == 0 && g.main().page("load")->find("save2")->picture == kept);
  std::filesystem::remove_all(root);
}
