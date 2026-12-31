// A visitor's own packs, defined (own_files.hpp): what a page takes from them, on any platform.
//
// ge:summary A visitor's own packs defined: their order, files taken by name or by hash
// ge:keywords web own-files take_own own_copy own_order free-content
// ge:skill net
// ge:test tests/web_own_files_test.cpp
#include "web/own_files.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "web/finer.hpp"

namespace ge::web {

namespace {

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

// The folder's place, then whether it is no numbered pack, its number, its name.
std::tuple<std::string, bool, long, std::string> place_of(const std::string& stored) {
  const size_t dash = std::min(stored.find('-'), stored.size());
  std::string name = lower(std::string_view(stored).substr(std::min(dash + 1, stored.size())));
  long n = 0;
  size_t at = 3;
  if (name.rfind("pak", 0) == 0)
    for (; at < name.size() && at < 9 && name[at] >= '0' && name[at] <= '9'; at++)
      n = n * 10 + (name[at] - '0');
  const bool numbered = at > 3 && at < name.size() && name[at] == '.';
  return {stored.substr(0, dash), !numbered, numbered ? n : 0, std::move(name)};
}

// `maps/dm4.bsp` -> `dm4`.
std::string_view map_name(std::string_view path) {
  path = path.substr(path.rfind('/') + 1);
  return path.substr(0, path.rfind('.'));
}

// For a game that hands in no walk: all but the other maps, the smallest first while they fit, so
// what is left out is films and music before models and sounds.
constexpr uint64_t kUnwalkedBytes = 128ull << 20;
std::vector<std::string> every_other_file(const vfs::SearchPath& own, const std::string& map) {
  const std::string folder = map.substr(0, map.find_last_of('/') + 1);
  const std::string ending = map.substr(std::min(map.find_last_of('.'), map.size()));
  std::vector<vfs::Listed> all = vfs::list(own);
  std::stable_sort(all.begin(), all.end(), [](const vfs::Listed& a, const vfs::Listed& b) {
    return a.ref.size < b.ref.size;
  });
  std::vector<std::string> out;
  uint64_t bytes = 0;
  for (const vfs::Listed& l : all) {
    if (l.name.starts_with(folder) && l.name.ends_with(ending)) continue;
    bytes += l.ref.size;
    if (bytes > kUnwalkedBytes) break;
    out.emplace_back(l.name);
  }
  return out;
}

}  // namespace

void own_order(std::vector<std::string>& names) {
  std::sort(names.begin(), names.end(),
            [](const std::string& a, const std::string& b) { return place_of(a) < place_of(b); });
}

std::string own_held(std::string_view name) { return "own:" + lower(name); }

bool take_own(const vfs::SearchPath& own, const OwnWalk& walk, const FileList& list,
              const std::set<std::string>& held, std::vector<NamedFile>& files,
              std::set<std::string>& names, std::string& error) {
  std::set<std::string> asked;
  std::vector<std::string> todo;
  std::vector<vfs::Listed> all;  // read at the first folder: a name ending in '/' takes it whole
  const auto ask = [&](std::string_view name) {
    std::string n = lower(name);
    if (n.empty() || !asked.insert(n).second) return;
    if (n.back() != '/') {
      todo.push_back(std::move(n));
      return;
    }
    if (all.empty()) all = vfs::list(own);
    for (const vfs::Listed& l : all)
      if (l.name.starts_with(n) && asked.insert(std::string(l.name)).second)
        todo.emplace_back(l.name);
  };
  for (const std::string& n : list.need) {
    if (vfs::find(own, n) == nullptr) {
      error = "This hub sends only free content, and the map " + std::string(map_name(n)) +
              " is not free. Choose your own copy of the game on the Your files page, then load "
              "this page again.";
      return false;
    }
    ask(n);
    std::vector<std::string> more;
    std::string why;  // a map the game cannot walk is drawn with what the list names
    if (!walk.map_files)
      more = every_other_file(own, lower(n));
    else if (!walk.map_files(map_name(n), own, more, why))
      more.clear();
    for (const std::string& m : more) ask(m);
  }
  for (const ListedFile& f : list.files) ask(f.name);
  for (const std::string& n : list.own) ask(n);
  while (!todo.empty()) {
    const std::string n = std::move(todo.back());
    todo.pop_back();
    const vfs::FileRef* f = vfs::find(own, n);
    if (f == nullptr) continue;
    names.insert(n);
    if (held.count(own_held(n)) != 0) continue;
    std::vector<uint8_t> bytes;
    if (!vfs::read(own, *f, &bytes, &error)) return false;
    if (walk.file_needs) {
      std::vector<std::string> more;
      walk.file_needs(n, bytes, own, more);
      for (const std::string& m : more) ask(m);
    }
    files.emplace_back(std::string(vfs::stored_name(own, *f)), std::move(bytes));
  }
  return true;
}

bool own_copy(const vfs::SearchPath& own, const ListedFile& f, std::vector<uint8_t>& out) {
  const vfs::FileRef* ref = vfs::find(own, f.name);
  std::string why;
  if (ref != nullptr && ref->size == f.bytes && vfs::read(own, *ref, &out, &why) && is(f, out))
    return true;
  out.clear();
  return false;
}

}  // namespace ge::web
