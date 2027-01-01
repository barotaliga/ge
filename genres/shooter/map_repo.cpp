// A map fetched from a map repository (map_repo.hpp).
//
// ge:summary The map repository fetch: the address forms, the three shapes tried, a package's files
// ge:keywords map-repo map-repository github tree-listing package lfs-pointer map_repo_step
// ge:skill shooter net
// ge:test tests/shooter_map_repo_test.cpp
#include "shooter/map_repo.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <system_error>
#include <utility>

#include "core/json_read.hpp"
#include "vfs/search.hpp"

namespace ge::shooter {

namespace fs = std::filesystem;
namespace gn = ge::net;

namespace {

constexpr std::string_view kPointer = "version https://git-lfs.github.com/spec/";
// The stages: the two packs and the map under `maps/`, then (a repository's top only) the flat
// mirror's three (`<name>.bsp`, `<name>.pk3`, `<name>.bsp.zip`), then the package folder's listing.
constexpr int kStageFlat = 3, kStageFlatZip = 5, kStageList = 6;
// A site asked by the map's name (`MapRepo::by_name`): its one stage.
constexpr int kStageNamed = 7;
constexpr std::string_view kNameHere = "%m";

std::string folded(std::string_view text) {
  std::string out(text);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

bool starts(std::string_view text, std::string_view head) {
  return text.size() >= head.size() && text.substr(0, head.size()) == head;
}

bool is_pointer(const std::vector<uint8_t>& body) {
  return body.size() < 1024 && body.size() >= kPointer.size() &&
         std::equal(kPointer.begin(), kPointer.end(), body.begin());
}

// The folder a fetch's maps lie under in a repository, a `/` at its end; "" for its top (`.`).
std::string under(const MapRepoFetch& f) { return f.game == "." ? std::string() : f.game + "/"; }

std::string map_file(const MapRepoFetch& f) { return "maps/" + f.map + f.options.map_ending; }

// The candidate of `stage` as a path from the game folder, as it is kept ("" for the listing).
std::string candidate(const MapRepoFetch& f, int stage) {
  switch (stage) {
    case 0:
      return "maps/" + f.map + ".pak";
    case 1:
    case 4:
      return "maps/" + f.map + ".pk3";
    case 2:
    case 3:
    case 5:
      return map_file(f);
    default:
      return {};
  }
}

// ... as it is asked of the repository: a flat mirror holds the files at its top.
std::string asked(const MapRepoFetch& f, int stage) {
  switch (stage) {
    case 3:
      return f.map + f.options.map_ending;
    case 4:
      return f.map + ".pk3";
    case 5:
      return f.map + f.options.map_ending + ".zip";
    default:
      return candidate(f, stage);
  }
}

// `address` with the map's name where it goes.
std::string named_url(std::string address, std::string_view map) {
  const std::string name = gn::url_escape(std::string(map));
  for (size_t at = 0; (at = address.find(kNameHere, at)) != std::string::npos; at += name.size())
    address.replace(at, kNameHere.size(), name);
  return address;
}

bool is_pack_stage(int stage) { return stage == 0 || stage == 1 || stage == 4; }

// A zip holding the map (a flat mirror's `<name>.bsp.zip`): the map's bytes out of it, at its top
// or in any folder; false when it holds none.
bool unzip_map(const MapRepoFetch& f, std::vector<uint8_t> zip, std::vector<uint8_t>* out) {
  ge::vfs::SearchPath sp;
  std::string why;
  if (!ge::vfs::add_archive(&sp, "map.zip", std::move(zip), "", &why)) return false;
  const std::string want = folded(f.map + f.options.map_ending);
  for (const ge::vfs::Listed& l : ge::vfs::list(sp)) {
    const std::string name(l.name);
    const size_t slash = name.rfind('/');
    if ((slash == std::string::npos ? name : name.substr(slash + 1)) != want) continue;
    return ge::vfs::read(sp, l.ref, out, &why);
  }
  return false;
}

// A package file's path may be taken: plain, of a kind a map carries, and not a note in the
// package's top folder other than the map's own.
bool package_path_ok(const MapRepoFetch& f, std::string_view path) {
  if (path.empty() || path.size() > 200 || path.front() == '/' || path.back() == '/') return false;
  for (size_t at = 0; at <= path.size();) {
    size_t end = path.find('/', at);
    if (end == std::string_view::npos) end = path.size();
    const std::string_view part = path.substr(at, end - at);
    if (part.empty() || part == "." || part == "..") return false;
    at = end + 1;
  }
  for (const char c : path) {
    if (static_cast<unsigned char>(c) < 0x20 || c == '\\' || c == ':') return false;
  }
  const size_t dot = path.rfind('.');
  if (dot == std::string_view::npos) return false;
  const std::string kind = folded(path.substr(dot + 1));
  if (std::find(kMapRepoKinds.begin(), kMapRepoKinds.end(), kind) == kMapRepoKinds.end()) {
    return false;
  }
  if (path.find('/') == std::string_view::npos) return folded(path) == f.map + ".txt";
  return true;
}

// Whether the map found is the version wanted (`MapRepoOptions::accept`); one that is not is said.
bool wanted_version(MapRepoFetch& f, std::span<const uint8_t> map) {
  if (!f.options.accept || f.options.accept(map)) return true;
  f.said.push_back(f.repos[f.repo].named + ": its " + f.map + " is another version");
  return false;
}

// ... and the same of a pack, by its own bytes (`accept_pack`) and by its map's (`accept`).
bool wanted_pack(MapRepoFetch& f, const ge::vfs::SearchPath& pack,
                 const std::vector<uint8_t>& bytes) {
  if (f.options.accept_pack && !f.options.accept_pack(bytes)) {
    f.said.push_back(f.repos[f.repo].named + ": its " + f.map + " is another version");
    return false;
  }
  if (!f.options.accept) return true;
  std::vector<uint8_t> map;
  std::string why;
  const ge::vfs::FileRef* ref = ge::vfs::find(pack, map_file(f));
  return ref == nullptr || !ge::vfs::read(pack, *ref, &map, &why) || wanted_version(f, map);
}

void ask(MapRepoFetch& f, gn::HttpFetch& fetch, const std::string& url, double now_s) {
  gn::HttpOptions o = f.options.http;
  o.most_bytes = size_t(std::min<uint64_t>(o.most_bytes, f.options.most_bytes));
  gn::http_start(fetch, url, o, now_s);
}

void fail(MapRepoFetch& f, std::string why) {
  f.state = MapRepoState::failed;
  f.error = std::move(why);
  gn::http_cancel(f.one);
  f.slots.clear();
}

void start_stage(MapRepoFetch& f, double now_s);

// The repository has no more shapes to try: the next one, or the end.
void next_repo(MapRepoFetch& f, double now_s) {
  f.listed.clear();
  f.files.clear();
  f.slots.clear();
  f.bytes = 0;
  ++f.repo;
  f.stage = 0;
  if (f.repo >= f.repos.size()) {
    fail(f, "no map repository holds " + f.map);
    return;
  }
  start_stage(f, now_s);
}

void start_stage(MapRepoFetch& f, double now_s) {
  const MapRepo& r = f.repos[f.repo];
  if (r.by_name) {
    f.stage = kStageNamed;
    ask(f, f.one, named_url(r.files, f.map), now_s);
    return;
  }
  // Only packs wanted: what may hold the map on its own is passed over.
  while (f.options.accept_pack && f.stage < kStageList && !is_pack_stage(f.stage)) ++f.stage;
  if (f.stage >= kStageFlat && f.stage <= kStageFlatZip && f.game != ".") f.stage = kStageList;
  if (f.stage < kStageList) {
    ask(f, f.one, r.files + gn::url_escape(under(f) + asked(f, f.stage)), now_s);
    return;
  }
  if ((r.list_head.empty() && r.list_tail.empty()) || f.options.accept_pack) {
    next_repo(f, now_s);
    return;
  }
  ask(f, f.one, r.list_head + gn::url_escape(under(f) + "package/" + f.map) + r.list_tail, now_s);
}

void finish(MapRepoFetch& f, MapRepoShape shape) {
  f.shape = shape;
  f.state = MapRepoState::done;
}

// The listing came: its files queued, or the next repository when it lists no such map.
void read_listing(MapRepoFetch& f, double now_s) {
  ge::core::FlatJson json;
  std::string why;
  const std::string text(f.one.body.begin(), f.one.body.end());
  if (!ge::core::read_flat(text, json, why, true)) {
    f.said.push_back(f.repos[f.repo].named + ": its listing of " + f.map + " does not read");
    next_repo(f, now_s);
    return;
  }
  if (const auto t = json.find("truncated"); t != json.end() && t->second.boolean) {
    f.said.push_back(f.repos[f.repo].named + ": its listing of " + f.map + " was cut short");
  }
  const std::string want = folded(map_file(f));
  bool has_map = false;
  for (size_t i = 0;; ++i) {
    const std::string key = "tree." + std::to_string(i);
    const auto path = json.find(key + ".path");
    if (path == json.end()) break;
    const auto type = json.find(key + ".type");
    if (type == json.end() || type->second.text != "blob") continue;
    if (!package_path_ok(f, path->second.text)) continue;
    if (f.listed.size() >= f.options.most_files) {
      f.said.push_back(f.map + ": more files than a map may bring; the rest passed over");
      break;
    }
    has_map = has_map || folded(path->second.text) == want;
    f.listed.push_back(path->second.text);
  }
  if (!has_map) {
    next_repo(f, now_s);
    return;
  }
  // The map first, so a package without one that reads fails early.
  std::stable_partition(f.listed.begin(), f.listed.end(),
                        [&](const std::string& p) { return folded(p) == want; });
  f.files.assign(f.listed.size(), {});
  for (size_t i = 0; i < f.listed.size(); ++i) f.files[i].first = f.listed[i];
  f.next = 0;
  f.left = f.listed.size();
  f.slots.clear();
}

std::string package_url(const MapRepoFetch& f, size_t file, bool media) {
  const MapRepo& r = f.repos[f.repo];
  return (media ? r.media : r.files) +
         gn::url_escape(under(f) + "package/" + f.map + "/" + f.listed[file]);
}

// A package's fetches moved on; true when every file is in or the package failed.
bool step_package(MapRepoFetch& f, double now_s) {
  for (size_t i = 0; i < f.slots.size();) {
    MapRepoFetch::Slot& s = f.slots[i];
    if (!gn::http_step(s.fetch, now_s)) {
      ++i;
      continue;
    }
    const bool ok = s.fetch.state == gn::HttpState::done && s.fetch.status == 200;
    if (ok && !s.media && !f.repos[f.repo].media.empty() && is_pointer(s.fetch.body)) {
      s.media = true;
      ask(f, s.fetch, package_url(f, s.file, true), now_s);
      continue;
    }
    if (ok && s.file == 0 && !wanted_version(f, s.fetch.body)) {
      next_repo(f, now_s);
      return f.state != MapRepoState::running;
    }
    if (ok) {
      f.bytes += s.fetch.body.size();
      f.files[s.file].second = std::move(s.fetch.body);
    } else if (s.file == 0) {
      f.said.push_back(f.repos[f.repo].named + ": " + f.listed[0] + " did not come");
      next_repo(f, now_s);
      return f.state != MapRepoState::running;
    } else {
      f.said.push_back(f.map + ": " + f.listed[s.file] + " did not come");
    }
    --f.left;
    f.slots.erase(f.slots.begin() + ptrdiff_t(i));
    if (f.bytes > f.options.most_bytes) {
      fail(f, f.map + " is larger than a map may be (" + std::to_string(f.options.most_bytes) +
                  " bytes)");
      return true;
    }
  }
  const size_t most = size_t(std::clamp(f.options.connections, 1, 8));
  while (f.next < f.listed.size() && f.slots.size() < most) {
    MapRepoFetch::Slot& s = f.slots.emplace_back();
    s.file = f.next++;
    ask(f, s.fetch, package_url(f, s.file, false), now_s);
  }
  if (f.left != 0) return false;
  // Files that did not come are left out; the map itself came, or the package failed above.
  std::erase_if(f.files, [](const auto& file) { return file.second.empty(); });
  finish(f, MapRepoShape::package);
  return true;
}

// A site's answer to the map's name: the map's pack, a zip holding the map, or the map itself.
// Anything else, and another version, gives way to the next repository.
bool take_named(MapRepoFetch& f, double now_s) {
  const std::string pack_path = "maps/" + f.map + ".pk3";
  std::vector<uint8_t>& body = f.one.body;
  ge::vfs::SearchPath pack;
  std::string why;
  MapRepoShape shape = MapRepoShape::none;
  const bool is_pack = ge::vfs::open_map_pack(pack_path, body, map_file(f), &pack, &why);
  if (is_pack) {
    if (wanted_pack(f, pack, body)) shape = MapRepoShape::pack;
  } else if (!f.options.accept_pack) {
    std::vector<uint8_t> map;
    if (unzip_map(f, body, &map)) body = std::move(map);
    // A page of words where the map would be (the site has none of that name).
    const size_t word = size_t(
        std::find_if(body.begin(), body.end(), [](uint8_t c) { return c > ' '; }) - body.begin());
    if ((word == body.size() || body[word] != '<') && wanted_version(f, body))
      shape = MapRepoShape::map;
  }
  if (shape == MapRepoShape::none) {
    next_repo(f, now_s);
    return f.state != MapRepoState::running;
  }
  f.bytes = body.size();
  f.files.clear();
  f.files.emplace_back(is_pack ? pack_path : map_file(f), std::move(body));
  finish(f, shape);
  return true;
}

// One candidate's answer handled; true when the fetch as a whole is over.
bool step_one(MapRepoFetch& f, double now_s) {
  if (!gn::http_step(f.one, now_s)) return false;
  const MapRepo& r = f.repos[f.repo];
  if (f.one.state != gn::HttpState::done) {  // the address itself failed: no use asking it again
    f.said.push_back(r.named + ": " + f.one.error);
    next_repo(f, now_s);
    return f.state != MapRepoState::running;
  }
  const bool ok = f.one.status == 200 && !f.one.body.empty();
  if (f.stage == kStageList) {
    if (ok) {
      read_listing(f, now_s);
    } else {
      next_repo(f, now_s);
    }
    return f.state != MapRepoState::running;
  }
  if (f.stage == kStageNamed) {
    if (ok) return take_named(f, now_s);
    next_repo(f, now_s);
    return f.state != MapRepoState::running;
  }
  if (ok && is_pointer(f.one.body) && !r.media.empty() && !starts(f.one.url, r.media)) {
    ask(f, f.one, r.media + gn::url_escape(under(f) + asked(f, f.stage)), now_s);
    return false;
  }
  if (ok) {
    const std::string path = candidate(f, f.stage);
    bool fits = true;
    if (f.stage == kStageFlatZip) {
      std::vector<uint8_t> map;
      if (!unzip_map(f, std::move(f.one.body), &map)) {
        f.said.push_back(r.named + ": " + asked(f, f.stage) + " holds no " + map_file(f));
        ++f.stage;
        start_stage(f, now_s);
        return f.state != MapRepoState::running;
      }
      f.one.body = std::move(map);
    }
    if (is_pack_stage(f.stage)) {  // a pack must be this map's
      ge::vfs::SearchPath pack;
      std::string why;
      if (!ge::vfs::open_map_pack(path, f.one.body, map_file(f), &pack, &why)) {
        f.said.push_back(r.named + ": " + path + " is not this map's pack");
        ++f.stage;
        start_stage(f, now_s);
        return f.state != MapRepoState::running;
      }
      fits = wanted_pack(f, pack, f.one.body);
    } else {
      fits = wanted_version(f, f.one.body);
    }
    if (!fits) {
      ++f.stage;
      start_stage(f, now_s);
      return f.state != MapRepoState::running;
    }
    f.bytes = f.one.body.size();
    f.files.clear();
    f.files.emplace_back(path, std::move(f.one.body));
    finish(f, is_pack_stage(f.stage) ? MapRepoShape::pack : MapRepoShape::map);
    return true;
  }
  ++f.stage;
  start_stage(f, now_s);
  return f.state != MapRepoState::running;
}

bool write_file(const fs::path& at, const std::vector<uint8_t>& bytes, std::string* error) {
  std::error_code ec;
  fs::create_directories(at.parent_path(), ec);
  fs::path part = at;
  part += ".part";
  {
    std::ofstream out(part, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    if (!out) {
      *error = "map repository: " + part.string() +
               " could not be written; next: check the folder's rights and the disk's space";
      return false;
    }
  }
  fs::rename(part, at, ec);
  if (ec) {
    *error = "map repository: " + at.string() + " could not be put in place (" + ec.message() +
             "); next: check the folder's rights";
    return false;
  }
  return true;
}

}  // namespace

bool map_repo_name_ok(std::string_view name) {
  if (name.empty() || name.size() > 64 || name.front() == '.' || name.back() == '.') return false;
  for (const char c : name) {
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                    c == '_' || c == '-' || c == '+' || c == '.';
    if (!ok) return false;
  }
  return name.find("..") == std::string_view::npos;
}

bool map_repo_folder_ok(std::string_view folder) {
  if (folder == ".") return true;
  for (size_t at = 0; at <= folder.size();) {
    const size_t end = std::min(folder.find('/', at), folder.size());
    if (!map_repo_name_ok(folder.substr(at, end - at))) return false;
    at = end + 1;
  }
  return true;
}

bool read_map_repo(std::string_view text, MapRepo* out) {
  *out = MapRepo{};
  out->named = std::string(text);
  const std::string low = folded(text.substr(0, 28));
  std::string rest;
  if (starts(low, "github:")) {
    rest = std::string(text.substr(7));
  } else if (starts(low, "https://github.com/") || starts(low, "http://github.com/")) {
    rest = std::string(text.substr(text.find("github.com/") + 11));
  } else if (starts(low, "archive:") || starts(low, "https://archive.org/details/")) {
    // An Internet Archive item: its files lie under its download address.
    std::string item(text.substr(starts(low, "archive:") ? 8 : 28));
    while (!item.empty() && item.back() == '/') item.pop_back();
    const size_t slash = item.find('/');
    if (item.empty() || slash == 0 || !map_repo_name_ok(item.substr(0, slash))) return false;
    out->files = "https://archive.org/download/" + item + "/";
    out->page = "https://archive.org/details/" + item.substr(0, slash);
    return true;
  } else if (starts(low, "https://") || starts(low, "http://")) {
    gn::HttpUrl url;
    if (!gn::read_http_url(named_url(std::string(text), "map"), url)) return false;
    out->files = std::string(text);
    if (const size_t at = text.find(kNameHere); at != std::string_view::npos) {
      // The name belongs in the path: the host is the player's choice, never the map's.
      if (const size_t path = text.find('/', text.find("://") + 3); at < path) return false;
      out->by_name = true;
      out->page = std::string(text.substr(0, at));
      return true;
    }
    if (out->files.back() != '/') out->files += '/';
    out->page = out->files;
    return true;
  } else {
    return false;
  }
  while (!rest.empty() && rest.back() == '/') rest.pop_back();
  const size_t a = rest.find('/');
  if (a == std::string::npos || a == 0) return false;
  const std::string owner = rest.substr(0, a);
  const std::string tail = rest.substr(a + 1);
  const size_t b = tail.find('/');
  std::string repo = tail.substr(0, b);
  std::string folder = b == std::string::npos ? std::string() : tail.substr(b + 1);
  std::string ref = "HEAD";
  if (const size_t at = repo.find('@'); at != std::string::npos) {
    ref = repo.substr(at + 1);
    repo.resize(at);
  } else if (starts(folder, "tree/")) {
    folder.erase(0, 5);
    const size_t c = folder.find('/');
    ref = folder.substr(0, c);
    folder = c == std::string::npos ? std::string() : folder.substr(c + 1);
  }
  if (repo.size() > 4 && repo.substr(repo.size() - 4) == ".git") repo.resize(repo.size() - 4);
  if (repo.empty() || ref.empty()) return false;
  const std::string in =
      owner + "/" + repo + "/" + ref + "/" + (folder.empty() ? "" : folder + "/");
  out->files = "https://raw.githubusercontent.com/" + in;
  out->media = "https://media.githubusercontent.com/media/" + in;
  out->list_head = "https://api.github.com/repos/" + owner + "/" + repo + "/git/trees/" + ref +
                   ":" + (folder.empty() ? "" : gn::url_escape(folder) + "/");
  out->list_tail = "?recursive=1";
  out->page = "https://github.com/" + owner + "/" + repo + "/tree/" + ref +
              (folder.empty() ? "" : "/" + folder);
  return true;
}

std::vector<MapRepo> read_map_repos(std::string_view list) {
  std::vector<MapRepo> out;
  for (size_t at = 0; at < list.size();) {
    const size_t end = std::min(list.find_first_of(" ,;\t", at), list.size());
    MapRepo repo;
    if (end > at && read_map_repo(list.substr(at, end - at), &repo)) out.push_back(std::move(repo));
    at = end + 1;
  }
  return out;
}

void map_repo_start(MapRepoFetch& f, std::vector<MapRepo> repos, std::string game,
                    const std::string& map, const MapRepoOptions& options, double now_s) {
  map_repo_cancel(f);
  f = MapRepoFetch{};
  f.repos = std::move(repos);
  f.game = std::move(game);
  f.map = folded(map);
  f.options = options;
  f.state = MapRepoState::running;
  if (!map_repo_name_ok(f.map) || !map_repo_folder_ok(f.game)) {
    fail(f, map + " is not a name a map repository is asked for");
    return;
  }
  if (f.repos.empty()) {
    fail(f, "no map repository is set");
    return;
  }
  start_stage(f, now_s);
}

bool map_repo_step(MapRepoFetch& f, double now_s) {
  if (f.state != MapRepoState::running) return true;
  // A package's files once its listing is read; else the candidate asked now.
  if (f.stage == kStageList && !f.listed.empty()) return step_package(f, now_s);
  return step_one(f, now_s);
}

void map_repo_cancel(MapRepoFetch& f) {
  gn::http_cancel(f.one);
  for (MapRepoFetch::Slot& s : f.slots) gn::http_cancel(s.fetch);
  f.slots.clear();
  if (f.state == MapRepoState::running) f.state = MapRepoState::idle;
}

uint64_t map_repo_received(const MapRepoFetch& f) {
  uint64_t n = f.bytes;
  if (f.state == MapRepoState::running && f.stage != kStageList) n += gn::http_received(f.one);
  for (const MapRepoFetch::Slot& s : f.slots) n += gn::http_received(s.fetch);
  return n;
}

uint64_t map_repo_total(const MapRepoFetch& f) {
  const bool one = f.state == MapRepoState::running && f.stage != kStageList;
  return one && f.one.status == 200 && f.one.length > 0 ? static_cast<uint64_t>(f.one.length) : 0;
}

std::string map_repo_page(const MapRepoFetch& f) {
  return f.state == MapRepoState::done && f.repo < f.repos.size() ? f.repos[f.repo].page
                                                                  : std::string();
}

bool map_repo_file(const MapRepoFetch& f, std::string* name, std::vector<uint8_t>* bytes,
                   std::string* error) {
  if (f.state != MapRepoState::done || f.files.empty()) {
    *error = "map repository: nothing was fetched to keep; next: fetch the map first";
    return false;
  }
  if (f.shape != MapRepoShape::package) {
    *name = f.files[0].first;
    *bytes = f.files[0].second;
    return true;
  }
  bool zip = false;
  if (!ge::vfs::build_map_pack(f.files, map_file(f), bytes, &zip, error)) return false;
  *name = ge::vfs::map_pack_name(map_file(f), zip ? ".pk3" : ".pak");
  return true;
}

bool map_repo_map(const MapRepoFetch& f, std::vector<uint8_t>* bsp, std::string* error) {
  std::string name;
  std::vector<uint8_t> bytes;
  if (!map_repo_file(f, &name, &bytes, error)) return false;
  if (f.shape == MapRepoShape::map) {
    *bsp = std::move(bytes);
    return true;
  }
  ge::vfs::SearchPath pack;
  if (!ge::vfs::open_map_pack(name, bytes, map_file(f), &pack, error)) return false;
  const ge::vfs::FileRef* ref = ge::vfs::find(pack, map_file(f));
  if (ref != nullptr) return ge::vfs::read(pack, *ref, bsp, error);
  *error = "map repository: " + name + " holds no " + map_file(f);
  return false;
}

bool map_repo_keep(const MapRepoFetch& f, const std::string& dir, std::string* kept,
                   std::string* error) {
  std::vector<uint8_t> bytes;
  if (!map_repo_file(f, kept, &bytes, error)) return false;
  if (f.shape == MapRepoShape::package) {  // a pack of the other kind goes: a map has one
    std::error_code ec;
    for (const char* other : {".pak", ".pk3"})
      fs::remove(fs::path(dir) / ge::vfs::map_pack_name(map_file(f), other), ec);
  }
  return write_file(fs::path(dir) / *kept, bytes, error);
}

MapRepoHold map_repo_hold(MapRepoHost& h, const std::string& game, const std::string& map,
                          const std::string& dir, double now_s,
                          const std::function<void(const std::string&)>& say, std::string* file) {
  if (h.map != map || h.fetch.state == MapRepoState::idle) {
    h.map = map;
    h.said_s = now_s;
    map_repo_start(h.fetch, h.repos, game, map, h.options, now_s);
    say("The server lacks " + map + ": fetching it from a map repository.");
  }
  if (!map_repo_step(h.fetch, now_s)) {
    if (now_s - h.said_s >= 5) {
      h.said_s = now_s;
      say(map + ": " + std::to_string(map_repo_received(h.fetch) / 1024) + " kB so far.");
    }
    return MapRepoHold::waiting;
  }
  h.map.clear();
  MapRepoFetch done = std::move(h.fetch);
  h.fetch = MapRepoFetch{};
  for (const std::string& line : done.said) say(line);
  if (done.state != MapRepoState::done) {
    *file = done.error;
    say("The map stays: " + done.error + ".");
    return MapRepoHold::failed;
  }
  if (!map_repo_keep(done, dir, file, file)) {
    say("The map stays: " + map + " came but could not be kept.");
    return MapRepoHold::failed;
  }
  say(map + " is here. Get it yourself at " + map_repo_page(done));
  std::vector<MapRepoKept> book = read_map_repo_book(dir);
  std::erase_if(book, [file](const MapRepoKept& k) { return k.file == *file; });
  book.push_back({static_cast<int64_t>(std::time(nullptr)), *file});
  std::string why;
  std::vector<std::string> removed;
  if (!write_map_repo_book(dir, book, &why) ||
      !map_repo_trim(dir, h.keep_bytes, *file, &removed, &why))
    say("The map repository's book of kept maps could not be written: " + why + ".");
  for (const std::string& gone : removed)
    say(gone + " was removed: the maps from repositories are past sv_map_repo_keep.");
  return MapRepoHold::kept;
}

std::vector<MapRepoKept> read_map_repo_book(const std::string& dir) {
  std::vector<MapRepoKept> out;
  std::ifstream in(fs::path(dir) / kMapRepoBook);
  std::string line;
  while (std::getline(in, line)) {
    const size_t space = line.find(' ');
    if (space == std::string::npos || space == 0 || space + 1 >= line.size()) continue;
    MapRepoKept k;
    k.played = std::strtoll(line.substr(0, space).c_str(), nullptr, 10);
    k.file = line.substr(space + 1);
    if (!k.file.empty() && k.file.back() == '\r') k.file.pop_back();
    // Only the files a fetch keeps: under maps/, plain names (the book is never a way out).
    if (!starts(k.file, "maps/") || k.file.find("..") != std::string::npos ||
        k.file.find('/', 5) != std::string::npos)
      continue;
    out.push_back(std::move(k));
  }
  return out;
}

bool write_map_repo_book(const std::string& dir, const std::vector<MapRepoKept>& book,
                         std::string* error) {
  std::string text;
  for (const MapRepoKept& k : book) text += std::to_string(k.played) + " " + k.file + "\n";
  return write_file(fs::path(dir) / kMapRepoBook, std::vector<uint8_t>(text.begin(), text.end()),
                    error);
}

void map_repo_played(const std::string& dir, const std::string& map, int64_t unix_s) {
  std::vector<MapRepoKept> book = read_map_repo_book(dir);
  bool found = false;
  for (MapRepoKept& k : book) {
    const std::string stem = fs::path(k.file).stem().string();
    if (stem == map) {
      k.played = unix_s;
      found = true;
    }
  }
  std::string why;
  if (found) write_map_repo_book(dir, book, &why);
}

bool map_repo_trim(const std::string& dir, uint64_t keep_bytes, const std::string& spare,
                   std::vector<std::string>* removed, std::string* error) {
  std::vector<MapRepoKept> book = read_map_repo_book(dir);
  std::error_code ec;
  std::vector<std::pair<MapRepoKept, uint64_t>> held;
  uint64_t total = 0;
  for (MapRepoKept& k : book) {
    const uint64_t size = fs::file_size(fs::path(dir) / k.file, ec);
    if (ec) continue;  // gone from the disk: drops out of the book
    total += size;
    held.emplace_back(std::move(k), size);
  }
  std::stable_sort(held.begin(), held.end(),
                   [](const auto& a, const auto& b) { return a.first.played < b.first.played; });
  std::vector<MapRepoKept> left;
  for (auto& [k, size] : held) {
    if (keep_bytes > 0 && total > keep_bytes && k.file != spare &&
        fs::remove(fs::path(dir) / k.file, ec)) {
      total -= size;
      removed->push_back(k.file);
      continue;
    }
    left.push_back(std::move(k));
  }
  if (left.size() == book.size() && removed->empty()) return true;
  return write_map_repo_book(dir, left, error);
}

std::string map_repo_told(const MapRepoHost& h, const std::string& game) {
  if (h.repos.empty() || game.empty()) return {};
  std::string out = game;
  for (const MapRepo& r : h.repos) out += " " + r.named;
  return out;
}

bool read_map_repo_told(std::string_view told, std::string* game, std::vector<MapRepo>* repos) {
  const size_t space = told.find(' ');
  if (space == std::string_view::npos || space == 0) return false;
  *game = std::string(told.substr(0, space));
  if (!map_repo_folder_ok(*game)) return false;
  *repos = read_map_repos(told.substr(space + 1));
  return !repos->empty();
}

}  // namespace ge::shooter
