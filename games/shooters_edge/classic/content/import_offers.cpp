// The games an import offers (import.hpp): installs found under the roots asked and the stores'
// own folders.
//
// ge:summary The classic games an import offers: installs found under roots and stores' folders
// ge:keywords import find_offers store_folders steam gog installs offers
// ge:skill classic vfs shooter
// ge:test tests/classic_content_import_test.cpp
#include "shooters_edge/classic/content/import.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <span>
#include <string>

#include "assets/sha256.hpp"
#include "shooters_edge/classic/content/import_internal.hpp"
#include "vfs/disc.hpp"
#include "vfs/lha.hpp"
#include "vfs/pak.hpp"
#include "vfs/unpack.hpp"
#include "vfs/zip.hpp"

namespace ge::classic::content {

namespace fs = std::filesystem;

using namespace detail::content_import;

namespace {

// Whether `dir` lies inside the data folder (a pack there is taken in already).
bool inside_data(const fs::path& dir, const std::string& data_root) {
  if (data_root.empty()) return false;
  std::error_code ec;
  const std::string d = fs::weakly_canonical(dir, ec).generic_string();
  const std::string r = fs::weakly_canonical(data_root, ec).generic_string();
  return d == r || d.starts_with(r + "/");
}

}  // namespace

std::vector<Offer> find_offers(const std::vector<std::string>& roots, const std::string& data_root,
                               const std::function<std::string(const Profile&)>& place) {
  std::vector<Offer> out;
  std::error_code ec;
  const auto place_of = [&](const Profile& g) {
    return place ? fs::path(place(g)) : fs::path(data_root) / std::string(g.id);
  };
  // The sources games were taken in from look for packs too: a pack beside a base game taken in
  // before packs were known.
  std::vector<std::string> all = roots;
  for (const classic::content::Profile& g : classic::content::kProfiles) {
    const fs::path dir = place_of(g);
    for (const fs::directory_entry& e : fs::directory_iterator(dir, ec)) {
      const std::string n = e.path().filename().string();
      if (!n.starts_with("taken") || !n.ends_with(".txt")) continue;
      std::ifstream in(e.path());
      for (std::string line; std::getline(in, line);)
        if (line.starts_with("source ") && fs::is_directory(line.substr(7), ec) &&
            std::find(all.begin(), all.end(), line.substr(7)) == all.end())
          all.push_back(line.substr(7));
    }
  }
  const auto taken = [&](const classic::content::Profile& g,
                         const classic::content::MissionPack& m) {
    return fs::is_regular_file(
        place_of(g) / std::string(m.folder) / classic::content::pack_name(g, 0), ec);
  };
  const auto offered = [&](const classic::content::MissionPack* m) {
    return std::any_of(out.begin(), out.end(), [&](const Offer& o) { return o.pack == m; });
  };
  const auto child = [&](const fs::path& dir, std::string_view name) {
    for (const fs::directory_entry& e : fs::directory_iterator(dir, ec))
      if (lower(e.path().filename().string()) == name) return e.path();
    return fs::path();
  };
  // A disc image or a zip that holds a pack: its listing read by seeks, never the whole file.
  using Listed = std::vector<std::pair<std::string, uint64_t>>;
  const auto offer_listed = [&](const fs::path& file, const Listed& names) {
    const auto has_folder = [&](std::string_view folder) {
      const std::string seg = "/" + lower(folder) + "/";
      return std::any_of(names.begin(), names.end(), [&](const auto& n) {
        return ("/" + lower(n.first)).find(seg) != std::string::npos;
      });
    };
    for (const auto& [n, size] : names) {
      const std::string l = lower(n);
      const std::string folder = last_part(parent_of(l));
      for (const classic::content::Profile& g : classic::content::kProfiles) {
        if (last_part(l) != lower(classic::content::pack_name(g, 0))) continue;
        bool other_base = false;
        for (const classic::content::Profile& o : classic::content::kProfiles)
          other_base = other_base || (&o != &g && has_folder(o.base_dir));
        const bool named_here = !other_base || has_folder(g.base_dir);
        for (const classic::content::MissionPack& m : g.packs) {
          if (size != m.size && (folder != lower(m.folder) || !named_here)) continue;
          if (offered(&m) || taken(g, m)) continue;
          out.push_back({file.string(), &g, &m});
        }
      }
    }
  };
  const auto look_inside = [&](const fs::path& file) {
    const std::string e = lower(file.extension().string());
    Listed names;
    std::string why;
    if (e == ".zip") {
      std::vector<vfs::ZipEntry> entries;
      if (!vfs::list_zip_file(file.string(), &entries, &why)) return;
      for (const vfs::ZipEntry& z : entries) {
        std::string n = z.name;
        std::replace(n.begin(), n.end(), '\\', '/');
        names.emplace_back(std::move(n), z.size);
      }
    } else {
      // A track's .bin beside its cue sheet is read through the sheet.
      if (e == ".bin" && fs::exists(fs::path(file).replace_extension(".cue"), ec)) return;
      vfs::Disc disc;
      if (!vfs::open_disc(file.string(), &disc, &why)) return;
      for (const vfs::DiscFile& f : disc.files) names.emplace_back(f.path, f.size);
    }
    offer_listed(file, names);
  };
  int seen = 0, looked = 0;
  for (const std::string& r : all) {
    const fs::path root(r);
    if (!data_root.empty() && fs::weakly_canonical(root, ec) == fs::weakly_canonical(data_root, ec))
      continue;
    for (auto it = fs::recursive_directory_iterator(
             root, fs::directory_options::skip_permission_denied, ec);
         it != fs::recursive_directory_iterator() && seen < kOfferFolders; it.increment(ec)) {
      if (ec) break;
      if (it.depth() >= 3) it.disable_recursion_pending();
      if (it->is_regular_file(ec)) {
        const std::string e = lower(it->path().extension().string());
        if ((e == ".zip" || vfs::is_disc_image(it->path().string())) &&
            it->file_size(ec) >= kOfferImageBytes && looked < kOfferImages &&
            !inside_data(it->path().parent_path(), data_root)) {
          looked++;
          look_inside(it->path());
        }
        continue;
      }
      if (!it->is_directory(ec)) continue;
      seen++;
      const fs::path dir = it->path();
      const std::string name = lower(dir.filename().string());
      if (!inside_data(dir, data_root)) {
        for (const classic::content::Profile& g : classic::content::kProfiles) {
          const classic::content::MissionPack* m = classic::content::find_pack(g, name);
          if (m == nullptr || offered(m) || taken(g, *m)) continue;
          const fs::path held = child(dir, classic::content::pack_name(g, 0));
          if (held.empty()) continue;
          // Two games name a pack's folder alike (rogue): a first pack the size of another
          // game's known release is that one, not this game's.
          const uint64_t held_size = fs::file_size(held, ec);
          bool known_other = false;
          for (const classic::content::Profile& o : classic::content::kProfiles)
            for (const classic::content::MissionPack& p : o.packs)
              known_other = known_other || (&p != m && held_size != m->size && p.size == held_size);
          if (known_other) continue;
          // The pack beside this game's base folder: the install; another game's base folder
          // beside it: not this game's pack.
          const bool with_base = !child(dir.parent_path(), lower(g.base_dir)).empty();
          bool other_base = false;
          for (const classic::content::Profile& o : classic::content::kProfiles)
            other_base =
                other_base || (&o != &g && !child(dir.parent_path(), lower(o.base_dir)).empty());
          if (other_base && !with_base) continue;
          out.push_back({(with_base ? dir.parent_path() : dir).string(), &g, m});
        }
        for (const classic::content::Profile& g : classic::content::kProfiles)
          for (const classic::content::MissionPack& m : g.packs) {
            const fs::path first = child(dir, classic::content::pack_name(g, 0));
            const uint64_t size = first.empty() ? 0 : fs::file_size(first, ec);
            if (size != m.size || offered(&m) || taken(g, m) || base_like(name)) continue;
            fs::path top = dir;  // the folder under the root that holds it
            while (top.has_parent_path() && top.parent_path() != root && top != root)
              top = top.parent_path();
            out.push_back({top.string(), &g, &m});
          }
      }
    }
  }
  return out;
}

std::vector<std::string> store_folders() {
  std::vector<fs::path> roots, out;
  const char* home = std::getenv("HOME");
  const fs::path h = home != nullptr ? fs::path(home) : fs::path();
  std::vector<fs::path> steam;
  if (!h.empty()) {
    steam.push_back(h / "Library/Application Support/Steam");
    steam.push_back(h / ".steam/steam");
    steam.push_back(h / ".local/share/Steam");
  }
  steam.push_back("C:/Program Files (x86)/Steam");
  std::error_code ec;
  for (const fs::path& s : steam) {
    if (!fs::is_directory(s / "steamapps", ec)) continue;
    roots.push_back(s / "steamapps/common");
    // The other libraries: each `"path"  "<folder>"` line of libraryfolders.vdf.
    std::ifstream vdf(s / "steamapps/libraryfolders.vdf");
    for (std::string line; std::getline(vdf, line);) {
      const size_t k = line.find("\"path\"");
      if (k == std::string::npos) continue;
      const size_t a = line.find('"', k + 6),
                   b = a == std::string::npos ? a : line.find('"', a + 1);
      if (b == std::string::npos) continue;
      std::string p = line.substr(a + 1, b - a - 1);
      for (size_t at; (at = p.find("\\\\")) != std::string::npos;) p.replace(at, 2, "/");
      roots.push_back(fs::path(p) / "steamapps/common");
    }
  }
  roots.push_back("C:/GOG Games");
  roots.push_back("C:/Program Files (x86)/GOG Galaxy/Games");
  roots.push_back("/Volumes");
  if (const char* user = std::getenv("USER"); user != nullptr) {
    roots.push_back(fs::path("/media") / user);
    roots.push_back(fs::path("/run/media") / user);
  }
#if defined(_WIN32)
  for (char d = 'D'; d <= 'Z'; d++) roots.push_back(std::string(1, d) + ":/");
#endif
  std::set<std::string> seen;
  std::vector<std::string> result;
  for (const fs::path& r : roots) {
    if (!fs::is_directory(r, ec)) continue;
    const std::string s = fs::weakly_canonical(r, ec).generic_string();
    if (seen.insert(s).second) result.push_back(s);
  }
  return result;
}

}  // namespace ge::classic::content
