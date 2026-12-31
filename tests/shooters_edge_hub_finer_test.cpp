// games/shooters_edge/hub/finer.hpp: a pack's names lead to the textures of its map, its model's
// skins and its pictures; each is packed small enough for a page, and laid out on the other side it
// reads as the game's own cache does.
//
// ge:summary Test: a pack's enhanced pictures found by its names, packed, and read on a page
// ge:keywords test hub finer finer_names finer_paths finer_of halved glow relief round-trip
// ge:skill net enhance testing
#include "shooters_edge/hub/finer.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/sent.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"

namespace fs = std::filesystem;
namespace hub = shooters_edge::hub;

namespace {

// `w` x `h` of one colour, its right half another.
void picture(const fs::path& at, int w, int h, std::array<uint8_t, 4> left,
             std::array<uint8_t, 4> right) {
  ge::lab::Picture p;
  p.width = w, p.height = h;
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++)
      for (const uint8_t v : x < w / 2 ? left : right) p.rgba.push_back(v);
  fs::create_directories(at.parent_path());
  CHECK(ge::lab::write_png(at.string(), p));
}

std::string lower(std::string s) {
  for (char& c : s) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return s;
}

bool near(int a, int b) { return a - b <= 4 && b - a <= 4; }

shooters_edge::client::SearchPath one_map() {
  std::vector<uint8_t> map, pack;
  std::string error;
  CHECK(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &map, &error));
  CHECK(ge::vfs::write_pak({{"maps/hall.bsp", map}}, &pack, &error));
  shooters_edge::client::SearchPath files;
  CHECK_MSG(shooters_edge::client::add_archive(files, "pak0.pak", std::move(pack), error), error);
  return files;
}

std::vector<std::string> names_of(const std::vector<hub::FinerPath>& paths) {
  std::vector<std::string> out;
  out.reserve(paths.size());
  for (const hub::FinerPath& p : paths) out.push_back(p.as);
  return out;
}

}  // namespace

TEST(a_pack_s_names_lead_to_the_cache_s_folders) {
  const std::vector<std::string> names = {"maps/hall.bsp",         "maps/gone.bsp",
                                          "progs/Soldier.mdl",     "gfx.wad",
                                          "pics/tag1.pcx",         "textures/base_wall/a1.tga",
                                          "models/x/skin_red.tga", "sound/door.wav"};
  const shooters_edge::client::SearchPath files = one_map();
  const hub::FinerNames of = hub::finer_names(files, names);
  std::vector<uint8_t> store;
  std::string error;
  ge::bsp::Map map;
  CHECK(ge::bsp::read_bsp(shooters_edge::client::find_file(files, "maps/hall.bsp", store), &map,
                          &error));
  size_t drawn = 0;
  for (const ge::bsp::Texture& t : map.textures)
    if (!t.name.empty() && !t.sky) {
      CHECK(of.textures.contains(lower(t.name)));
      drawn++;
    }
  CHECK(drawn > 0);
  CHECK(of.pictures.contains("textures/base_wall/a1"));  // as a full-colour game names it
  CHECK(of.models.contains("soldier"));
  CHECK(of.pictures.contains("models/x/skin_red"));
  CHECK(of.pictures.contains("pics/tag1"));
  CHECK(of.every_picture);
}

TEST(what_is_there_is_packed_and_reads_as_the_game_s_cache_does) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_hub_finer";
  ge::test::clear_dir(root);
  const fs::path dir = root / "cache";
  // A wall 4 times its 512 x 128: more than a page is sent, so it goes at half.
  picture(dir / "upscaled/textures/wall.png", 2048, 512, {200, 100, 50, 255}, {20, 40, 60, 255});
  picture(dir / "relief/textures/wall.png", 2048, 512, {128, 128, 200, 90}, {128, 128, 40, 220});
  picture(dir / "upscaled/textures/wall_luma.png", 2048, 512, {0, 0, 0, 255}, {250, 250, 200, 255});
  picture(dir / "upscaled/textures/models/soldier_0.png", 64, 32, {90, 80, 70, 255},
          {10, 20, 30, 255});
  // The status bar is wider than that and keeps its size: it is laid out by its whole scale.
  picture(dir / "upscaled/textures/wad/sbar.png", 1280, 96, {90, 80, 70, 255}, {90, 80, 70, 0});
  picture(dir / "upscaled/gfx/logo.png", 64, 32, {9, 8, 7, 255}, {9, 8, 7, 255});

  hub::FinerNames of;
  of.textures = {"wall", "not_made_yet"};
  of.models = {"soldier", "none"};
  of.every_picture = true;
  const std::vector<hub::FinerPath> paths = hub::finer_paths(dir, of);
  CHECK(names_of(paths) == (std::vector<std::string>{
                               "relief/textures/wall.png", "upscaled/textures/models/soldier_0.png",
                               "upscaled/textures/wad/sbar.png", "upscaled/textures/wall.png",
                               "upscaled/textures/wall_luma.png"}));
  hub::FinerFiles sent = hub::finer_of("q1", paths);
  CHECK(sent.size() == paths.size());
  size_t bytes = 0;
  for (const auto& [name, file] : sent) {
    CHECK(name.size() <= 55);
    CHECK(ge::classic::place_sent(root / "page", file));
    bytes += file.size();
  }
  CHECK(bytes < 100000);  // 12 MB as the cache keeps them

  const fs::path there = root / "page" / ge::classic::kSentFolder / "q1";
  std::vector<uint8_t> rgba;
  CHECK(ge::classic::cached_texture(there, "wall", 512, 128, &rgba));
  CHECK(rgba.size() == size_t{1024} * 256 * 4);
  CHECK(near(rgba[0], 200) && near(rgba[1], 100) && near(rgba[2], 50) && rgba[3] == 0);
  const size_t right = size_t{1000} * 4;
  CHECK(near(rgba[right], 20) && rgba[right + 3] == 255);  // it glows
  CHECK(ge::classic::cached_surface(there, "wall", 1024, 256, &rgba));
  CHECK(near(rgba[0], 128) && near(rgba[2], 200) && near(rgba[3], 90));
  CHECK(near(rgba[right + 2], 40) && near(rgba[right + 3], 220));
  ge::assets::Image bar;
  CHECK(ge::classic::cached_picture(there, "sbar", 320, 24, &bar) == 4);
  CHECK(bar.rgba[3] == 255 && bar.rgba[size_t{1200} * 4 + 3] == 0);

  // Packed once: the second time they are read back, and one that changed is packed again.
  CHECK(hub::finer_of("q1", paths) == sent);
  picture(dir / "upscaled/textures/models/soldier_0.png", 64, 32, {200, 80, 70, 255},
          {10, 20, 30, 255});
  fs::last_write_time(dir / "upscaled/textures/models/soldier_0.png",
                      fs::file_time_type::clock::now() + std::chrono::seconds(5));
  const hub::FinerFiles again = hub::finer_of("q1", paths);
  CHECK(again[1] != sent[1] && again[0] == sent[0]);
}

TEST(a_full_colour_game_s_pictures_keep_their_size_and_their_outlines) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_hub_finer_wide";
  ge::test::clear_dir(root);
  const fs::path dir = root / "cache";
  picture(dir / "upscaled/icons/shell.png", 128, 128, {180, 90, 40, 255}, {180, 90, 40, 0});
  fs::create_directories(dir / "packed/textures");  // packed as it was before
  hub::FinerNames of;
  of.pictures = {"icons/shell"};
  for (const auto& [name, file] : hub::finer_of("q3", hub::finer_paths(dir, of)))
    CHECK(ge::classic::place_sent(root / "page", file));
  CHECK(!fs::exists(dir / "packed"));
  ge::assets::Image icon;
  CHECK(ge::classic::cached_picture(root / "page" / ge::classic::kSentFolder / "q3", "icons/shell",
                                    32, 32, &icon) == 4);
  CHECK(icon.width == 128 && near(icon.rgba[0], 180) && near(icon.rgba[2], 40));
  CHECK(icon.rgba[size_t{63} * 4 + 3] == 255 && icon.rgba[size_t{64} * 4 + 3] == 0);
}

TEST(a_second_program_s_own_come_first_and_the_rest_from_the_pack_s) {
  const fs::path root = fs::temp_directory_path() / "shooters_edge_hub_finer_second";
  ge::test::clear_dir(root);
  const fs::path first = root / "cache", second = first / ge::classic::kSecondProgram;
  const std::array<uint8_t, 4> red = {200, 20, 20, 255}, blue = {20, 20, 200, 255};
  picture(first / "upscaled/textures/wall.png", 64, 64, red, red);
  picture(first / "relief/textures/wall.png", 64, 64, red, red);
  picture(first / "upscaled/textures/door.png", 64, 64, red, red);
  picture(first / "upscaled/textures/wad/bar.png", 64, 32, red, red);
  picture(first / "upscaled/textures/wad/face.png", 64, 32, red, red);
  picture(first / "upscaled/models/coat.png", 64, 32, red, red);
  picture(second / "upscaled/textures/wall.png", 64, 64, blue, blue);
  picture(second / "upscaled/textures/wad/face.png", 64, 32, blue, blue);

  hub::FinerNames of;
  of.textures = {"wall", "door"};
  of.pictures = {"models/coat"};
  of.every_picture = true;
  const std::vector<hub::FinerPath> paths = hub::finer_paths(second, of);
  // The second's wall has no relief: the first's is of another wall.
  CHECK(names_of(paths) ==
        (std::vector<std::string>{"upscaled/models/coat.png", "upscaled/textures/door.png",
                                  "upscaled/textures/wad/bar.png", "upscaled/textures/wad/face.png",
                                  "upscaled/textures/wall.png"}));
  hub::FinerNames every;
  every.every_picture = true;
  CHECK(names_of(hub::finer_paths(second, every)) ==
        (std::vector<std::string>{"upscaled/textures/wad/bar.png",
                                  "upscaled/textures/wad/face.png"}));
  // The first program is not handed the second's.
  for (const hub::FinerPath& p : hub::finer_paths(first, of)) CHECK(p.under == first);

  for (const auto& [name, file] : hub::finer_of("q1", paths))
    CHECK(ge::classic::place_sent(root / "page", file));
  const fs::path there = root / "page" / ge::classic::kSentFolder / "q1";
  ge::assets::Image face, bar;
  CHECK(ge::classic::cached_picture(there, "face", 64, 32, &face) == 1);
  CHECK(ge::classic::cached_picture(there, "bar", 64, 32, &bar) == 1);
  CHECK(near(face.rgba[2], 200) && near(bar.rgba[0], 200));
  std::vector<uint8_t> wall;
  CHECK(ge::classic::cached_texture(there, "wall", 64, 64, &wall));
  CHECK(near(wall[2], 200));
}

TEST(a_game_this_hub_does_not_have_has_nothing_to_come) {
  hub::FinerFiles out;
  bool more = true;
  const std::vector<std::string> names = {"maps/hall.bsp"};
  CHECK(!hub::hub_finer_files("/no/such/folder", "q1", names, out, more));
  CHECK(!more && out.empty());
}
