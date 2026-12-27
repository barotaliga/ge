// The maps made for a player's own textures (games/shooters_edge/classicenhance/own_maps.hpp), with
// the tests' quick stand-in for the grower: a picture the player gave no maps is asked for once and
// filled from its file; what he gave is kept as he gave it; the game's own pictures, a liquid and a
// full set ask for nothing; the marks his picture has lean the normals the way they rise; and
// nothing is written but in own-textures/.
//
// ge:summary Tests the maps made for a player's own textures: asked once, kept, his own never lost
// ge:keywords test own-maps own-textures fill_own_maps make_own_maps_file cache
// ge:skill classicenhance testing
#include <algorithm>
#include <filesystem>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classicenhance/own_maps.hpp"
#include "shooters_edge_quick_drawer.hpp"
#include "temp_dir.hpp"

namespace ce = ge::classicenhance;
namespace fs = std::filesystem;

namespace {

// The player's picture of the texture `name`: dark, one bright line down it at x 4 of 8.
ge::brush::MapPicture own(const char* name) {
  ge::brush::MapPicture p;
  p.name = name;
  p.own = true;
  p.rgba_width = p.rgba_height = 8;
  for (size_t i = 0; i < 64; ++i)
    for (int c = 0; c < 4; ++c) p.rgba.push_back(c == 3 || i % 8 == 4 ? 255 : 20);
  return p;
}

ce::EnhanceOptions quick() {
  ce::EnhanceOptions how;
  how.draw = ge::test::quick_drawer;
  how.scale = 1;
  return how;
}

}  // namespace

TEST(a_players_texture_gets_the_maps_he_left_out) {
  const fs::path root = fs::temp_directory_path() / "ge_se_own_maps_test";
  ge::test::clear_dir(root);
  std::vector<ge::brush::MapPicture> pictures = {own("wall"), own("wall_again"), own("*water"),
                                                 own("games"), own("half")};
  pictures[3].own = false;
  ge::brush::SurfaceMaps& given = pictures[4].maps;
  given.width = given.height = 1;
  given.rgba = {11, 22, 255, 191};
  given.normal = true;
  const auto left = ce::fill_own_maps(pictures, root);
  CHECK(left.size() == 1);  // the same texels three times: made once
  for (const auto& w : left) CHECK(ce::make_own_maps_file(w, root, quick()));
  CHECK(ce::fill_own_maps(pictures, root).empty());
  const ge::brush::SurfaceMaps& made = pictures[0].maps;
  CHECK(made.normal && made.tall && made.rough && made.width == 8);
  CHECK(made.rgba[3 * 4] < 120 && made.rgba[5 * 4] > 136);  // off the line on either side
  CHECK(made.rgba[4 * 4 + 2] > made.rgba[0 * 4 + 2] && made.rgba[3] == 200);
  CHECK(!pictures[2].maps.any() && !pictures[3].maps.any());
  const ge::brush::SurfaceMaps& half = pictures[4].maps;  // his normals, our roughness
  CHECK(half.width == 8 && half.rgba[5 * 4] == 11 && half.rgba[5 * 4 + 1] == 22 &&
        half.rgba[3] == 200);
  size_t files = 0;
  for (const auto& e : fs::recursive_directory_iterator(root)) {
    if (!e.is_regular_file()) continue;
    ++files;
    CHECK(e.path().parent_path().filename() == "own-textures" && e.path().extension() == ".png");
  }
  CHECK(files == 1);
  ge::test::clear_dir(root);
}
