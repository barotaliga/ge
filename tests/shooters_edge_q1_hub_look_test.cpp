// Quake's look on the hub's pages (games/shooters_edge/hub/looks.hpp) read whole from packs painted
// in code: its own glyph sheet brightened and still see-through between the letters, its console's
// picture, and a tile the packs lack left out.
//
// ge:summary Test: Quake's look for the hub's pages, read whole from fixture packs
// ge:keywords test hub skin look q1 letters conchars conback brightened
// ge:skill net classic testing
#include <filesystem>
#include <fstream>

#include "check.hpp"
#include "shooters_edge/games/q1/menu/q1_menu_art.hpp"
#include "shooters_edge/hub/cards.hpp"
#include "shooters_edge/hub/looks.hpp"

namespace fs = std::filesystem;
namespace hub = shooters_edge::hub;
using Bytes = std::vector<uint8_t>;

namespace {

void write(const fs::path& at, const Bytes& bytes) {
  fs::create_directories(at.parent_path());
  std::ofstream(at, std::ios::binary)
      .write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
}

struct Folder {
  fs::path at;
  explicit Folder(const char* name) : at(fs::temp_directory_path() / name) { fs::remove_all(at); }
  ~Folder() { fs::remove_all(at); }
};

}  // namespace

TEST(quake_s_look_wears_its_own_letters_brightened_and_its_console) {
  Folder dir("ge_hub_looks_q1");
  for (const auto& [name, bytes] : shooters_edge::menu::q1_menu_fixture_files())
    write(dir.at / "q1" / "id1" / name, bytes);
  ge::hub::GameSkin skin;
  ge::hub::CardLook board;
  std::string error;
  CHECK_MSG(hub::hub_skin(dir.at.string(), "q1", skin, error), error);
  CHECK(hub::hub_card_look(dir.at.string(), "q1", board, error));
  CHECK(skin.name == "Quake" && !skin.tint && !skin.smooth && !skin.banner_tiles);
  CHECK(skin.banner.width == 320 && skin.banner.height == 200);
  CHECK(skin.tile.width == 0);  // these packs have none: left out
  CHECK(skin.letters.width == board.charset.width);
  size_t brighter = 0, darker = 0, holes = 0;
  for (size_t i = 0; i < skin.letters.rgba.size(); i++) {
    if (i % 4 == 3)
      holes += skin.letters.rgba[i] == 0;
    else
      brighter += skin.letters.rgba[i] > board.charset.rgba[i],
          darker += skin.letters.rgba[i] < board.charset.rgba[i];
  }
  CHECK(brighter > 0 && darker == 0 && holes > 0);
}
