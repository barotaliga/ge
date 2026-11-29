// The recordings' folder, names and caps (demo_folder.hpp).
//
// ge:summary The recordings' folder, names and caps: the folder kept, the oldest cleared
// ge:keywords demo-folder demo_room demo_name demo_dir clear-old recordings-folder
// ge:skill replay net
// ge:test tests/server_demo_folder_test.cpp
#include "server/demo_folder.hpp"

#include <algorithm>
#include <system_error>
#include <vector>

namespace ge::server {

namespace fs = std::filesystem;

namespace {

bool is_recording(const fs::path& p) {
  const std::string ext = p.extension().string();
  return ext == ".ged" || ext == ".geds";
}

struct Kept {
  fs::path path;
  fs::file_time_type when;
  uintmax_t bytes = 0;
};

}  // namespace

DemoFolder demo_folder(const ServerConfig& c) {
  DemoFolder f;
  f.dir = c.demo_dir.empty() ? "demos" : c.demo_dir;
  f.prefix = c.demo_prefix;
  f.suffix = c.demo_suffix;
  f.max_bytes = int64_t{c.demo_max_kib} * 1024;
  f.max_dir_bytes = int64_t{c.demo_max_dir_kib} * 1024;
  f.clear_old = c.demo_clear_old;
  return f;
}

bool demo_dir(const fs::path& game_dir, const DemoFolder& f, fs::path& out, std::string& said) {
  const fs::path rel(f.dir);
  bool climbs = rel.is_absolute() || rel.has_root_name() || rel.has_root_directory();
  for (const fs::path& part : rel)
    if (part == "..") climbs = true;
  if (climbs) {
    said = "sv_demo_dir \"" + f.dir +
           "\" leaves the game's folder: name a folder inside it, such as demos";
    return false;
  }
  out = game_dir / rel;
  return true;
}

std::string demo_name(const DemoFolder& f, std::string_view stem) {
  return f.prefix + std::string(stem) + f.suffix;
}

bool demo_room(const fs::path& dir, const DemoFolder& f, std::string& said) {
  said.clear();
  if (f.max_dir_bytes <= 0) return true;
  std::error_code ec;
  std::vector<Kept> kept;
  uintmax_t total = 0;
  for (const fs::directory_entry& e : fs::directory_iterator(dir, ec)) {
    if (!e.is_regular_file(ec)) continue;
    Kept k{e.path(), e.last_write_time(ec), e.file_size(ec)};
    if (ec) continue;
    total += k.bytes;
    if (is_recording(k.path)) kept.push_back(std::move(k));
  }
  std::sort(kept.begin(), kept.end(), [](const Kept& a, const Kept& b) {
    return a.when != b.when ? a.when < b.when : a.path < b.path;
  });
  const auto cap = static_cast<uintmax_t>(f.max_dir_bytes);
  int removed = 0;
  for (const Kept& k : kept) {
    if (total <= cap || removed >= f.clear_old) break;
    if (!fs::remove(k.path, ec) || ec) continue;
    total -= std::min(total, k.bytes);
    removed++;
    said += (said.empty() ? "removed the oldest recordings to make room: " : ", ") +
            k.path.filename().string();
  }
  if (total <= cap) return true;
  said = "the recordings folder " + dir.string() + " holds " + std::to_string(total / 1024) +
         " kilobytes, over sv_demo_maxdirsize " + std::to_string(f.max_dir_bytes / 1024) +
         ": raise it, set sv_demo_clearold to remove the oldest, or clear the folder";
  return false;
}

}  // namespace ge::server
