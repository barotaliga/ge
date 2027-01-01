// A demo's content pack, made and served (content.hpp).
//
// ge:summary A demo's or a map's content pack made from the viewer folder's packs, served by hash
// ge:keywords hub content pack demo files zstd pak cache
// ge:skill net
// ge:test tests/hub_content_test.cpp
#include "hub/content.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <utility>
#include <vector>

#include "hub/archive.hpp"
#include "hub/content_files.hpp"
#include "hub/finer.hpp"
#include "hub/games.hpp"
#include "hub/map_backends.hpp"
#include "mod/sha256.hpp"
#include "vfs/search.hpp"
#include "vfs/write_archive.hpp"
#include "vfs/zstd.hpp"
#include "web/file_list.hpp"
#include "web/viewer_args.hpp"

namespace ge::hub {

namespace {

namespace fs = std::filesystem;

constexpr int kContentMaxAgeS = 365 * 24 * 3600;  // a pack's name is its hash: it never changes

std::string lower(std::string_view s) {
  std::string out(s);
  for (char& c : out)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return out;
}

}  // namespace

bool is_hex64(std::string_view s) {
  return s.size() == 64 && std::all_of(s.begin(), s.end(), [](char c) {
           return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
         });
}

bool read_file(const fs::path& p, std::vector<uint8_t>& out) {
  std::ifstream f(p, std::ios::binary);
  if (!f) return false;
  out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  return true;
}

bool write_file(const fs::path& p, std::span<const uint8_t> bytes) {
  std::error_code ec;
  fs::create_directories(p.parent_path(), ec);
  const fs::path tmp = p.string() + ".part";
  {
    std::ofstream f(tmp, std::ios::binary);
    if (!f) return false;
    f.write(reinterpret_cast<const char*>(bytes.data()),
            static_cast<std::streamsize>(bytes.size()));
    f.close();  // a full disk may show only here
    if (!f) return false;
  }
  fs::rename(tmp, p, ec);
  return !ec;
}

bool several_games(const Site& site) {
  return site.games != nullptr && !site.games->list().empty();
}

std::string content_dir(const Site& site) {
  if (site.archive == nullptr || site.archive->dir.empty()) return "";
  return site.free() ? (fs::path(site.archive->dir) / "free").string() : site.archive->dir;
}

std::string content_path(std::string_view sha) {
  return "content/" + std::string(sha) + ".pak.zst";
}

std::string content_list_path(std::string_view sha) {
  return "content/" + std::string(sha) + ".files";
}

std::string content_file_path(std::string_view sha) {
  return "content/f/" + std::string(sha) + ".zst";
}

namespace {

// A pack made before: the index names it. False when there is none (or its pack is gone).
bool read_index(const Site& site, const fs::path& index, ContentPack& out) {
  std::ifstream f(index);
  std::string sha;
  uint64_t raw = 0;
  size_t files = 0, missing = 0;
  std::error_code ec;
  if (!(f >> sha >> raw >> files >> missing) || !is_hex64(sha) ||
      !fs::is_regular_file(fs::path(content_dir(site)) / content_path(sha), ec) ||
      !fs::is_regular_file(fs::path(content_dir(site)) / content_list_path(sha), ec))
    return false;  // a pack made before its files were kept by hash is made again
  out.sha = sha;
  out.bytes = fs::file_size(fs::path(content_dir(site)) / content_path(sha), ec);
  out.raw = raw;
  out.files = files;
  out.missing = missing;
  for (std::string map; f >> map;) out.missing_maps.push_back(map);
  return true;
}

// The subfolders beside the viewer's packs, by name (links followed, hidden ones left out).
std::vector<fs::path> viewer_folders(const Site& site) {
  std::vector<fs::path> out;
  std::error_code ec;
  if (site.viewer_dir.empty()) return out;
  for (fs::directory_iterator it(site.viewer_dir, ec), end; !ec && it != end; it.increment(ec)) {
    const std::string name = it->path().filename().string();
    std::error_code e2;
    if (!name.empty() && name[0] != '.' && fs::is_directory(it->path(), e2))
      out.push_back(it->path());
  }
  std::sort(out.begin(), out.end());
  return out;
}

// The viewer folder's packs mounted in the order the viewer mounts them, then the folders beside
// them, each a loose game folder with its maps' own packs over it.
bool mount_viewer_packs(const Site& site, vfs::SearchPath& sp, std::string& error) {
  if (site.free()) return mount_game_folder(sp, site.free_dir, error);
  std::vector<fs::path> packs;
  std::error_code ec;
  if (!site.viewer_dir.empty()) {
    for (fs::directory_iterator it(site.viewer_dir, ec), end; !ec && it != end; it.increment(ec)) {
      const std::string ext = lower(it->path().extension().string());
      if (it->is_regular_file(ec) && (ext == ".pak" || ext == ".pk3")) packs.push_back(it->path());
    }
  }
  std::sort(packs.begin(), packs.end());
  for (const fs::path& p : packs) {
    std::vector<uint8_t> bytes;
    std::string why;
    if (!read_file(p, bytes) ||
        !vfs::add_archive(&sp, p.filename().string(), std::move(bytes), "", &why)) {
      error = "the pack " + p.filename().string() + " beside the viewer does not read: " + why;
      return false;
    }
  }
  const std::vector<fs::path> folders = viewer_folders(site);
  for (const fs::path& d : folders)
    if (!mount_game_folder(sp, d, error)) return false;
  if (packs.empty() && folders.empty()) {
    error = "no pack beside the viewer to take the files from";
    return false;
  }
  return true;
}

// The files a pack of `game` is made from: that game's own (games.hpp), or on a hub of one game the
// packs beside the viewer. Null with the reason.
std::shared_ptr<const vfs::SearchPath> pack_files(const Site& site, std::string_view game,
                                                  std::string& error) {
  if (several_games(site)) {
    const GameFiles f = site.games->files(game);
    if (f.state == FilesState::opening) error = "the game's files are still being opened";
    if (f.state == FilesState::none) error = f.why;
    return f.files;
  }
  auto sp = std::make_shared<vfs::SearchPath>();
  if (!mount_viewer_packs(site, *sp, error)) return nullptr;
  return sp;
}

// Where a demo's pack is pointed at from: with several games by the game too, so a demo filed
// under another one is made again.
fs::path demo_index(const Site& site, std::string_view sha, std::string_view game) {
  return fs::path(content_dir(site)) / "content" /
         (std::string(sha) + (several_games(site) ? "-" + std::string(game) : "") + ".txt");
}

// Packed while a visitor waits and the hub's one thread with them: this level packs over ten times
// as fast as the highest one, and its files are a twentieth bigger.
constexpr vfs::ZstdLevel kPackLevel{9};

// One game's share of a pack: `names` (a name ending in '/' takes the folder) out of `sp`, put in
// the pack under `prefix`.
struct Share {
  std::string prefix;
  const vfs::SearchPath* sp = nullptr;
  std::vector<std::string> names;
  std::vector<FilmShare::Made> made = {};  // written as they are
};

// The files of a share gathered into `files`, and what this hub lacks of it: into `lacking` on one
// that sends only free content, for the list.
void gather(const Site& site, const HubSpec& spec, const Share& share,
            std::vector<std::pair<std::string, std::vector<uint8_t>>>& files,
            std::vector<std::string>& lacking, ContentPack& out) {
  const vfs::SearchPath& sp = *share.sp;
  for (const FilmShare::Made& m : share.made) files.emplace_back(share.prefix + m.name, m.bytes);
  // The names asked for, the folders' files too.
  std::set<std::string> want;
  std::vector<std::string> folders;
  for (const std::string& n : share.names) {
    if (n.empty()) continue;
    if (n.back() == '/')
      folders.push_back(lower(n));
    else
      want.insert(lower(n));
  }
  if (!folders.empty()) {
    for (const vfs::Listed& l : vfs::list(sp)) {
      for (const std::string& f : folders)
        if (l.name.rfind(f, 0) == 0) want.insert(std::string(l.name));
    }
  }
  // A folder goes to the page by its own name: the visitor's copy may hold more of it.
  if (site.free())
    for (const std::string& f : folders) lacking.push_back(share.prefix + f);
  // Each name read once; what a file found names in turn (`file_needs_in`) joins the walk.
  std::vector<std::string> todo(want.rbegin(), want.rend());
  std::vector<std::string> more;
  while (!todo.empty()) {
    const std::string n = std::move(todo.back());
    todo.pop_back();
    const vfs::FileRef* ref = vfs::find(sp, n);
    std::vector<uint8_t> bytes;
    std::string why;
    if (ref == nullptr || !vfs::read(sp, *ref, &bytes, &why)) {
      out.missing++;
      if (site.free()) {
        lacking.push_back(share.prefix + n);
        continue;
      }
      const std::string map = share.prefix.empty() ? map_of_path(spec, n) : std::string();
      if (!map.empty() && std::find(out.missing_maps.begin(), out.missing_maps.end(), map) ==
                              out.missing_maps.end())
        out.missing_maps.push_back(map);
      continue;
    }
    if (spec.file_needs_in) {
      more.clear();
      spec.file_needs_in(n, bytes, sp, more);
      for (std::string& m : more) {
        m = lower(m);
        if (!m.empty() && m.back() != '/' && want.insert(m).second) todo.push_back(m);
      }
    }
    files.emplace_back(share.prefix + std::string(vfs::stored_name(sp, *ref)), std::move(bytes));
  }
}

// The pack of every share's files, kept under its hash and pointed at by `index`.
bool make_pack(const Site& site, const HubSpec& spec, std::span<const Share> shares,
               const fs::path& index, ContentPack& out, std::string& error) {
  std::vector<std::string> lacking;
  std::vector<std::pair<std::string, std::vector<uint8_t>>> files;
  for (const Share& share : shares) gather(site, spec, share, files, lacking, out);
  std::sort(files.begin(), files.end(),  // by name, as the names asked for were walked
            [](const auto& a, const auto& b) { return lower(a.first) < lower(b.first); });
  // What the free content lacks is part of what the pack is, so of its name: two matches that find
  // the same free files and lack different ones are two packs.
  if (site.free()) {
    std::string text;
    for (const std::string& n : lacking) text += n + "\n";
    files.emplace_back("ge-own.txt", std::vector<uint8_t>(text.begin(), text.end()));
  }
  std::vector<uint8_t> pak;
  if (!vfs::write_archive(files, &pak, &error)) return false;
  const std::vector<uint8_t> packed = vfs::zstd_pack(pak, kPackLevel);
  out.sha = mod::sha256_hex(packed.data(), packed.size());
  out.bytes = packed.size();
  out.raw = pak.size();
  out.files = files.size();
  std::error_code ec;
  const fs::path file = fs::path(content_dir(site)) / content_path(out.sha);
  if (!fs::is_regular_file(file, ec) && !write_file(file, packed)) {
    error = "the content pack could not be written under " + file.parent_path().string();
    return false;
  }
  // Each file on its own by the hash of its plain bytes, and their list (web/file_list.hpp).
  web::FileList listed;
  listed.pack = out.sha;
  listed.free = site.free();
  for (const std::string& n : lacking)
    (map_of_path(spec, n).empty() ? listed.own : listed.need).push_back(n);
  for (const auto& [name, bytes] : files) {
    web::ListedFile l;
    l.sha = mod::sha256_hex(bytes.data(), bytes.size());
    l.bytes = bytes.size();
    l.name = name;
    const fs::path one = fs::path(content_dir(site)) / content_file_path(l.sha);
    if (!fs::is_regular_file(one, ec) && !write_file(one, vfs::zstd_pack(bytes, kPackLevel))) {
      error = "a content file could not be written under " + one.parent_path().string();
      return false;
    }
    listed.files.push_back(std::move(l));
  }
  const std::string list = web::write_file_list(listed);
  if (!write_file(fs::path(content_dir(site)) / content_list_path(out.sha),
                  {reinterpret_cast<const uint8_t*>(list.data()), list.size()})) {
    error = "the content pack's file list could not be written";
    return false;
  }
  std::string line = out.sha + " " + std::to_string(out.raw) + " " + std::to_string(out.files) +
                     " " + std::to_string(out.missing);
  for (const std::string& m : out.missing_maps) line += " " + m;
  line += "\n";
  write_file(index, {reinterpret_cast<const uint8_t*>(line.data()), line.size()});
  return true;
}

// ... of one game's files.
bool make_pack(const Site& site, const HubSpec& spec, const vfs::SearchPath& sp,
               std::vector<std::string> names, const fs::path& index, ContentPack& out,
               std::string& error) {
  const Share share{"", &sp, std::move(names)};
  return make_pack(site, spec, {&share, 1}, index, out, error);
}

// What a film's pack is pointed at from; `-game`: the game it is played in, beside it.
fs::path film_index(const Site& site, std::string_view sha, const char* of = "") {
  return fs::path(content_dir(site)) / "content" / ("film-" + std::string(sha) + of + ".txt");
}

}  // namespace

bool film_content_kept(const Site& site, std::string_view sha, FilmContent& out) {
  out = {};
  if (site.archive == nullptr || site.archive->dir.empty()) return false;
  std::ifstream game(film_index(site, sha, "-game"));
  if (!game || !read_index(site, film_index(site, sha), out.pack)) return false;
  std::getline(game, out.game);
  return true;
}

bool film_content(const Site& site, const HubSpec& spec, std::string_view sha,
                  const std::string& file, FilmContent& out, std::string& error) {
  if (film_content_kept(site, sha, out)) return true;
  if (!spec.film_files) {
    error = "the page cannot draw films yet";
    return false;
  }
  if (site.archive == nullptr || site.archive->dir.empty()) {
    error = "this hub keeps no archive to keep the film's files in (--archive=<dir>)";
    return false;
  }
  movie::FilmFiles film;
  if (!film.open(fs::path(std::u8string(file.begin(), file.end())), error)) return false;
  // Each game's files, held as long as the pack is made of them.
  std::map<std::string, std::shared_ptr<const vfs::SearchPath>, std::less<>> held;
  std::string why;  // the last game this hub has none of
  const auto files = [&](std::string_view game) -> const vfs::SearchPath* {
    auto it = held.find(game);
    if (it == held.end()) {
      it = held.emplace(std::string(game), pack_files(site, game, why)).first;
      out.opening = out.opening ||
                    (several_games(site) && site.games->files(game).state == FilesState::opening);
    }
    return it->second.get();
  };
  std::vector<FilmShare> named;
  if (!spec.film_files({film, film.pack(), site.content, files}, named, error) || named.empty()) {
    if (error.empty()) error = why.empty() ? "the film names no game" : why;
    return false;
  }
  out.game = named[0].game;
  std::vector<Share> shares;
  for (FilmShare& n : named) {
    const vfs::SearchPath* sp = files(n.game);
    if (sp == nullptr) {
      error = why;
      return false;
    }
    shares.push_back({shares.empty() ? "" : web::guest_prefix(n.game), sp, std::move(n.names),
                      std::move(n.made)});
  }
  if (!make_pack(site, spec, shares, film_index(site, sha), out.pack, error)) return false;
  note_pack_game(content_dir(site), out.pack.sha, several_games(site) ? out.game : std::string());
  write_file(film_index(site, sha, "-game"),
             {reinterpret_cast<const uint8_t*>(out.game.data()), out.game.size()});
  return true;
}

void content_forget_film(const Site& site, std::string_view sha) {
  std::error_code ec;
  if (site.archive != nullptr && !site.archive->dir.empty()) fs::remove(film_index(site, sha), ec);
}

bool demo_content(const Site& site, const HubSpec& spec, std::string_view demo_sha,
                  ContentPack& out, std::string& error) {
  out = {};
  if (!spec.demo_files) {
    error = "the game names no demo's files";
    return false;
  }
  if (site.archive == nullptr || site.archive->dir.empty() || !is_hex64(demo_sha)) {
    error = "no archive holds the demo " + std::string(demo_sha);
    return false;
  }
  std::string game;
  if (several_games(site) && spec.demo_game)
    if (const DemoRow* row = archive_find(*site.archive, std::string(demo_sha)))
      game = spec.demo_game(*row);
  const fs::path index = demo_index(site, demo_sha, game);
  if (read_index(site, index, out)) {
    note_pack_game(content_dir(site), out.sha, game);
    return true;
  }
  std::vector<uint8_t> demo;
  if (!read_file(fs::path(site.archive->dir) / archive_path(demo_sha), demo)) {
    error = "the demo " + std::string(demo_sha) + " is not in the archive";
    return false;
  }
  std::vector<std::string> names;
  if (!spec.demo_files(demo, names, error)) return false;
  const auto files = pack_files(site, game, error);
  if (files == nullptr || !make_pack(site, spec, *files, names, index, out, error)) return false;
  note_pack_game(content_dir(site), out.sha, game);
  return true;
}

void content_forget_demo(const Site& site, std::string_view demo_sha) {
  if (site.archive == nullptr || site.archive->dir.empty() || !is_hex64(demo_sha)) return;
  std::error_code ec;
  if (!several_games(site)) {
    fs::remove(demo_index(site, demo_sha, ""), ec);
    return;
  }
  for (const HubGame& g : site.games->list()) fs::remove(demo_index(site, demo_sha, g.id), ec);
}

bool map_name_ok(std::string_view map) {
  if (map.empty() || map.size() > kMostMapName) return false;
  return std::all_of(map.begin(), map.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
  });
}

namespace {

// Any map's name may be asked of a hub that sends only free content, and each one keeps a few small
// files: this many a run, then no more.
constexpr size_t kMostLackingMaps = 1024;
bool lacking_map_taken(const fs::path& index) {
  static std::mutex lock;
  static std::set<std::string> made;
  const std::lock_guard<std::mutex> hold(lock);
  if (made.count(index.string()) != 0) return true;
  return made.size() < kMostLackingMaps && made.insert(index.string()).second;
}

// A line in the hub's log, once: a page asks again at every load.
void say_once(const HubSpec& spec, const std::string& line) {
  static std::mutex lock;
  static std::set<std::string> said;
  const std::lock_guard<std::mutex> hold(lock);
  if (said.insert(line).second) std::fprintf(stderr, "%s_hub: %s\n", spec.id.c_str(), line.c_str());
}

}  // namespace

bool map_content(const Site& site, const HubSpec& spec, std::string_view map, ContentPack& out,
                 std::string& error, std::string_view game, PackUse use) {
  out = {};
  const HubGame* of = several_games(site) ? site.games->find(game) : nullptr;
  const auto& less = of != nullptr ? of->preview_files : spec.preview_files;
  const bool preview = use == PackUse::preview && less;
  const auto& map_files = preview ? less : of != nullptr ? of->map_files : spec.map_files;
  if (!map_files) {
    error = "the game names no map's files";
    return false;
  }
  if (!map_name_ok(map)) {
    error = "'" + std::string(map) + "' is not a map's name (lower-case letters, digits, _ and -)";
    return false;
  }
  if (site.archive == nullptr || site.archive->dir.empty()) {
    error = "this hub keeps no archive to keep the map's pack in (--archive=<dir>)";
    return false;
  }
  const fs::path index = fs::path(content_dir(site)) / "content" /
                         (std::string(preview ? "preview-" : "map-") +
                          (of != nullptr ? of->id + "-" : "") + std::string(map) + ".txt");
  const std::string of_game = of != nullptr ? of->id : "";
  if (read_index(site, index, out)) {
    note_pack_game(content_dir(site), out.sha, of_game);
    return true;
  }
  const auto files = pack_files(site, game, error);
  if (files == nullptr) return false;
  const std::string bsp = "maps/" + std::string(map) + ".bsp";
  if (site.free() && vfs::find(*files, bsp) == nullptr) {
    // The visitor's own to bring; its page walks what it draws from there (web/own_files.hpp).
    if (!lacking_map_taken(index)) {
      error = "this hub has made ready as many maps it lacks as it keeps";
      return false;
    }
    if (!make_pack(site, spec, *files, {bsp}, index, out, error)) return false;
    note_pack_game(content_dir(site), out.sha, of_game);
    return true;
  }
  if (vfs::find(*files, bsp) == nullptr) {
    error = (of != nullptr ? "the hub's files of " + of->name + " do not hold the map "
                           : "no pack beside the viewer holds the map ") +
            std::string(map);
    out.missing_maps.push_back(std::string(map));
    return false;
  }
  std::vector<std::string> names;
  if (!map_files(map, *files, names, error) ||
      !make_pack(site, spec, *files, names, index, out, error)) {
    say_once(spec, (preview ? "preview pack for the map " : "content pack for the map ") +
                       (of_game.empty() ? "" : of_game + "/") + std::string(map) + ": " + error);
    return false;
  }
  note_pack_game(content_dir(site), out.sha, of_game);
  return true;
}

std::vector<std::string> viewer_maps(const Site& site) {
  // The packs are read again only when they change (they are tens of megabytes): the folder, each
  // pack's name, size and time.
  std::string key = site.viewer_dir + "|" + site.free_dir;
  std::error_code ec;
  if (!site.viewer_dir.empty()) {
    std::vector<std::string> parts;
    for (fs::directory_iterator it(site.viewer_dir, ec), end; !ec && it != end; it.increment(ec)) {
      const std::string ext = lower(it->path().extension().string());
      if (!it->is_regular_file(ec) || (ext != ".pak" && ext != ".pk3")) continue;
      parts.push_back(it->path().filename().string() + ":" + std::to_string(it->file_size(ec)) +
                      ":" +
                      std::to_string(static_cast<long long>(
                          it->last_write_time(ec).time_since_epoch().count())));
    }
    // A folder beside the packs: its maps' folder's time (a map fetched into it changes it).
    for (const fs::path& d : viewer_folders(site)) {
      std::error_code e2;
      const auto t = fs::last_write_time(d / "maps", e2);
      parts.push_back(
          d.filename().string() +
          "/:" + std::to_string(e2 ? 0LL : static_cast<long long>(t.time_since_epoch().count())));
    }
    std::sort(parts.begin(), parts.end());
    for (const std::string& p : parts) key += "|" + p;
  }
  static std::mutex lock;
  static std::string read_for;
  static std::vector<std::string> maps;
  const std::lock_guard<std::mutex> hold(lock);
  if (read_for == key) return maps;
  maps.clear();
  read_for = key;
  vfs::SearchPath sp;
  std::string error;
  if (!mount_viewer_packs(site, sp, error)) return maps;
  maps = maps_in(sp);
  return maps;
}

bool viewer_folders_hold_map(const Site& site, std::string_view map) {
  if (!map_name_ok(map)) return false;
  const std::string m(map);
  for (const fs::path& d : viewer_folders(site)) {
    for (const char* ending : {".bsp", ".pak", ".pk3"}) {
      std::error_code ec;
      if (fs::is_regular_file(d / "maps" / (m + ending), ec)) return true;
    }
  }
  return false;
}

bool content_answer(std::string_view path, const Site& site, Answer& out, const HubSpec* spec) {
  constexpr std::string_view kPrefix = "/content/", kExt = ".pak.zst", kList = ".files";
  constexpr std::string_view kFile = "f/", kFileExt = ".zst", kMap = "map/";
  if (path.rfind(kPrefix, 0) != 0) return false;
  const std::string_view name = path.substr(kPrefix.size());
  out = {};
  out.type = "text/plain; charset=utf-8";
  const bool kept = site.archive != nullptr && !site.archive->dir.empty();
  const auto serve = [&](const std::string& rel, bool text, std::string_view missing) {
    std::vector<uint8_t> bytes;
    if (rel.empty() || !kept || !read_file(fs::path(content_dir(site)) / rel, bytes)) {
      out.code = 404;
      out.body = std::string(missing) + "\n";
      return true;
    }
    out.type = text ? "text/plain; charset=utf-8" : "application/octet-stream";
    out.body.assign(bytes.begin(), bytes.end());
    out.max_age_s = kContentMaxAgeS;
    return true;
  };
  // One file by its hash, and a pack's list (web/file_list.hpp): named by hashes, never changing.
  if (name.rfind(kFile, 0) == 0) {
    const std::string_view f = name.substr(kFile.size());
    const bool ok =
        f.size() == 64 + kFileExt.size() && f.substr(64) == kFileExt && is_hex64(f.substr(0, 64));
    serve(ok ? content_file_path(f.substr(0, 64)) : "", false,
          "no such content file: a file is /content/f/<64 hex>.zst, kept for a pack");
    if (out.code == 200) out.lock = std::string(f.substr(0, 64));
    return true;
  }
  if (name.size() == 64 + kList.size() && name.substr(64) == kList && is_hex64(name.substr(0, 64)))
    return serve(content_list_path(name.substr(0, 64)), true,
                 "no such file list: a list is /content/<64 hex>.files, beside its pack");
  // A map's list by the map's name: made the first time, as the map's Play page makes it.
  if (name.rfind(kMap, 0) == 0) {
    // `<map>.files`, or `<game>/<map>.files` on a hub of several games.
    std::string_view m = name.substr(kMap.size());
    std::string game;
    if (const size_t slash = m.find('/'); slash != std::string_view::npos) {
      game = std::string(m.substr(0, slash));
      m = m.substr(slash + 1);
    }
    ContentPack pack;
    std::string why = "this hub makes no map's files";
    bool made = false;
    const bool list = m.size() > kList.size() && m.substr(m.size() - kList.size()) == kList;
    if (list) m.remove_suffix(kList.size());
    // A channel's page cannot say whose map its next recording is on: the one game that holds it.
    if (list && spec != nullptr && several_games(site) && game.empty())
      game = site.games->only_holding(m);
    if (list && spec != nullptr && several_games(site) != game.empty()) {
      made = map_content(site, *spec, m, pack, why, game);
      // One it lacks: the game may fetch it (map_backends.hpp); the page asks again meanwhile.
      MapWanted w;
      if (!made && several_games(site) && site.games->files(game).state == FilesState::opening)
        w.state = MapWant::fetching;
      else if (!made && !pack.missing_maps.empty())
        w = map_asked(*spec, game, std::string(m), site.unix_s);
      if (w.state == MapWant::fetching) {
        out.code = 202;
        out.body =
            web::write_list_wait({static_cast<uint64_t>(std::max<int64_t>(w.bytes, 0)),
                                  static_cast<uint64_t>(std::max<int64_t>(w.total, 0)), w.source});
        return true;
      }
      if (w.state == MapWant::ready) made = map_content(site, *spec, m, pack, why, game);
      if (w.state == MapWant::failed && !w.reason.empty()) why = w.reason;
    }
    if (!made) {
      out.code = 404;
      out.body = "no files for that map: " + why + "\n";
      return true;
    }
    serve(content_list_path(pack.sha), true, "the map's file list is gone");
    out.max_age_s = 0;  // the map's files may change when the packs beside the viewer do
    return true;
  }
  const bool shaped =
      name.size() == 64 + kExt.size() && name.substr(64) == kExt && is_hex64(name.substr(0, 64));
  std::vector<uint8_t> bytes;
  if (!shaped || site.archive == nullptr || site.archive->dir.empty() ||
      !read_file(fs::path(content_dir(site)) / content_path(name.substr(0, 64)), bytes)) {
    out.code = 404;
    out.body = "no such content pack: a pack is /content/<64 hex>.pak.zst, made for a demo\n";
    return true;
  }
  out.type = "application/octet-stream";
  out.body.assign(bytes.begin(), bytes.end());
  out.max_age_s = kContentMaxAgeS;
  out.lock = std::string(name.substr(0, 64));
  return true;
}

}  // namespace ge::hub
