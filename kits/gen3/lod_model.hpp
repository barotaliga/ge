// A MODEL AT EACH LEVEL OF DETAIL: the full model and its coarser copies, as a game of the third
// generation ships them side by side (`<name>.md3`, `<name>_1.md3`, `<name>_2.md3`). Tags and
// frame counts are read off the full model whatever level is drawn; the level a view draws is
// `model_detail_level`'s (app/model_meshes.hpp).
//
// ge:summary A model at each level of detail: the full model, then each coarser copy
// ge:keywords lod level-of-detail coarser-levels md3 lod-model full-model
// ge:skill gen3 morph
#pragma once

#include <vector>

#include "morph/model.hpp"

namespace ge::gen3 {

// `levels[0]` is the full model, each next one coarser.
struct LodModel {
  std::vector<morph::Model> levels;
};

}  // namespace ge::gen3
