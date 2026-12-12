// DAWN'S PLATFORM: what the engine hands Dawn's instance about the machine it runs on. Dawn
// compiles every pipeline added to a manifest (gpu/pipeline.hpp) on worker threads, and by default
// it keeps two of them whatever the machine has; a map's load then waits on two cores while the
// rest idle. The engine's platform gives it one worker a hardware thread (at least two), so a load
// compiles its pipelines on every core. Native builds only: the browser compiles on its own.
//
// ge:summary Dawn's platform: as many pipeline-compiling workers as the machine has threads
// ge:keywords gpu dawn platform worker-threads pipeline-compile create-async load-time
// ge:keywords hardware-concurrency worker-task-pool
// ge:skill gpu perf
// ge:test tests/gpu_device_test.cpp
#pragma once

#include <cstdint>

namespace dawn::platform {
class Platform;
}

namespace ge::gpu {

// The platform every instance the engine makes is given; null where there is none (the web, or a
// build without Dawn's platform headers), and Dawn keeps its own.
dawn::platform::Platform* dawn_platform();

// The worker threads Dawn compiles pipelines on under that platform: the machine's hardware threads,
// at least two (Dawn's own count).
uint32_t pipeline_workers();

}  // namespace ge::gpu
