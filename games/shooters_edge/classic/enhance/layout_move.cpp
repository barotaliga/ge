// A cache of the earlier layout moved over to this one (layout.hpp, `settle_layout`).
//
// What an earlier pipeline left in a pack's folder, and in its second program's:
//   textures/<folder>/   albedo.png, relief.png (or normal.png, height.png and roughness.png),
//                        emissive.png, alpha.png
//   skins/<folder>/      the same, of a full-colour game's skins
//   models/<name>/       skin<k>.png, glow<k>.png
//   pictures/enhanced/   the 2D pictures
//   sounds/              the sounds
// A folder's name had lost its texture's ('*', '+' and '/' were letters): the indexes and the
// journals of runs cut off say whose it was.
//
// Each file is moved by a rename, so a full game's gigabytes take no time and no room, and a move
// cut short goes on where it stopped. Two are written anew: a picture whose see-through lay in a
// file of its own, and a relief kept as three.
//
// ge:summary Moves a pack's cache from the folder-a-texture layout to the drop-in one, by renames
// ge:keywords cache migrate move rename settle_layout old-layout albedo emissive index journal
// ge:skill classic enhance
// ge:test tests/classic_enhance_layout_test.cpp
#include <algorithm>
#include <atomic>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <utility>

#include "core/output.hpp"
#include "core/parallel.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/layout.hpp"

namespace ge::classic {

namespace fs = std::filesystem;

namespace {

constexpr const char* kLayoutFile = "layout.txt";
constexpr const char* kSettled = "2";
constexpr const char* kMoved = "2 moved";

std::vector<fs::path> folders_of(const fs::path& at) {
  std::vector<fs::path> out;
  std::error_code ec;
  for (fs::directory_iterator it(at, ec), end; !ec && it != end; it.increment(ec))
    if (it->is_directory(ec)) out.push_back(it->path());
  return out;
}

std::vector<fs::path> files_below(const fs::path& at, std::string_view ending) {
  std::vector<fs::path> out;
  std::error_code ec;
  for (fs::recursive_directory_iterator it(at, ec), end; !ec && it != end; it.increment(ec))
    if (it->is_regular_file(ec) && it->path().extension() == ending) out.push_back(it->path());
  return out;
}

// One program's folder moved.
class Move {
 public:
  Move(fs::path base, std::map<std::string, std::string> names)
      : base_(std::move(base)), names_(std::move(names)) {}

  void all() {
    // The walls first: a picture a wall and a model both wear is the wall's.
    for (const char* set : {"textures", "skins"}) {
      const std::vector<fs::path> folders = folders_of(base_ / set);
      // Side by side: those written anew take a while each.
      core::parallel_bands(folders.size(), [&](size_t lo, size_t hi) {
        for (size_t i = lo; i < hi; ++i) texture(folders[i]);
      });
    }
    for (const fs::path& f : folders_of(base_ / "models")) model(f);
    const fs::path flat = base_ / "pictures" / "enhanced";
    for (const fs::path& f : files_below(flat, ".png")) {
      fs::path name = f.lexically_relative(flat);
      over(f, picture_file(name.replace_extension().generic_string()));
    }
    const fs::path sounds = base_ / "sounds";
    for (const fs::path& f : files_below(sounds, ".wav"))
      over(f, sound_file(f.lexically_relative(sounds).generic_string()));
    clear(flat);
    for (const fs::path& f : folders_of(sounds)) clear(f);
  }
  size_t moved() const { return moved_; }
  size_t kept() const { return kept_; }

 private:
  fs::path base_;
  std::map<std::string, std::string> names_;  // a folder's texture or picture
  std::atomic<size_t> moved_ = 0, kept_ = 0;

  // Moves `from` to `to` below the program's folder. What is there already is newer.
  void over(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    if (!fs::exists(from, ec)) return;
    const fs::path at = base_ / to;
    if (fs::exists(at, ec)) {
      fs::remove(from, ec);
      return;
    }
    fs::create_directories(at.parent_path(), ec);
    fs::rename(from, at, ec);
    // Gone when another program moved it first.
    if (ec && fs::exists(from, ec)) {
      kept_++;
    } else {
      moved_++;
    }
  }

  // Removes the folder `at` and those in it that hold nothing any more.
  static void clear(const fs::path& at) {
    for (const fs::path& f : folders_of(at)) clear(f);
    std::error_code ec;
    fs::remove(at, ec);  // refuses one that holds something
  }

  // Whose folder `folder` is: as its index says, else as its name was made.
  std::string name_of(const std::string& set, const std::string& folder) const {
    if (const auto at = names_.find(set + "/" + folder); at != names_.end()) return at->second;
    if (folder.starts_with("liq_")) return "*" + folder.substr(4);
    if (folder.starts_with("anim_")) return "+" + folder.substr(5);
    return folder;
  }

  bool write(const fs::path& to, const lab::Picture& p) {
    if (write_whole(base_ / to, lab::encode_png(p))) {
      moved_++;
      return true;
    }
    kept_++;
    return false;
  }

  void texture(const fs::path& from) {
    const std::string set = from.parent_path().filename().string();
    const std::string name = name_of(set, from.filename().string());
    const fs::path to = set == "skins" ? painted_file(name + ".png") : texture_file(name);
    std::error_code ec;
    if (fs::exists(from / "alpha.png", ec)) {
      std::optional<lab::Picture> colour = lab::read_png((from / "albedo.png").string());
      const std::optional<lab::Picture> alpha = lab::read_png((from / "alpha.png").string());
      if (colour && alpha && colour->rgba.size() == alpha->rgba.size() &&
          !fs::exists(base_ / to, ec)) {
        for (size_t i = 0; i + 3 < colour->rgba.size(); i += 4)
          colour->rgba[i + 3] = alpha->rgba[i];
        if (!write(to, *colour)) return;
      }
      fs::remove(from / "albedo.png", ec);
      fs::remove(from / "alpha.png", ec);
    }
    over(from / "albedo.png", to);
    over(from / "emissive.png", luma_file(to));
    over(from / "relief.png", relief_file(to));
    if (fs::exists(from / "normal.png", ec) && !three(from, relief_file(to))) return;
    clear(from);
  }

  // A relief kept as three pictures, as one.
  bool three(const fs::path& from, const fs::path& to) {
    std::error_code ec;
    std::optional<lab::Picture> normal = lab::read_png((from / "normal.png").string());
    const std::optional<lab::Picture> height = lab::read_png((from / "height.png").string());
    const std::optional<lab::Picture> rough = lab::read_png((from / "roughness.png").string());
    if (normal && height && rough && height->rgba.size() == normal->rgba.size() &&
        rough->rgba.size() == normal->rgba.size() && !fs::exists(base_ / to, ec)) {
      for (size_t i = 0; i + 3 < normal->rgba.size(); i += 4) {
        normal->rgba[i + 2] = height->rgba[i];
        normal->rgba[i + 3] = rough->rgba[i];
      }
      if (!write(to, *normal)) return false;
    }
    for (const char* file : {"normal.png", "height.png", "roughness.png"})
      fs::remove(from / file, ec);
    return true;
  }

  void model(const fs::path& from) {
    const std::string name = from.filename().string();
    std::error_code ec;
    for (size_t k = 0; fs::exists(from / ("skin" + std::to_string(k) + ".png"), ec); ++k) {
      const fs::path to = skin_file(name, k);
      over(from / ("glow" + std::to_string(k) + ".png"), luma_file(to));
      over(from / ("skin" + std::to_string(k) + ".png"), to);
    }
    clear(from);
  }
};

// Whose each folder of the pack's cache `dir` was, by "<set>/<folder>", the second program's by
// "second/<set>/<folder>": its indexes, and the journals of runs cut off.
std::map<std::string, std::string> names_in(const fs::path& dir) {
  std::map<std::string, std::string> out;
  const auto read = [&out](std::istream&& in, const std::string& set, bool journal) {
    std::string line;
    while (std::getline(in, line)) {
      if (line.empty() || line[0] == '#') continue;
      if (journal) {  // "<item>\t<files written> <the index's line>"
        const size_t tab = line.find('\t');
        const size_t space = tab == std::string::npos ? tab : line.find(' ', tab);
        if (space == std::string::npos) continue;
        line.erase(0, space + 1);
      }
      std::istringstream s(line);
      std::string name, folder;
      if (!(s >> name >> folder)) continue;
      const std::string second = std::string(kSecondProgram) + "/";
      const bool of_second = folder.starts_with(second);
      if (of_second) folder.erase(0, second.size());
      std::string key = of_second ? second : "";
      key.append(set).append("/").append(folder);
      out.emplace(std::move(key), name);
    }
  };
  for (const std::string set : {"textures", "skins"})
    read(std::ifstream(dir / set / "index.txt"), set, false);
  read(std::ifstream(dir / "textures.partial"), "textures", true);
  read(std::ifstream(dir / "models.partial"), "skins", true);
  return out;
}

Layout layout_of(const fs::path& dir) {
  std::ifstream in(dir / kLayoutFile);
  std::string line;
  if (!std::getline(in, line)) return Layout::none;
  return line == kMoved ? Layout::moved : Layout::settled;
}

}  // namespace

Layout settle_layout(const fs::path& given) {
  if (given.empty()) return Layout::none;
  const fs::path dir = program_dirs(given).back();
  if (const Layout now = layout_of(dir); now != Layout::none) return now;
  static std::mutex lock;
  const std::lock_guard<std::mutex> held(lock);
  if (const Layout now = layout_of(dir); now != Layout::none) return now;
  std::error_code ec;
  if (!fs::is_directory(dir, ec)) return Layout::none;
  const std::map<std::string, std::string> all = names_in(dir);
  std::map<std::string, std::string> own, seconds;
  const std::string second = std::string(kSecondProgram) + "/";
  for (const auto& [key, name] : all)
    key.starts_with(second) ? (void)seconds.emplace(key.substr(second.size()), name)
                            : (void)own.emplace(key, name);
  size_t moved = 0, kept = 0;
  for (const bool of_second : {false, true}) {
    const fs::path base = program_dir(dir, of_second);
    if (!fs::is_directory(base, ec)) continue;
    Move move(base, of_second ? seconds : own);
    move.all();
    moved += move.moved();
    kept += move.kept();
  }
  if (kept > 0) {
    core::output::warn("The upscaled graphics in " + dir.string() +
                       " could not all be moved: " + std::to_string(kept) +
                       " files are in the way or cannot be written; next: check that the folder "
                       "can be written to, or delete it and it is made again.");
    return Layout::none;
  }
  if (!write_text(dir / kLayoutFile, std::string(moved > 0 ? kMoved : kSettled) + "\n"))
    return Layout::none;
  return moved > 0 ? Layout::moved : Layout::settled;
}

bool mark_settled(const fs::path& dir) {
  return write_text(program_dirs(dir).back() / kLayoutFile, std::string(kSettled) + "\n");
}

}  // namespace ge::classic
