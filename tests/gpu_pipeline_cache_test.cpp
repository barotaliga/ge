// The pipeline cache on disk (engine/gpu/pipeline_cache.hpp) and the engine's Dawn platform
// (engine/gpu/dawn_platform.hpp): a blob kept for a key comes back for that key and no other, a
// damaged or foreign file is a miss, a store over no folder keeps nothing, the folder is trimmed
// to its cap, and pipelines compile on at least two workers.
//
// ge:summary Tests for the pipeline cache on disk and the pipeline-compiling workers
// ge:keywords test gpu pipeline-cache blob-store disk-cache ge_gpu_cache pipeline-workers
// ge:skill gpu testing
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <vector>

#include "check.hpp"
#include "gpu/dawn_platform.hpp"
#include "gpu/pipeline_cache.hpp"

namespace {

namespace fs = std::filesystem;
using ge::gpu::BlobStore;

std::vector<std::byte> bytes(const std::string& s) {
  std::vector<std::byte> out(s.size());
  for (size_t i = 0; i < s.size(); ++i) out[i] = static_cast<std::byte>(s[i]);
  return out;
}

// A fresh folder of its own under the system's temporary folder.
fs::path scratch(const std::string& name) {
  const fs::path dir = fs::temp_directory_path() / ("ge_pipeline_cache_test_" + name);
  fs::remove_all(dir);
  return dir;
}

std::string loaded(BlobStore& store, const std::vector<std::byte>& key) {
  const size_t size = store.find(key);
  std::vector<std::byte> dest(size);
  const size_t got = store.load(key, dest);
  std::string out;
  for (size_t i = 0; i < got; ++i) out += static_cast<char>(dest[i]);
  return out;
}

}  // namespace

TEST(blob_comes_back_for_its_key_in_another_store) {
  const fs::path dir = scratch("round_trip");
  {
    BlobStore store(dir);
    store.store(bytes("pipeline-a"), bytes("compiled a"));
    store.store(bytes("pipeline-b"), bytes("compiled b, longer"));
    CHECK(loaded(store, bytes("pipeline-a")) == "compiled a");
  }
  BlobStore again(dir);  // the next run's store over the same folder
  CHECK(loaded(again, bytes("pipeline-b")) == "compiled b, longer");
  CHECK(loaded(again, bytes("pipeline-a")) == "compiled a");
  CHECK(again.find(bytes("pipeline-c")) == 0);
  // A load without a find before it reads the file itself.
  std::vector<std::byte> dest(64);
  CHECK(again.load(bytes("pipeline-a"), dest) == 10);
  // A destination too small for the blob is a miss, never a partial copy.
  std::vector<std::byte> small(3);
  CHECK(again.load(bytes("pipeline-a"), small) == 0);
  fs::remove_all(dir);
}

TEST(damaged_file_is_a_miss) {
  const fs::path dir = scratch("damaged");
  BlobStore store(dir);
  store.store(bytes("key"), bytes("blob"));
  for (const fs::directory_entry& e : fs::directory_iterator(dir)) {
    std::ofstream(e.path(), std::ios::binary | std::ios::trunc) << "GEPC0001";  // cut short
  }
  CHECK(store.find(bytes("key")) == 0);
  // Stored again, it is whole again.
  store.store(bytes("key"), bytes("blob"));
  CHECK(loaded(store, bytes("key")) == "blob");
  fs::remove_all(dir);
}

TEST(file_kept_for_another_key_is_a_miss) {
  // Another key's file under this key's name (as two keys sharing a hash would leave it).
  const fs::path dir = scratch("foreign");
  BlobStore store(dir);
  store.store(bytes("first"), bytes("first blob"));
  fs::path kept;
  for (const fs::directory_entry& e : fs::directory_iterator(dir)) kept = e.path();
  store.store(bytes("second"), bytes("second blob"));
  fs::path second;
  for (const fs::directory_entry& e : fs::directory_iterator(dir))
    if (e.path() != kept) second = e.path();
  CHECK(!second.empty());
  fs::copy_file(kept, second, fs::copy_options::overwrite_existing);
  CHECK(store.find(bytes("second")) == 0);
  CHECK(loaded(store, bytes("first")) == "first blob");
  fs::remove_all(dir);
}

TEST(store_over_no_folder_keeps_nothing) {
  BlobStore store{fs::path()};
  store.store(bytes("key"), bytes("blob"));
  CHECK(store.find(bytes("key")) == 0);
  CHECK(store.dir().empty());
}

TEST(folder_is_trimmed_to_its_cap_when_opened) {
  const fs::path dir = scratch("trim");
  {
    BlobStore store(dir);
    const std::string blob(1000, 'x');
    for (int i = 0; i < 10; ++i) store.store(bytes("key" + std::to_string(i)), bytes(blob));
  }
  BlobStore trimmed(dir, 4000);
  uint64_t total = 0;
  for (const fs::directory_entry& e : fs::directory_iterator(dir)) total += e.file_size();
  CHECK(total <= 3000);
  CHECK(total > 0);
  fs::remove_all(dir);
}

// Sets GE_GPU_CACHE for this process ("" clears it).
static void set_cache_setting(const char* value) {
#ifdef _WIN32
  _putenv_s("GE_GPU_CACHE", value);
#else
  if (*value)
    setenv("GE_GPU_CACHE", value, 1);  // NOLINT(concurrency-mt-unsafe): the tests run on one thread
  else
    unsetenv("GE_GPU_CACHE");  // NOLINT(concurrency-mt-unsafe)
#endif
}

TEST(cache_folder_follows_the_setting) {
  const char* old = std::getenv("GE_GPU_CACHE");  // NOLINT(concurrency-mt-unsafe)
  const std::string saved = old ? old : "";
  set_cache_setting("off");
  CHECK(ge::gpu::pipeline_cache_dir().empty());
  set_cache_setting("0");
  CHECK(ge::gpu::pipeline_cache_dir().empty());
  const fs::path named = fs::temp_directory_path() / "ge-named-cache";
  set_cache_setting(named.string().c_str());
  CHECK(ge::gpu::pipeline_cache_dir() == named);
  set_cache_setting(saved.c_str());
}

TEST(pipelines_compile_on_at_least_two_workers) { CHECK(ge::gpu::pipeline_workers() >= 2); }
