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
#include <memory>
#include <optional>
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

const Profile* archive_game(std::string_view name) {
  for (const Profile& p : kProfiles)
    if (archive_of(p, name) != nullptr) return &p;
  return nullptr;
}

const GameArchive* archive_of(const Profile& content, std::string_view name) {
  const std::string want = lower(std::string(name));
  const auto at = std::ranges::find(content.archives, want, &GameArchive::file);
  return at != content.archives.end() ? &*at : nullptr;
}

bool game_archive_head(std::span<const uint8_t> head) {
  constexpr std::string_view kWhole = "IWAD";
  return head.size() >= kWhole.size() && std::equal(kWhole.begin(), kWhole.end(), head.begin());
}

const GameArchive* archive_by_maps(const Profile& content, const GameArchive* named,
                                   const ge::vfs::LumpDirectory& lumps) {
  const auto holds = [&](MapPlace at) {
    const std::string want = lower(map_place_name(at));
    return std::ranges::any_of(lumps.lumps,
                               [&](const ge::vfs::Lump& l) { return lower(l.name) == want; });
  };
  // Its last map there, and not the next episode's first: a sample holds the first maps alone.
  const auto fits = [&](const GameArchive& a) {
    const std::vector<std::string> maps = map_place_names(a.maps);
    const std::optional<MapPlace> last = maps.empty() ? std::nullopt : map_place_named(maps.back());
    return last && holds(*last) && (a.maps.episodes == 0 || !holds({last->episode + 1, 1}));
  };
  if (named != nullptr && fits(*named)) return named;
  // Of several with the same maps, the plain release before one of a country or a kind.
  const GameArchive* other = nullptr;
  for (const GameArchive& a : content.archives)
    if (fits(a) && (other == nullptr || (!other->release.empty() && a.release.empty()))) other = &a;
  return other != nullptr ? other : named;
}

namespace {

// The directory of the archive at `path`, read by place; false with why it does not read.
bool directory_of(const fs::path& path, ge::vfs::LumpDirectory* out, std::string* why) {
  std::error_code ec;
  const uint64_t size = fs::file_size(path, ec);
  auto in = std::make_shared<std::ifstream>(path, std::ios::binary);
  if (ec || !*in) {
    *why = "it cannot be opened";
    return false;
  }
  const ge::vfs::BytesAt at = [in](uint64_t from, std::span<uint8_t> into) {
    in->clear();
    in->seekg(static_cast<std::streamoff>(from));
    in->read(reinterpret_cast<char*>(into.data()), static_cast<std::streamsize>(into.size()));
    return static_cast<size_t>(in->gcount()) == into.size();
  };
  return ge::vfs::read_lumps_in(at, size, out, why);
}

}  // namespace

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
      if (a == nullptr || !is_game_archive(it->path())) continue;
      FoundArchive f{a, it->path(), ""};
      if (ge::vfs::LumpDirectory lumps; directory_of(f.path, &lumps, &f.problem))
        f.archive = archive_by_maps(content, a, lumps);
      here.push_back(std::move(f));
    }
    // A disk lists a folder in any order: two spellings of one name are taken by name.
    std::ranges::sort(here, {}, [](const FoundArchive& f) { return f.path.filename().string(); });
    there.insert(there.end(), std::make_move_iterator(here.begin()),
                 std::make_move_iterator(here.end()));
  }
  // A damaged one only when no other is there.
  for (const bool damaged : {false, true})
    for (const GameArchive& a : content.archives)
      for (FoundArchive& f : there)
        if (f.archive == &a && f.problem.empty() != damaged) out.push_back(f);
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
