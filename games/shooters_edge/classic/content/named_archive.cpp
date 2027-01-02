// The games whose files lie in one named archive (named_archive.hpp).
//
// ge:summary The archives of an install found by name, in the order one wins over another
// ge:keywords named-archive find_archives archive_of is_game_archive environment_folder iwad
// ge:skill classic
// ge:test tests/classic_named_archive_test.cpp
#include "shooters_edge/classic/content/named_archive.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <system_error>

#include "shooters_edge/classic/content/profile.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

namespace {

std::string lower(std::string s) {
  for (char& c : s) c = c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
  return s;
}

// The entry of `dir` named `name` (lower case) in any letter case; "" when there is none.
fs::path entry_named(const fs::path& dir, std::string_view name) {
  std::error_code ec;
  for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
    if (lower(it->path().filename().string()) == name) return it->path();
  return {};
}

}  // namespace

const GameArchive* archive_of(const Profile& content, std::string_view name) {
  const std::string want = lower(std::string(name));
  const auto at = std::ranges::find(content.archives, want, &GameArchive::file);
  return at != content.archives.end() ? &*at : nullptr;
}

bool game_archive_head(std::span<const uint8_t> head) {
  constexpr std::string_view kWhole = "IWAD";
  return head.size() >= kWhole.size() && std::equal(kWhole.begin(), kWhole.end(), head.begin());
}

bool is_game_archive(const fs::path& path) {
  std::error_code ec;
  if (!fs::is_regular_file(path, ec)) return false;
  std::ifstream in(path, std::ios::binary);
  std::array<uint8_t, 4> head{};
  return in.read(reinterpret_cast<char*>(head.data()), head.size()) && game_archive_head(head);
}

std::vector<FoundArchive> find_archives(const Profile& content, const fs::path& root) {
  std::vector<FoundArchive> out;
  if (content.archives.empty()) return out;
  // Each folder listed once, in kArchiveFolders' order.
  std::vector<FoundArchive> there;
  for (const std::string_view folder : kArchiveFolders) {
    const fs::path dir = folder.empty() ? root : entry_named(root, folder);
    std::error_code ec;
    if (dir.empty() || !fs::is_directory(dir, ec)) continue;
    std::vector<FoundArchive> here;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
      const GameArchive* a = archive_of(content, it->path().filename().string());
      if (a != nullptr && is_game_archive(it->path())) here.push_back({a, it->path()});
    }
    // A disk lists a folder in any order: two spellings of one name are taken by name.
    std::ranges::sort(here, {}, [](const FoundArchive& f) { return f.path.filename().string(); });
    there.insert(there.end(), std::make_move_iterator(here.begin()),
                 std::make_move_iterator(here.end()));
  }
  for (const GameArchive& a : content.archives)
    for (FoundArchive& f : there)
      if (f.archive == &a) out.push_back(std::move(f));
  return out;
}

std::string environment_folder(const Profile& content) {
  if (content.archive_env.empty()) return "";
  // NOLINTNEXTLINE(concurrency-mt-unsafe): read at the start
  const char* v = std::getenv(std::string(content.archive_env).c_str());
  return v != nullptr ? v : "";
}

std::string archive_words(const GameArchive& archive, const Profile& content) {
  if (archive.game == content.what) return std::string(archive.release);
  return std::string(archive.game) +
         (archive.release.empty() ? "" : ", " + std::string(archive.release));
}

std::string archive_names(const Profile& content) {
  std::string out;
  for (size_t i = 0; i < content.archives.size(); i++)
    out += (i == 0                             ? ""
            : i + 1 == content.archives.size() ? " or "
                                               : ", ") +
           std::string(content.archives[i].file);
  return out;
}

}  // namespace ge::classic::content
