// A model's levels of detail opened by name (kits/gen3/lod_model.hpp): the full level, then the
// coarser ones as far as the files hold them in a row; on ask, each level's compressed file
// before its arena file, read by its magic; a level that does not read refuses the whole model.
//
// ge:summary Test: a model's levels opened, in a row, compressed files first on ask, refusals
// ge:keywords test lod open_lod_model mdc md3 compressed-first
// ge:skill gen3 testing
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "gen3/lod_model.hpp"
#include "morph/compressed.hpp"
#include "morph/write.hpp"

namespace {

using Files = std::map<std::string, std::vector<uint8_t>>;

ge::morph::Model corner(float size) {
  ge::morph::Model m;
  m.st = {0, 0, 1, 0, 0, 1};
  m.indices = {0, 1, 2};
  m.source_vertex = {0, 1, 2};
  m.skin_paths = {"skin.tga"};
  ge::morph::Frame f;
  f.positions = {0, 0, 0, size, 0, 0, 0, size, 0};
  m.frames = {f};
  return m;
}

ge::gen3::LodFind finder(const Files& files) {
  return [&files](const std::string& name, std::vector<uint8_t>&) -> std::span<const uint8_t> {
    const auto it = files.find(name);
    return it == files.end() ? std::span<const uint8_t>() : std::span<const uint8_t>(it->second);
  };
}

}  // namespace

TEST(levels_are_opened_in_a_row) {
  Files files = {{"m/head.md3", ge::morph::write_model3(corner(8))},
                 {"m/head_2.md3", ge::morph::write_model3(corner(2))}};
  ge::gen3::LodModel model;
  std::string error;
  CHECK(ge::gen3::open_lod_model(finder(files), "m/head.md3", model, error));
  CHECK(model.levels.size() == 1);  // no `_1`, so `_2` is not reached
  files["m/head_1.md3"] = ge::morph::write_model3(corner(4));
  CHECK(ge::gen3::open_lod_model(finder(files), "m/head.md3", model, error));
  CHECK(model.levels.size() == 3 && model.levels[2].frames[0].positions[3] == 2);
  CHECK(!ge::gen3::open_lod_model(finder(files), "m/none.md3", model, error) && error.empty());
}

TEST(a_compressed_level_is_found_first_when_the_game_asks) {
  Files files = {{"m/head.md3", ge::morph::write_model3(corner(8))},
                 {"m/head.mdc", ge::morph::write_model_compressed(corner(16))},
                 {"m/head_1.mdc", ge::morph::write_model_compressed(corner(4))}};
  ge::gen3::LodModel model;
  std::string error;
  // Without the ask the arena file is read, and the compressed coarser level is not looked for.
  CHECK(ge::gen3::open_lod_model(finder(files), "m/head.md3", model, error));
  CHECK(model.levels.size() == 1 && model.levels[0].frames[0].positions[3] == 8);
  CHECK(ge::gen3::open_lod_model(finder(files), "m/head.md3", model, error,
                                 {.compressed_first = true}));
  CHECK(model.levels.size() == 2 && model.levels[0].frames[0].positions[3] == 16);
  CHECK(model.levels[1].frames[0].positions[3] == 4);
  // A level that does not read refuses the model, naming the file.
  files["m/head_1.mdc"] = {'I', 'D', 'P', 'C', 9, 0, 0, 0};
  CHECK(!ge::gen3::open_lod_model(finder(files), "m/head.md3", model, error,
                                  {.compressed_first = true}));
  CHECK(model.levels.empty() && error.find("m/head_1.mdc") != std::string::npos);
}
