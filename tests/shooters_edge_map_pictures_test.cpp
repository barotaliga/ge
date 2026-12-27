// The maps' pictures for the menus (client/map_pictures.hpp): one kept on the disk is read once the
// map is rested on, a map the files lack has none, and a map's name is never a path.
//
// ge:summary MapPictures: the kept picture read after a rest, missing maps, hostile names
// ge:keywords map-pictures map_pictures kept-picture rest hostile-name
// ge:skill shooter ui
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "check.hpp"
#include "lab/png.hpp"
#include "shooters_edge/client/map_pictures.hpp"
#include "vfs/search.hpp"

namespace fs = std::filesystem;
namespace cl = shooters_edge::client;

TEST(a_kept_picture_is_read_once_its_map_is_rested_on) {
  const fs::path dir = fs::temp_directory_path() / "se_map_pictures_test";
  fs::remove_all(dir);
  fs::create_directories(dir / "game" / "maps");
  std::ofstream(dir / "game" / "maps" / "halls.bsp") << "a map";
  cl::SearchPath files;
  std::string error;
  CHECK(ge::vfs::add_directory(&files.vfs, (dir / "game").string(), "id1", &error));

  cl::MapPictures pictures;
  pictures.show_game({.program = "/no/such/program", .game = "q1", .home = dir.string()}, files);
  const fs::path file = pictures.file_of("halls");
  CHECK(!file.empty());
  CHECK(pictures.file_of("tower").empty());
  CHECK(pictures.file_of("../maps/halls").empty());
  CHECK(pictures.file_of("..").empty());

  ge::lab::Picture pic;
  pic.width = 4, pic.height = 2, pic.rgba.assign(32, 200);
  fs::create_directories(file.parent_path());
  CHECK(ge::lab::write_png(file.string(), pic));

  CHECK(pictures.of("halls") == nullptr);
  pictures.frame(1.0, false);
  CHECK(pictures.of("halls") == nullptr);  // only passed over yet
  pictures.of("halls");
  pictures.frame(1.0 + cl::MapPictures::kRestS, false);
  const ge::ui::Image* image = pictures.of("halls");
  CHECK(image != nullptr);
  if (image != nullptr) CHECK(image->width == 4 && image->height == 2);

  for (int k = 0; k < 3; k++) {
    CHECK(pictures.of("tower") == nullptr);  // no such map: none, and nothing started
    pictures.frame(2.0 + k, false);
  }
  fs::remove_all(dir);
}
