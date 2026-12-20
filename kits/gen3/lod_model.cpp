// A model's levels of detail opened by name (lod_model.hpp).
//
// ge:summary Opens a model's levels of detail, each level's compressed file tried first on ask
// ge:keywords lod open_lod_model mdc md3 coarser-levels
// ge:skill gen3 morph
// ge:test tests/gen3_lod_model_test.cpp
#include "gen3/lod_model.hpp"

#include "morph/read.hpp"

namespace ge::gen3 {

bool open_lod_model(const LodFind& find, const std::string& name, LodModel& out, std::string& error,
                    LodOpen how) {
  out.levels.clear();
  error.clear();
  const size_t dot = name.rfind('.');
  const std::string stem = name.substr(0, dot);
  for (int level = 0; level < kLodLevels; ++level) {
    const std::string own = level == 0 ? name : stem + "_" + std::to_string(level) + ".md3";
    std::vector<uint8_t> store;
    std::string file = own;
    std::span<const uint8_t> bytes;
    if (how.compressed_first) {
      file = (level == 0 ? stem : stem + "_" + std::to_string(level)) + ".mdc";
      bytes = find(file, store);
    }
    if (bytes.empty()) {
      file = own;
      bytes = find(file, store);
    }
    if (bytes.empty()) break;
    morph::Model model;
    if (!morph::read_model(bytes, file, &model, &error)) {
      out.levels.clear();
      return false;
    }
    out.levels.push_back(std::move(model));
  }
  return !out.levels.empty();
}

}  // namespace ge::gen3
