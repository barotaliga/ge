// THE CHOICE OF UPSCALER (`r_upscaler`), the one classic-enhance setting that changes what the
// pipeline makes in the cache, turned into its options. The settings
// themselves (the catalog, the values, the cvars) are the classic plugin's
// (shooters_edge/classic/enhance_switches.hpp), read by whatever draws; this is the half only the
// pipeline needs.
//
// ge:summary The choice of upscaler into the pipeline's options
// ge:keywords classicenhance switches r_upscaler bake apply_bakes upscaler options pipeline
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_switches_test.cpp
#pragma once

#include "shooters_edge/classic/enhance_switches.hpp"
#include "shooters_edge/classicenhance/pipeline.hpp"

namespace ge::classicenhance {

// `values.upscaler` into the pipeline's options: 0 leaves the kernel (`network` cleared), 1 asks
// for the network's weights from the cache, and one that draws apart adds its stage to that.
void apply_bakes(const classic::Switches& values, RunOptions* opts);

}  // namespace ge::classicenhance
