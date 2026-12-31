// The metadata file beside a demo, and its folder's index (demo_beside.hpp).
//
// ge:summary Reads duel.mvd.json and demos.json for the DEMOS list, each index once
// ge:keywords demo-beside facts_beside sidecar folder-index folder-index sha256 index-cache
// ge:skill replay classic
// ge:test tests/shooters_edge_demo_library_test.cpp
#include "shooters_edge/client/demos/demo_beside.hpp"

#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "assets/sha256.hpp"
#include "core/file_time.hpp"
#include "core/read_file.hpp"
#include "replay/metadata.hpp"
#include "replay/metadata_index.hpp"
#include "shooters_edge/client/demos/demo_facts.hpp"
#include "shooters_edge/client/demos/demo_metadata.hpp"

namespace shooters_edge::client {

namespace fs = std::filesystem;
namespace gr = ge::replay;
namespace md = ge::replay::metadata;

namespace {

constexpr uintmax_t kFileMost = 16u << 20;    // a demo's own metadata file, bytes
constexpr uintmax_t kIndexMost = 512u << 20;  // a folder's index, bytes
constexpr int kFoldersUp = 4;                 // an index tells of the folders below it too
constexpr size_t kIndexesKept = 4;

struct Entry {
  uint64_t size = 0;
  std::string sha256, modified;
  gr::RecordingFacts facts;
};
using Entries = std::unordered_map<std::string, Entry>;  // by the name from the index's folder

struct Index {
  fs::path file;
  uintmax_t size = 0;
  fs::file_time_type written;
  std::shared_ptr<const Entries> entries;
};

struct Indexes {
  std::mutex m;
  std::vector<Index> kept;  // the newest asked for last
};

Indexes& indexes() {
  static Indexes all;
  return all;
}

bool read_text(const fs::path& file, uintmax_t most, md::Metadata& out) {
  std::error_code ec;
  const uintmax_t size = fs::file_size(file, ec);
  if (ec || size > most) return false;
  std::vector<uint8_t> text;
  std::string error;
  return ge::core::read_file(file, text) &&
         md::read_metadata({reinterpret_cast<const char*>(text.data()), text.size()}, out, error);
}

// Nothing for a demo told in part, or of no game this build plays.
std::optional<gr::RecordingFacts> whole_facts(const md::Demo& demo) {
  if (!md::known(demo.problems).empty() || !plays_recordings_of(demo.game.value_or(""))) return {};
  gr::RecordingFacts f = listed_facts(demo);
  if (f.map.empty()) return {};
  return f;
}

std::shared_ptr<const Entries> read_index(const fs::path& file) {
  auto out = std::make_shared<Entries>();
  md::Metadata told;
  if (!read_text(file, kIndexMost, told) || !told.index) return out;
  for (const md::Demo& d : told.demos)
    if (std::optional<gr::RecordingFacts> f = whole_facts(d))
      out->insert_or_assign(d.filename, Entry{.size = static_cast<uint64_t>(d.size.value_or(0)),
                                              .sha256 = d.sha256.value_or(""),
                                              .modified = d.modified.value_or(""),
                                              .facts = std::move(*f)});
  return out;
}

// The index `file` as it is now; null: there is none.
std::shared_ptr<const Entries> index_at(const fs::path& file) {
  std::error_code ec;
  const uintmax_t size = fs::file_size(file, ec);
  if (ec) return nullptr;
  const fs::file_time_type written = fs::last_write_time(file, ec);
  if (ec) return nullptr;
  Indexes& all = indexes();
  const std::lock_guard lock(all.m);  // the others wait for the one that reads it
  for (Index& x : all.kept)
    if (x.file == file) {
      if (x.size != size || x.written != written)
        x = {.file = file, .size = size, .written = written, .entries = read_index(file)};
      return x.entries;
    }
  if (all.kept.size() >= kIndexesKept) all.kept.erase(all.kept.begin());
  all.kept.push_back({.file = file, .size = size, .written = written, .entries = read_index(file)});
  return all.kept.back().entries;
}

// The entry of `demo` in the nearest index that has one for which `same` holds.
template <class Same>
std::optional<gr::RecordingFacts> indexed(const fs::path& demo, const Same& same) {
  std::string name = demo.filename().generic_string();
  fs::path folder = demo.parent_path();
  for (int up = 0; up <= kFoldersUp; up++) {
    if (const auto entries = index_at(folder / md::kIndexName))
      if (const auto it = entries->find(name); it != entries->end() && same(it->second))
        return it->second.facts;
    if (!folder.has_filename() || folder == folder.parent_path()) break;
    name.insert(0, folder.filename().generic_string() += "/");
    folder = folder.parent_path();
  }
  return {};
}

}  // namespace

std::optional<gr::RecordingFacts> facts_beside(const fs::path& demo) {
  std::error_code ec;
  if (fs::exists(md::metadata_beside(demo), ec)) return {};  // believed before an index
  const uintmax_t size = fs::file_size(demo, ec);
  if (ec) return {};
  const fs::file_time_type written = fs::last_write_time(demo, ec);
  if (ec) return {};
  const std::string modified = md::date_text(ge::core::unix_seconds(written));
  return indexed(demo, [&](const Entry& e) { return e.size == size && e.modified == modified; });
}

std::optional<gr::RecordingFacts> facts_beside(const fs::path& demo,
                                               std::span<const uint8_t> bytes) {
  std::string sha;  // worked out when something asks for it
  const auto same = [&](const std::string& told) {
    if (told.empty()) return false;
    if (sha.empty()) sha = ge::assets::sha256_hex(bytes);
    return told == sha;
  };
  if (md::Metadata own; read_text(md::metadata_beside(demo), kFileMost, own) && !own.index &&
                        !own.demos.empty() && same(own.demos.front().sha256.value_or("")))
    if (std::optional<gr::RecordingFacts> f = whole_facts(own.demos.front())) return f;
  return indexed(demo, [&](const Entry& e) { return e.size == bytes.size() && same(e.sha256); });
}

uint64_t beside_number(const std::string& demo) {
  static constexpr std::string_view kOwn[] = {".ged", ".geds"};
  if (demo_ending(demo, kOwn)) return 0;
  uint64_t n = 0;
  const auto add = [&n](const fs::path& file) {
    std::error_code ec;
    const uintmax_t size = fs::file_size(file, ec);
    if (ec) return;
    const fs::file_time_type written = fs::last_write_time(file, ec);
    if (ec) return;
    for (const uint64_t v : {uint64_t{file.native().size()}, static_cast<uint64_t>(size),
                             static_cast<uint64_t>(written.time_since_epoch().count())})
      n = (n ^ v) * 1099511628211u + 1;
  };
  add(demo + ".json");
  fs::path folder = fs::path(demo).parent_path();
  for (int up = 0; up <= kFoldersUp; up++) {
    add(folder / md::kIndexName);
    if (!folder.has_filename() || folder == folder.parent_path()) break;
    folder = folder.parent_path();
  }
  return n;
}

}  // namespace shooters_edge::client
