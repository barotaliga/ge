// A game's letters drawn large as its files open (classicenhance/letters_cache.hpp): the font sheet
// and the bar's numbers of a pack made here land where the cache keeps its pictures, the search
// path that is told of them answers with them, and no other picture is made.
//
// ge:summary Tests a page's own letters: traced into a small cache the search path is told of
// ge:keywords test classicenhance letters_cache write_letters made_cache content_cache
// ge:skill classicenhance testing
#include "shooters_edge/classicenhance/letters_cache.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "check.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "temp_dir.hpp"
#include "vfs/pak.hpp"
#include "vfs/wad.hpp"

namespace content = ge::classic::content;

TEST(a_games_letters_are_drawn_large_into_a_cache_its_search_path_answers_with) {
  std::vector<ge::vfs::WadLump> lumps;
  for (const char* name : {"sbar", "num_0", "anum_7"}) {
    ge::vfs::IndexedPicture p;
    p.width = p.height = 24;
    p.indices.assign(size_t{24} * 24, 40);
    lumps.push_back(
        {.name = name, .type = ge::vfs::kPictureLump, .bytes = ge::vfs::write_picture(p)});
  }
  ge::vfs::WadLump sheet{.name = "conchars", .type = ge::vfs::kRawLump, .bytes = {}};
  sheet.bytes.assign(size_t{128} * 128, 9);
  lumps.push_back(std::move(sheet));
  std::vector<uint8_t> wad, pak;
  std::string error;
  CHECK_MSG(ge::vfs::write_wad(lumps, &wad, &error), error);
  CHECK_MSG(
      ge::vfs::write_pak({{"gfx/palette.lmp", std::vector<uint8_t>(768, 90)}, {"gfx.wad", wad}},
                         &pak, &error),
      error);
  content::SearchPath files;
  CHECK_MSG(content::add_archive(files, "pak0.pak", std::move(pak), error), error);

  const std::filesystem::path dir =
      std::filesystem::temp_directory_path() / "ge_se_letters_cache_test";
  ge::test::clear_dir(dir);
  CHECK(ge::classicenhance::write_letters(files, content::q1_profile(), dir, &error) == 3);
  CHECK_MSG(error.empty(), error);
  *files.made_cache = dir.string();
  const std::filesystem::path cache = ge::classic::content_cache(files, "nowhere");
  CHECK(cache == dir);
  ge::assets::Image big;
  CHECK(ge::classic::cached_picture(cache, "conchars", 128, 128, &big) == 4 && big.width == 512);
  CHECK(ge::classic::cached_picture(cache, "num_0", 24, 24, &big) == 4);
  CHECK(ge::classic::cached_picture(cache, "anum_7", 24, 24, &big) == 4);
  CHECK(ge::classic::cached_picture(cache, "sbar", 24, 24, &big) == 0);  // no letters
  ge::test::clear_dir(dir);
}
