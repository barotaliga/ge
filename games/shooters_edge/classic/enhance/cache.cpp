// The cache's paths, records and whole-file writes (cache.hpp).
//
// ge:summary The local cache's root, records and whole-file writes
// ge:keywords cache root records write rename temporary safe-name
// ge:skill classic enhance
// ge:test tests/shooters_edge_enhance_pipeline_test.cpp
#include "shooters_edge/classic/enhance/cache.hpp"

#include <cstdlib>
#include <fstream>
#include <sstream>

#include "assets/sha256.hpp"
#include "shooters_edge/classic/content/game_homes.hpp"
#include "shooters_edge/classic/content/put_file.hpp"

namespace ge::classic {

namespace fs = std::filesystem;

namespace {

std::string env(const char* name) {
#ifdef _MSC_VER
  char* v = nullptr;
  size_t n = 0;
  std::string out = _dupenv_s(&v, &n, name) == 0 && v ? v : "";
  std::free(v);
  return out;
#else
  const char* v = std::getenv(name);  // NOLINT(concurrency-mt-unsafe)
  return v ? v : "";
#endif
}

// Whether the player named the cache's folder.
bool named_cache_root() { return !env("GE_CLASSIC_CACHE").empty(); }

}  // namespace

fs::path default_cache_root() {
  if (const std::string home = content::played_home(); !home.empty() && !named_cache_root())
    return fs::path(home) / kHomeCache;
  return shared_cache_root();
}

fs::path cache_root_for(const fs::path& file) {
  if (named_cache_root()) return shared_cache_root();
  if (file.empty()) return default_cache_root();
  if (const std::string home = content::home_of(file.string()); !home.empty())
    return fs::path(home) / kHomeCache;
  // An install brought back into the data folder with what was made for it.
  const fs::path install = fs::absolute(file).parent_path().parent_path();
  std::error_code ec;
  if (const fs::path left = install / content::kHomeFolder / kHomeCache; fs::is_directory(left, ec))
    return left;
  return shared_cache_root();
}

fs::path shared_cache_root() {
  if (const std::string set = env("GE_CLASSIC_CACHE"); !set.empty()) return set;
  const content::GameHomes homes = content::game_homes();
  if (homes.alone)
    return homes.homes.empty() ? fs::path() : fs::path(homes.homes[0].keeps) / kHomeCache;
  fs::path base;
#if defined(_WIN32)
  base = env("LOCALAPPDATA");
#elif defined(__APPLE__)
  if (const std::string home = env("HOME"); !home.empty()) base = fs::path(home) / "Library/Caches";
#else
  if (const std::string xdg = env("XDG_CACHE_HOME"); !xdg.empty()) {
    base = xdg;
  } else if (const std::string home = env("HOME"); !home.empty()) {
    base = fs::path(home) / ".cache";
  }
#endif
  if (base.empty()) return {};
  return base / "ge" / "classicenhance";
}

fs::path pack_dir(const fs::path& root, const std::string& pack_sha256) {
  return root / pack_sha256.substr(0, 16);
}

std::string set_key(std::span<const std::string> digests) {
  if (digests.empty()) return {};
  if (digests.size() == 1) return digests[0];
  std::string ids = digests[0];
  for (size_t i = 1; i < digests.size(); i++) ids += " " + digests[i];
  return assets::sha256_hex({reinterpret_cast<const uint8_t*>(ids.data()), ids.size()});
}

std::vector<StageRecord> read_records(const fs::path& dir) {
  std::vector<StageRecord> out;
  std::ifstream f(dir / "stages.txt");
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream s(line);
    StageRecord r;
    if (s >> r.stage >> r.key) out.push_back(r);
  }
  return out;
}

fs::path program_dir(const fs::path& dir, bool second) {
  return second ? dir / kSecondProgram : dir;
}

std::vector<fs::path> program_dirs(const fs::path& dir) {
  if (dir.filename() == kSecondProgram) return {dir, dir.parent_path()};
  return {dir};
}

std::string recorded_key(const fs::path& given, const std::string& stage) {
  const fs::path dir = program_dirs(given).back();
  for (const StageRecord& r : read_records(dir)) {
    if (r.stage == stage) return r.key;
  }
  return "";
}

namespace {
std::string records_but(const fs::path& dir, const std::string& stage) {
  std::string text;
  for (const StageRecord& r : read_records(dir)) {
    if (r.stage != stage) text += r.stage + " " + r.key + "\n";
  }
  return text;
}
}  // namespace

bool write_record(const fs::path& dir, const std::string& stage, const std::string& key) {
  return write_text(dir / "stages.txt", records_but(dir, stage) + stage + " " + key + "\n");
}

bool drop_record(const fs::path& dir, const std::string& stage) {
  return recorded_key(dir, stage).empty() ||
         write_text(dir / "stages.txt", records_but(dir, stage));
}

bool write_whole(const fs::path& path, std::span<const uint8_t> bytes) {
  return !content::put_file(path, bytes);
}

bool write_text(const fs::path& path, const std::string& text) {
  return write_whole(path, {reinterpret_cast<const uint8_t*>(text.data()), text.size()});
}

std::string safe_name(const std::string& name) {
  std::string out;
  for (const char raw : name) {
    const char c = raw >= 'A' && raw <= 'Z' ? char(raw - 'A' + 'a') : raw;
    if (c == '*') {
      out += "liq_";
    } else if (c == '+') {
      out += "anim_";
    } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-') {
      out += c;
    } else {
      out += '_';
    }
  }
  return out.empty() ? "_" : out;
}

}  // namespace ge::classic
