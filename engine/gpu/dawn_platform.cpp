// The engine's Dawn platform: Dawn's own worker pool, sized to the machine, and the pipeline
// cache on disk (gpu/pipeline_cache.hpp) as Dawn's blob cache.
//
// ge:summary Dawn's platform subclass: the worker pool sized to the hardware threads,
// ge:summary the blob cache
// ge:keywords gpu dawn platform worker-threads create-worker-task-pool caching-interface
// ge:skill gpu
// ge:test tests/gpu_device_test.cpp
#include "gpu/dawn_platform.hpp"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <mutex>
#include <thread>

#if GE_DAWN_PLATFORM
#include <dawn/platform/DawnPlatform.h>

#include "gpu/pipeline_cache.hpp"
#endif

namespace ge::gpu {

uint32_t pipeline_workers() { return std::max(2u, std::thread::hardware_concurrency()); }

#if GE_DAWN_PLATFORM

namespace {

// Dawn's blob cache over the store on disk.
class DiskCache final : public dawn::platform::CachingInterface {
 public:
  explicit DiskCache(std::filesystem::path dir) : store_(std::move(dir)) {}
  size_t FindKey(std::span<const std::byte> key) override { return store_.find(key); }
  size_t LoadData(std::span<const std::byte> key, std::span<std::byte> dest) override {
    return store_.load(key, dest);
  }
  void StoreData(std::span<const std::byte> key, std::span<const std::byte> src) override {
    store_.store(key, src);
  }

 private:
  BlobStore store_;
};

class EnginePlatform final : public dawn::platform::Platform {
 public:
  std::unique_ptr<dawn::platform::WorkerTaskPool> CreateWorkerTaskPool() override {
    return dawn::platform::WorkerTaskPool::CreateDawnDefault(pipeline_workers());
  }
  // Made at the first device; none when GE_GPU_CACHE turns it off or no folder can be made.
  dawn::platform::CachingInterface* GetCachingInterface() override {
    std::call_once(once_, [this] {
      std::filesystem::path dir = pipeline_cache_dir();
      if (!dir.empty()) cache_ = std::make_unique<DiskCache>(std::move(dir));
    });
    return cache_.get();
  }

 private:
  std::once_flag once_;
  std::unique_ptr<DiskCache> cache_;
};

}  // namespace

dawn::platform::Platform* dawn_platform() {
  // One for the process, never destroyed: an instance still alive at exit keeps using it.
  static EnginePlatform* const platform = new EnginePlatform;
  return platform;
}

#else

dawn::platform::Platform* dawn_platform() { return nullptr; }

#endif

}  // namespace ge::gpu
