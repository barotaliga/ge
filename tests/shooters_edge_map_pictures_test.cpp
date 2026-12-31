// The maps' pictures for the menus (client/content/map_pictures.hpp): one kept on the disk is read
// once the map is rested on, a map the files lack has none, a map's name is never a path, and a
// game with two programs finds the matches' maps while the campaign's packs are open.
//
// ge:summary MapPictures: the kept picture read after a rest, missing maps, hostile names
// ge:keywords map-pictures map_pictures kept-picture rest hostile-name
// ge:skill shooter ui
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

#include "assets/tga.hpp"
#include "check.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/map_pictures.hpp"
#include "vfs/search.hpp"
#include "vfs/zip.hpp"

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

// Each program of the game leaves the other's packs unmounted: a match's map is known and has its
// picture's place whichever is open, and a match is never played from the campaign's packs.
TEST(a_match_s_map_is_found_while_the_campaign_s_packs_are_open) {
  namespace cc = ge::classic::content;
  const cc::Profile& game = *cc::find_profile("rtcw");
  const fs::path dir = fs::temp_directory_path() / "se_map_pictures_two_test";
  fs::remove_all(dir);
  const fs::path base = dir / std::string(game.base_dir);
  fs::create_directories(base);
  const auto pack = [&base](const char* name, const std::string& map) {
    ge::assets::Image shot;
    shot.width = 2, shot.height = 2, shot.rgba.assign(16, 200);
    std::vector<std::pair<std::string, std::vector<uint8_t>>> files = {
        {"maps/" + map + ".bsp", {'a', ' ', 'm', 'a', 'p'}}};
    if (map == "mp_beach")
      files.push_back({"levelshots/" + map + ".tga", ge::assets::encode_tga(shot)});
    const std::vector<uint8_t> zip = ge::vfs::write_stored_zip(files);
    std::ofstream(base / name, std::ios::binary)
        .write(reinterpret_cast<const char*>(zip.data()), static_cast<std::streamsize>(zip.size()));
  };
  pack("sp_pak1.pk3", "escape1");
  pack("mp_pak0.pk3", "mp_beach");
  for (const bool multiplayer : {false, true}) {
    cl::SearchPath files;
    std::string error;
    CHECK_MSG(cl::open_game_dir(dir.string(), "main", files, error, game, multiplayer), error);
    cl::MapPictures pictures;
    CHECK(!pictures.match_holds("mp_beach"));  // no game shown yet
    pictures.show_game(
        {.game = "rtcw", .basedir = dir.string(), .folder = "main", .home = dir.string()}, files);
    CHECK(pictures.match_holds("mp_beach") && !pictures.match_holds("escape1"));
    CHECK(!pictures.file_of("mp_beach").empty() && !pictures.file_of("escape1").empty());
    // Only the packs that are not open are asked for the small one: a game's look finds the rest.
    CHECK((pictures.apart("mp_beach") != nullptr) == !multiplayer);
    CHECK(pictures.apart("escape1") == nullptr && pictures.apart("mp_base") == nullptr);
    CHECK(!pictures.match_holds("mp_base") && pictures.file_of("mp_base").empty());
  }
  fs::remove_all(dir);
}
