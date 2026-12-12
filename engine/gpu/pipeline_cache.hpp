// THE PIPELINE CACHE ON DISK: what the GPU's compilers made of a pipeline, kept between runs, so a
// map loaded again (in this run or the next) builds its pipelines from the cache instead of
// compiling their shaders anew. Dawn asks for and hands over opaque blobs by opaque keys (its
// translated shaders and the driver's pipeline cache data); this store keeps each as one file
// named by the key's 64-bit hash, the whole key in the file, so a hash that two keys share is a
// miss and never the wrong blob. A blob that cannot be read or written is a miss, never an error:
// the pipeline compiles as it would with no cache.
//
// Where: GE_GPU_CACHE names the folder ("0" or "off": no cache); without it, the user's cache
// folder (XDG_CACHE_HOME or ~/.cache on Linux, ~/Library/Caches on macOS, %LOCALAPPDATA% on
// Windows) under ge/pipelines. The folder is held under kCacheCap bytes: past it, the oldest
// blobs are deleted when the cache is opened.
//
// ge:summary The pipeline cache on disk: Dawn's compiled shader and pipeline blobs kept by key
// ge:keywords gpu pipeline-cache blob-cache shader-cache disk-cache load-time dawn
// ge:keywords caching-interface ge_gpu_cache warm-load
// ge:skill gpu perf
// ge:test tests/gpu_pipeline_cache_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace ge::gpu {

// The folder the cache lives in, as GE_GPU_CACHE and the platform say; empty for no cache.
std::filesystem::path pipeline_cache_dir();

class BlobStore {
 public:
  static constexpr uint64_t kCacheCap = uint64_t{512} << 20;

  // A store over `dir` (made when missing; empty: a store that keeps nothing), trimmed to `cap`.
  explicit BlobStore(std::filesystem::path dir, uint64_t cap = kCacheCap);

  // The size of the blob kept for `key`, 0 when there is none. Thread-safe, like the rest.
  size_t find(std::span<const std::byte> key);
  // Copies the blob for `key` into `dest` (as large as `find` said) and returns its size, or 0.
  size_t load(std::span<const std::byte> key, std::span<std::byte> dest);
  // Keeps `blob` for `key`, replacing any blob kept for it.
  void store(std::span<const std::byte> key, std::span<const std::byte> blob);

  const std::filesystem::path& dir() const { return dir_; }

 private:
  std::filesystem::path file_of(std::span<const std::byte> key) const;
  bool read(std::span<const std::byte> key, std::vector<std::byte>* blob) const;

  std::filesystem::path dir_;
  std::mutex mutex_;
  // A blob `find` read, kept for the `load` that follows it, by its file's name.
  std::unordered_map<std::string, std::vector<std::byte>> found_;
};

}  // namespace ge::gpu
