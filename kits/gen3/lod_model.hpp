// A MODEL AT EACH LEVEL OF DETAIL: the full model and its coarser copies, as a game of the third
// generation ships them side by side (`<name>.md3`, `<name>_1.md3`, `<name>_2.md3`). Tags and
// frame counts are read off the full model whatever level is drawn; the level a view draws is
// `model_detail_level`'s (app/model_meshes.hpp).
//
// `open_lod_model` opens one by the name a game asks for: the full level, then each coarser one
// as far as the files hold them in a row (three at most). A game whose files may hold a level as
// a compressed vertex model (morph/compressed.hpp) says so (`LodOpen::compressed_first`): each
// level's `.mdc` is then tried before its `.md3`, and whichever is found is read by its magic.
//
// ge:summary A model at each level of detail: the full model, then each coarser copy
// ge:keywords lod level-of-detail coarser-levels md3 lod-model full-model open_lod_model
// ge:keywords mdc compressed-first lod-open
// ge:skill gen3 morph
// ge:test tests/gen3_lod_model_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <string>
#include <vector>

#include "morph/model.hpp"

namespace ge::gen3 {

inline constexpr int kLodLevels = 3;

// `levels[0]` is the full model, each next one coarser.
struct LodModel {
  std::vector<morph::Model> levels;
};

// The bytes of file `name`, kept in `store` when they must be copied; empty when the files do
// not hold it.
using LodFind =
    std::function<std::span<const uint8_t>(const std::string& name, std::vector<uint8_t>& store)>;

struct LodOpen {
  bool compressed_first = false;  // try each level's `.mdc` before its `.md3`
};

// The model `name` (ending `.md3`) and its coarser levels. False with `error` empty when the
// files hold no level 0, else with why a level did not read (and no level kept).
bool open_lod_model(const LodFind& find, const std::string& name, LodModel& out, std::string& error,
                    LodOpen how = {});

}  // namespace ge::gen3
