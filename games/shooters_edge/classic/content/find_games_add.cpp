// A found game copied in (find_games.hpp `import_found`): its packs laid out as an install has
// them, whatever they were called and wherever they lay, for `import_game` to take in.
//
// ge:summary A found game laid out as an install from odd or several places, and taken in
// ge:keywords find-games import_found arrange layout add-game combined odd-folder rename-pack
// ge:skill classic
// ge:test tests/classic_content_find_games_test.cpp
#include <algorithm>
#include <filesystem>
#include <map>

#include "shooters_edge/classic/content/find_games_internal.hpp"
#include "shooters_edge/classic/content/import_internal.hpp"

namespace ge::classic::content {

using namespace detail::content_import;

namespace {

bool is_pack(std::string_view path) {
  const std::string e = ext_of(path);
  return e == ".pak" || e == ".pk3" || e == ".wad";
}

// What an install keeps beside its base folder and goes with the game.
bool goes_along(const Profile& p, std::string_view name) {
  return name == p.multiplayer_dir || name == "music" || name == "cdtracks" ||
         name == "soundtrack" || name == "patch";
}

// The files of `found` and of what goes with it, under the names an install has; its packs are
// left out (they are put in by name).
bool lay_out(const FoundGame& found, Tree* out, std::string* error) {
  const Profile& p = *found.game;
  if (!p.archives.empty()) return true;  // its archives are all there is of it
  const std::string folder(found.pack != nullptr ? found.pack->folder : p.base_dir);
  const std::string own = found.inside.empty()
                              ? lower(fs::path(found.source).filename().generic_string())
                              : lower(last_part(found.inside));
  const bool installed = found.pack == nullptr && own == p.base_dir;
  const auto take = [&](const Tree& t, const std::string& under, const std::string& as,
                        bool packs) {
    for (const TreeFile& f : t.files) {
      if (!lower(f.path).starts_with(lower(under)) || (!packs && is_pack(f.path))) continue;
      TreeFile c = f;
      c.path = as + f.path.substr(under.size());
      out->files.push_back(std::move(c));
    }
  };
  const auto beside = [&](const Tree& t, const std::string& above) {
    for (const TreeFile& f : t.files) {
      if (!lower(f.path).starts_with(lower(above))) continue;
      const std::string rest = f.path.substr(above.size());
      const size_t slash = rest.find('/');
      if (slash == std::string::npos ? ext_of(rest) == ".kpf"
                                     : goes_along(p, lower(rest.substr(0, slash)))) {
        TreeFile c = f;
        c.path = rest;
        out->files.push_back(std::move(c));
      }
    }
  };
  Tree t;
  if (!open_tree(found.source, &t, error)) return false;
  if (!found.inside.empty() || !fs::is_directory(found.source)) {
    out->disc = t.disc;
    out->image_stamp = t.image_stamp;
  }
  const std::string under = found.inside.empty() ? "" : found.inside + "/";
  take(t, under, folder + "/", false);
  if (!installed) return true;
  if (!found.inside.empty()) {
    const std::string above = parent_of(found.inside);
    beside(t, above.empty() ? "" : above + "/");
    return true;
  }
  // Only the folders that go with it are opened: what lies above an install may be a whole disk.
  std::error_code ec;
  const fs::path above = fs::path(found.source).parent_path();
  for (const fs::directory_entry& e : fs::directory_iterator(above, ec)) {
    const std::string name = e.path().filename().generic_string();
    if (e.is_directory(ec) && goes_along(p, lower(name))) {
      Tree b;
      if (open_tree(e.path().generic_string(), &b, error)) take(b, "", name + "/", true);
    } else if (ext_of(name) == ".kpf" && e.is_regular_file(ec)) {
      const fs::path& file = e.path();
      out->files.push_back(
          {name, e.file_size(ec), 0,
           // A reader that throws (out of memory) ends the import.
           // NOLINTNEXTLINE(bugprone-exception-escape)
           [file](std::vector<uint8_t>* b, std::string* err, const BytesTold& told) {
             return read_whole(file, b, err, told);
           }});
    }
  }
  return true;
}

}  // namespace

bool import_found(const FoundGame& found, const std::string& data_root, ImportReport* out,
                  std::string* error, const ImportOptions& opts) {
  ImportOptions o = opts;
  o.open = [&](Tree* tree, std::string* why) {
    if (!lay_out(found, tree, why)) return false;
    std::map<std::string, std::shared_ptr<Tree>> archives;  // those packs come out of
    for (const DataFile& f : found.files) {
      if (!f.problem.empty() && !FoundGame::needs(f)) continue;
      // A named archive stands at the top of its game's folder.
      const std::string path = (f.archive != nullptr ? "" : f.folder + "/") + f.name;
      if (f.inside.empty()) {
        const fs::path file(f.source);
        tree->files.push_back(
            {path, f.size, 0,
             // NOLINTNEXTLINE(bugprone-exception-escape)
             [file](std::vector<uint8_t>* b, std::string* e, const BytesTold& told) {
               return read_whole(file, b, e, told);
             }});
        continue;
      }
      std::shared_ptr<Tree>& t = archives[f.source];
      if (t == nullptr) {
        t = std::make_shared<Tree>();
        if (!open_tree(f.source, t.get(), why)) return false;
      }
      const auto at = std::ranges::find(t->files, f.inside, &TreeFile::path);
      if (at == t->files.end()) {
        *why = f.source + " no longer holds " + f.inside + "; search again";
        return false;
      }
      TreeFile c = *at;
      c.path = path;
      tree->files.push_back(std::move(c));
    }
    return true;
  };
  // Two games name a pack's folder alike: this one's is known.
  if (found.pack != nullptr)
    o.identify = [&](uint64_t, std::string_view, const Profile** game) {
      *game = found.game;
      return found.pack;
    };
  return import_game(found.source, data_root, out, error, o);
}

}  // namespace ge::classic::content
