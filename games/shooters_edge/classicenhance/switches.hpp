// THE BAKE SWITCHES: the classic-enhance switches that change what the pipeline bakes into the
// cache (the trained upscaler, the models' rounding), turned into its options. The switches
// themselves (the catalog, the values, the cvars) are the classic plugin's
// (shooters_edge/classic/enhance_switches.hpp), read by whatever draws; this is the half only the
// pipeline needs.
//
// ge:summary The bake switches into the pipeline's options: the upscaler and the models' rounding
// ge:keywords classicenhance switches bake apply_bakes upscaler rounding options pipeline
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_switches_test.cpp
#pragma once

#include "shooters_edge/classic/enhance_switches.hpp"
#include "shooters_edge/classicenhance/pipeline.hpp"

namespace ge::classicenhance {

// The bake switches into the pipeline's options: the trained upscaler off leaves the kernel
// (`network` cleared), rounding on rounds the models (round 4) and off keeps them smooth.
void apply_bakes(const classic::Switches& values, RunOptions* opts);

}  // namespace ge::classicenhance
