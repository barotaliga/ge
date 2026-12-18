// A map repository's index, read and fetched (map_repo_index.hpp).
//
// ge:summary A map repository's index file read, and asked of each repository in turn
// ge:keywords map-repo index maps-index map_repo_index_step read_map_repo_index
// ge:skill shooter net
// ge:test tests/shooter_map_repo_test.cpp
#include "shooter/map_repo_index.hpp"

#include <algorithm>
#include <cctype>
#include <utility>

namespace ge::shooter {

namespace gn = ge::net;

namespace {

constexpr size_t kMostText = size_t{1} << 20;

// Asks the current repository, or ends when none is left.
void ask_next(MapRepoIndex& x, double now_s) {
  if (x.repo >= x.repos.size()) {
    std::sort(x.names.begin(), x.names.end());
    x.names.erase(std::unique(x.names.begin(), x.names.end()), x.names.end());
    x.state = MapRepoState::done;
    return;
  }
  const std::string under = x.folder.empty() || x.folder == "." ? std::string() : x.folder + "/";
  gn::HttpOptions o = x.http;
  o.most_bytes = std::min(o.most_bytes, kMostText);
  gn::http_start(x.one, x.repos[x.repo].files + gn::url_escape(under + std::string(kMapRepoIndex)),
                 o, now_s);
}

}  // namespace

std::vector<std::string> read_map_repo_index(std::string_view text, size_t* passed) {
  std::vector<std::string> out;
  size_t bad = 0;
  size_t at = 0;
  while (at < text.size() && out.size() < kMapRepoIndexMost) {
    size_t end = text.find('\n', at);
    if (end == std::string_view::npos) end = text.size();
    std::string_view line = text.substr(at, end - at);
    at = end + 1;
    if (const size_t hash = line.find('#'); hash != std::string_view::npos) {
      line = line.substr(0, hash);
    }
    size_t from = 0;
    while (from < line.size() && std::isspace(static_cast<unsigned char>(line[from])) != 0) ++from;
    size_t to = from;
    while (to < line.size() && std::isspace(static_cast<unsigned char>(line[to])) == 0) ++to;
    if (to == from) continue;
    std::string name(line.substr(from, to - from));
    for (char& c : name) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (!map_repo_name_ok(name)) {
      ++bad;
      continue;
    }
    if (std::find(out.begin(), out.end(), name) == out.end()) out.push_back(std::move(name));
  }
  if (passed != nullptr) *passed = bad;
  return out;
}

void map_repo_index_start(MapRepoIndex& x, std::vector<MapRepo> repos, std::string folder,
                          const gn::HttpOptions& http, double now_s) {
  gn::http_cancel(x.one);
  x = MapRepoIndex{};
  x.repos = std::move(repos);
  x.folder = std::move(folder);
  x.http = http;
  x.state = MapRepoState::running;
  ask_next(x, now_s);
}

bool map_repo_index_step(MapRepoIndex& x, double now_s) {
  if (x.state != MapRepoState::running) return x.state == MapRepoState::done;
  if (!gn::http_step(x.one, now_s)) return false;
  const MapRepo& r = x.repos[x.repo];
  if (x.one.state != gn::HttpState::done) {
    x.said.push_back(r.named + ": " + x.one.error);
  } else if (x.one.status != 200) {
    x.said.push_back(r.named + ": no " + std::string(kMapRepoIndex) + " (" +
                     std::to_string(x.one.status) + ")");
  } else {
    size_t passed = 0;
    const std::string_view text(reinterpret_cast<const char*>(x.one.body.data()),
                                x.one.body.size());
    std::vector<std::string> got = read_map_repo_index(text, &passed);
    if (passed > 0) {
      x.said.push_back(r.named + ": " + std::to_string(passed) +
                       " lines of its index name no map that may be asked");
    }
    x.names.insert(x.names.end(), got.begin(), got.end());
  }
  ++x.repo;
  ask_next(x, now_s);
  return x.state == MapRepoState::done;
}

}  // namespace ge::shooter
