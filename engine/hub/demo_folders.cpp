// The hub's demo folders, defined: the walk, the settle, the pack, the archive's copy.
//
// ge:summary The hub's demo folders defined: walk, settle, pack, take into the archive
// ge:keywords hub demo-folders scan settle pack
// ge:skill net
// ge:test tests/hub_config_test.cpp
#include "hub/demo_folders.hpp"

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>

#include "core/inflate.hpp"
#include "replay/stream.hpp"

namespace ge::hub {

namespace fs = std::filesystem;

namespace {

constexpr int kDepth = 5;            // folders under each one named
constexpr int kMostEntries = 50000;  // a look stops after this many (a folder of the game's packs)

std::optional<std::vector<uint8_t>> read_all(const fs::path& p) {
  std::ifstream in(p, std::ios::binary);
  if (!in) return std::nullopt;
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)),
                              std::istreambuf_iterator<char>());
}

// What the file is to the hub: 0 nothing, 1 a replay file or a run, 2 a game's recording.
int kind_of(const fs::path& p, const HubSpec& spec) {
  std::string ext = p.extension().string();
  std::transform(ext.begin(), ext.end(), ext.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  if (ext == ".ged" || ext == ".inputs") return 1;
  if (!spec.demo_pack) return 0;
  if (ext == ".gz") {
    ext = p.stem().extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  }
  return std::find(spec.demo_endings.begin(), spec.demo_endings.end(), ext) !=
                 spec.demo_endings.end()
             ? 2
             : 0;
}

int64_t seconds_of(fs::file_time_type t) {
  const auto sys = std::chrono::time_point_cast<std::chrono::seconds>(
      t - fs::file_time_type::clock::now() + std::chrono::system_clock::now());
  return sys.time_since_epoch().count();
}

}  // namespace

int demo_folders_scan(DemoFolders& f, Archive& a, const HubSpec& spec, int64_t now_s,
                      std::vector<std::string>& errors) {
  int taken = 0, entries = 0;
  std::error_code ec;
  const fs::path archive = a.dir.empty() ? fs::path() : fs::weakly_canonical(a.dir, ec);
  for (const std::string& dir : f.dirs) {
    ec.clear();
    fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, ec);
    for (const fs::recursive_directory_iterator end; !ec && it != end; it.increment(ec)) {
      if (++entries > kMostEntries) return taken;
      std::error_code e2;
      if (it->is_directory(e2)) {
        const std::string name = it->path().filename().string();
        if (it.depth() >= kDepth - 1 || (!name.empty() && name[0] == '.') ||
            (!archive.empty() && fs::weakly_canonical(it->path(), e2) == archive))
          it.disable_recursion_pending();
        continue;
      }
      if (!it->is_regular_file(e2)) continue;
      const fs::path& p = it->path();
      const int kind = kind_of(p, spec);
      if (kind == 0) continue;
      const int64_t size = static_cast<int64_t>(it->file_size(e2));
      const int64_t time = seconds_of(it->last_write_time(e2));
      if (e2 || now_s - time < f.settle_s) continue;
      DemoFolders::Seen& seen = f.seen[p.string()];
      if (seen.size == size && seen.time == time) continue;
      seen = {size, time};
      if (kind == 2) {  // packed by the game already: its .ged beside it is taken instead
        fs::path ged = p;
        if (ged.extension() == ".gz") ged.replace_extension();
        ged.replace_extension(".ged");
        if (fs::exists(ged, e2)) continue;
      }
      std::optional<std::vector<uint8_t>> bytes = read_all(p);
      if (bytes && kind == 1 && now_s - time < f.open_s && p.extension() != ".inputs" &&
          !ge::replay::read_trailer(*bytes)) {
        seen = {};  // no end yet: most likely still recorded
        continue;
      }
      std::string error;
      if (bytes && kind == 2) {
        if (p.extension() == ".gz") {
          bytes = core::inflate_gzip(*bytes);
          if (!bytes) error = "its gzip does not unpack";
        }
        std::vector<uint8_t> packed;
        if (bytes && !spec.demo_pack(p.filename().string(), *bytes, packed, error)) bytes.reset();
        if (bytes) *bytes = std::move(packed);
      } else if (!bytes) {
        error = "it could not be read";
      }
      const AddResult r =
          bytes ? archive_add(a, *bytes, now_s, {kLocalTag}, error) : AddResult::refused;
      if (r == AddResult::added) {
        taken++;
        f.taken++;
      }
      if (r != AddResult::refused) continue;
      f.refused++;
      errors.push_back(p.string() + ": " + error);
    }
  }
  return taken;
}

}  // namespace ge::hub
