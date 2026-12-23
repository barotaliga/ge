// The choice of upscaler into the pipeline's options (switches.hpp).
//
// ge:summary The choice of upscaler into the pipeline's options
// ge:keywords classicenhance switches bake apply_bakes upscaler
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_switches_test.cpp
#include "shooters_edge/classicenhance/switches.hpp"

#include <string>

#include "shooters_edge/classicenhance/upscaler.hpp"

namespace ge::classicenhance {

void apply_bakes(const classic::Switches& values, RunOptions* opts) {
  const classic::UpscalerRow& by = classic::upscaler_row(values.upscaler);
  const bool trained = by.word != "kernel";  // the one drawing apart leaves the rest to the network
  if (!trained) opts->textures.network = nullptr;
  opts->cached_network = trained ? std::string(kUpscalerWeights.sha256) : std::string();
  opts->upscaler = by.value;
}

}  // namespace ge::classicenhance
