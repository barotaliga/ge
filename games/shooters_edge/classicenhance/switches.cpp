// The bake switches into the pipeline's options (switches.hpp).
//
// ge:summary The bake switches into the pipeline's options
// ge:keywords classicenhance switches bake apply_bakes upscaler rounding
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_switches_test.cpp
#include "shooters_edge/classicenhance/switches.hpp"

#include <string>

#include "shooters_edge/classicenhance/upscaler.hpp"

namespace ge::classicenhance {

void apply_bakes(const classic::Switches& values, RunOptions* opts) {
  if (!values.upscaler) opts->textures.network = nullptr;
  opts->cached_network = values.upscaler ? std::string(kUpscalerWeights.sha256) : std::string();
  opts->models.round = values.rounded ? 4 : 0;
}

}  // namespace ge::classicenhance
