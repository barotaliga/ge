// The pipeline cache's files: one a key, the key and the blob in it; the folder trimmed by age.
//
// ge:summary The pipeline cache's blob files, their folder and the trim to the cap
// ge:keywords gpu pipeline-cache blob-store fnv trim oldest-first
// ge:skill gpu
// ge:test tests/gpu_pipeline_cache_test.cpp
#include "gpu/pipeline_cache.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <system_error>

namespace ge::gpu {

namespace fs = std::filesystem;

namespace {

// "GEPC" and the file's version; then the key's size (8 bytes), the key, and the blob.
constexpr char kMagic[8] = {'G', 'E', 'P', 'C', '0', '0', '0', '1'};

uint64_t fnv1a(std::span<const std::byte> bytes) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (std::byte b : bytes) {
    h ^= static_cast<uint8_t>(b);
    h *= 0x100000001b3ull;
  }
  return h;
}

std::string env(const char* name) {
  const char* v = std::getenv(name);  // NOLINT(concurrency-mt-unsafe): read before any thread
  return v ? std::string(v) : std::string();
}

// Deletes the oldest files until the folder holds under three quarters of `cap`.
void trim(const fs::path& dir, uint64_t cap) {
  struct File {
    fs::path path;
    fs::file_time_type time;
    uint64_t size;
  };
  std::vector<File> files;
  uint64_t total = 0;
  std::error_code ec;
  for (const fs::directory_entry& e : fs::directory_iterator(dir, ec)) {
    if (!e.is_regular_file(ec)) continue;
    const uint64_t size = e.file_size(ec);
    files.push_back({e.path(), e.last_write_time(ec), size});
    total += size;
  }
  if (total <= cap) return;
  std::sort(files.begin(), files.end(),
            [](const File& a, const File& b) { return a.time < b.time; });
  for (const File& f : files) {
    if (total <= cap / 4 * 3) break;
    if (fs::remove(f.path, ec)) total -= f.size;
  }
}

}  // namespace

// Where each platform keeps a user's caches, tried in order: the variable that names the root,
// and the folders under it that are the platform's cache folder.
struct CacheRoot {
  const char* variable;
  const char* under;
};
#if defined(_WIN32)
constexpr CacheRoot kRoots[] = {{"LOCALAPPDATA", ""}};
#elif defined(__APPLE__)
constexpr CacheRoot kRoots[] = {{"HOME", "Library/Caches"}};
#else
constexpr CacheRoot kRoots[] = {{"XDG_CACHE_HOME", ""}, {"HOME", ".cache"}};
#endif

fs::path pipeline_cache_dir() {
  const std::string setting = env("GE_GPU_CACHE");
  const bool off = setting == "0" || setting == "off";
  if (off || !setting.empty()) return off ? fs::path() : fs::path(setting);
  for (const CacheRoot& root : kRoots) {
    const std::string at = env(root.variable);
    if (at.empty()) continue;
    fs::path folder = fs::path(at) / root.under;
    return folder / "ge" / "pipelines";
  }
  return {};
}

BlobStore::BlobStore(fs::path dir, uint64_t cap) : dir_(std::move(dir)) {
  if (dir_.empty()) return;
  std::error_code ec;
  fs::create_directories(dir_, ec);
  if (!fs::is_directory(dir_, ec)) {
    dir_.clear();
    return;
  }
  trim(dir_, cap);
}

fs::path BlobStore::file_of(std::span<const std::byte> key) const {
  static constexpr char kHex[] = "0123456789abcdef";
  const uint64_t h = fnv1a(key);
  std::string name(16, '0');
  for (int i = 0; i < 16; ++i) name[static_cast<size_t>(15 - i)] = kHex[(h >> (4 * i)) & 15];
  return dir_ / (name + ".blob");
}

bool BlobStore::read(std::span<const std::byte> key, std::vector<std::byte>* blob) const {
  std::ifstream in(file_of(key), std::ios::binary);
  if (!in) return false;
  char magic[8];
  uint64_t key_size = 0;
  if (!in.read(magic, sizeof magic) || std::memcmp(magic, kMagic, sizeof magic) != 0) return false;
  if (!in.read(reinterpret_cast<char*>(&key_size), sizeof key_size) || key_size != key.size())
    return false;
  std::vector<std::byte> kept(key.size());
  if (!in.read(reinterpret_cast<char*>(kept.data()), static_cast<std::streamsize>(kept.size())) ||
      !std::equal(kept.begin(), kept.end(), key.begin())) {
    return false;
  }
  const std::streamoff start = in.tellg();
  in.seekg(0, std::ios::end);
  const std::streamoff end = in.tellg();
  if (start < 0 || end <= start) return false;
  blob->resize(static_cast<size_t>(end - start));
  in.seekg(start);
  return static_cast<bool>(
      in.read(reinterpret_cast<char*>(blob->data()), static_cast<std::streamsize>(blob->size())));
}

size_t BlobStore::find(std::span<const std::byte> key) {
  if (dir_.empty()) return 0;
  std::vector<std::byte> blob;
  if (!read(key, &blob)) return 0;
  const size_t size = blob.size();
  const std::lock_guard<std::mutex> lock(mutex_);
  found_[file_of(key).filename().string()] = std::move(blob);
  return size;
}

size_t BlobStore::load(std::span<const std::byte> key, std::span<std::byte> dest) {
  if (dir_.empty()) return 0;
  std::vector<std::byte> blob;
  {
    const std::lock_guard<std::mutex> lock(mutex_);
    if (auto it = found_.find(file_of(key).filename().string()); it != found_.end()) {
      blob = std::move(it->second);
      found_.erase(it);
    }
  }
  if (blob.empty() && !read(key, &blob)) return 0;
  if (blob.size() > dest.size()) return 0;
  std::copy(blob.begin(), blob.end(), dest.begin());
  return blob.size();
}

void BlobStore::store(std::span<const std::byte> key, std::span<const std::byte> blob) {
  if (dir_.empty() || blob.empty()) return;
  const fs::path file = file_of(key);
  // Written aside and renamed over, so a reader never sees half a file.
  fs::path part = file;
  part += ".part" + std::to_string(fnv1a(blob));
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    if (!out) return;
    const uint64_t key_size = key.size();
    out.write(kMagic, sizeof kMagic);
    out.write(reinterpret_cast<const char*>(&key_size), sizeof key_size);
    out.write(reinterpret_cast<const char*>(key.data()), static_cast<std::streamsize>(key.size()));
    out.write(reinterpret_cast<const char*>(blob.data()),
              static_cast<std::streamsize>(blob.size()));
    out.close();  // a full disk may show only here
    if (!out) {
      std::error_code ec;
      fs::remove(part, ec);
      return;
    }
  }
  std::error_code ec;
  fs::rename(part, file, ec);
  if (ec) fs::remove(part, ec);
}

}  // namespace ge::gpu
