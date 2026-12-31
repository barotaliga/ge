// A game's upscaled files taken out as a folder or a pack (share.hpp).
//
// ge:summary Packs the cache's drop-in folder: JPEG walls, packed PNGs, a .pak, .pk3 or folder
// ge:keywords share export pak pk3 folder jpeg png pack-limits part-file replace
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_share_test.cpp
#include "shooters_edge/enhance/share.hpp"

#include <algorithm>
#include <cctype>
#include <initializer_list>
#include <mutex>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "capture/jpeg.hpp"
#include "core/read_file.hpp"
#include "core/side_work.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/layout.hpp"
#include "shooters_edge/enhance/texture_set.hpp"
#include "vfs/pak.hpp"
#include "vfs/zip.hpp"

namespace ge::enhance {

namespace fs = std::filesystem;

namespace {

enum class Kind : uint8_t { folder, pak, zip };

Kind kind_of(const fs::path& out) {
  std::string end = out.extension().string();
  std::ranges::transform(end, end.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  if (end == ".pak") return Kind::pak;
  return end == ".zip" || (end.size() == 4 && end.starts_with(".pk")) ? Kind::zip : Kind::folder;
}

// A pack's directory holds a name in 56 bytes, its end among them, and its places in 31 bits.
constexpr size_t kPakName = 55;
constexpr uint64_t kPakBytes = 0x7fffffff;
constexpr size_t kZipFiles = 65535;

// A file that is taken: its path below the drop-in folder, and the one it is given.
struct Take {
  std::string from, as;
};

using File = std::pair<std::string, std::vector<uint8_t>>;

// Whether `path` is a wall's or a sky's colours: nothing in it is laid out to the texel.
bool is_surface(std::string_view path) {
  if (!path.starts_with("textures/") || path.ends_with("_luma.png")) return false;
  return std::ranges::none_of(
      std::initializer_list<std::string_view>{"textures/wad/", "textures/charsets/",
                                              "textures/models/"},
      [path](std::string_view folder) { return path.starts_with(folder); });
}

// The picture `png` made small, `path`'s ending with it. False: not a picture that reads.
bool make_small(std::vector<uint8_t>& png, std::string& path, int quality) {
  const std::optional<lab::Picture> p = lab::decode_png(png);
  if (!p) return false;
  bool solid = true;
  for (size_t i = 3; solid && i < p->rgba.size(); i += 4) solid = p->rgba[i] == 255;
  if (solid && is_surface(path)) {
    png = capture::encode_jpeg(p->width, p->height, p->rgba, quality, false);
    path.replace(path.size() - 4, 4, ".jpg");
  } else {
    png = solid ? lab::encode_png_rgb(p->width, p->height, p->rgba)
                : lab::encode_png_rgba(p->width, p->height, p->rgba);
  }
  return true;
}

// Every file below `at` that is taken, by its path there, sorted.
std::vector<Take> taken(const fs::path& at, bool sounds) {
  std::set<std::string> found;
  std::error_code ec;
  for (fs::recursive_directory_iterator it(at, ec), end; !ec && it != end; it.increment(ec)) {
    if (!it->is_regular_file(ec)) continue;
    const std::string end_of = it->path().extension().string();
    if (end_of == ".png" || (sounds && end_of == ".wav"))
      found.insert(it->path().lexically_relative(at).generic_string());
  }
  // A sky's two layers stand for it.
  std::erase_if(found, [&found](const std::string& f) {
    return f.ends_with(".png") && found.contains(f.substr(0, f.size() - 4) + "_solid.png");
  });
  std::vector<Take> out;
  out.reserve(found.size());
  for (const std::string& f : found) out.push_back({f, f});
  return out;
}

// What one map's faces show: its textures as the textures stage reads them.
bool map_textures(const Source& source, const std::string& map, classic::Palette* palette,
                  std::vector<PackTexture>* out, std::string* error) {
  const std::string one[] = {map};
  if (source.full_colour()) {
    const std::vector<std::string> all =
        classic::content::map_names(*source.files, *source.profile);
    if (std::ranges::find(all, map) != all.end() &&
        !files_textures(*source.files, *source.profile, out, error, one))
      return false;
  } else if (!pack_textures(source.content(), palette, out, error, *source.profile, one)) {
    return false;
  }
  if (out->empty()) *error = std::string(source.profile->what) + " has no map called " + map + ".";
  return !out->empty();
}

// Those textures' files below the cache folder `dir`, its skies' layers made when they are not yet.
bool map_taken(const Source& source, const fs::path& dir, const std::string& map,
               const std::vector<PackTexture>& textures, const classic::Palette& palette,
               const EnhanceOptions& how, std::vector<Take>* out, std::string* error) {
  const fs::path from = dir / classic::kDropIn;
  std::error_code ec;
  const auto path_of = [](const std::string& name) {
    return classic::texture_file(name).lexically_relative(classic::kDropIn).generic_string();
  };
  std::vector<PackTexture> skies;
  for (const PackTexture& t : textures)
    if (t.marks.sky && !fs::exists(from / path_of(t.name + "_solid"), ec)) skies.push_back(t);
  uint32_t files = 0;
  if (!source.full_colour() && !write_skies(skies, palette, how, dir, &files, error)) return false;
  std::set<std::string> found;
  for (const PackTexture& t : textures) {
    const bool layers = fs::exists(from / path_of(t.name + "_solid"), ec);
    const std::string file = path_of(t.name);
    const std::string glow = classic::luma_file(file).generic_string();
    for (const std::string& f :
         layers ? std::vector{path_of(t.name + "_solid"), path_of(t.name + "_alpha")}
                : std::vector{file, glow})
      if (fs::exists(from / f, ec)) found.insert(f);
  }
  // Quake's clients look in the map's own folder first.
  constexpr std::string_view kTextures = "textures/";
  const bool own_folder = source.profile->id == "q1";
  for (const std::string& f : found)
    out->push_back(
        {f, own_folder ? std::string(kTextures) + map + "/" + f.substr(kTextures.size()) : f});
  return true;
}

bool holds(const fs::path& at, const std::vector<uint8_t>& bytes) {
  std::vector<uint8_t> there;
  return core::read_file(at, there) && there == bytes;
}

bool write_folder(const std::vector<File>& files, const ShareOptions& o, std::string* error) {
  std::error_code ec;
  if (!o.replace)
    for (const File& f : files)
      if (fs::exists(o.out / f.first, ec) && !holds(o.out / f.first, f.second)) {
        *error = (o.out / f.first).string() +
                 " is there already and is another file. Nothing was written. Choose an empty "
                 "folder, or say --replace to write over it.";
        return false;
      }
  for (const File& f : files)
    if (!classic::write_whole(o.out / f.first, f.second)) {
      *error = "cannot write " + (o.out / f.first).string() + "; check the disk has room";
      return false;
    }
  return true;
}

bool write_file(const std::vector<File>& files, Kind kind, const ShareOptions& o, uint64_t* bytes,
                std::string* error) {
  uint64_t total = 0;
  for (const File& f : files) total += f.second.size() + f.first.size() + 200;
  if (total > kPakBytes || files.size() > kZipFiles) {
    *error = "The files take " + std::to_string(total / 1000000) + " MB in " +
             std::to_string(files.size()) +
             " files, more than one pack can hold. Give a folder's name instead.";
    return false;
  }
  std::vector<uint8_t> out;
  if (kind == Kind::pak) {
    for (const File& f : files)
      if (f.first.size() > kPakName) {
        *error = f.first + " is too long a name for a .pak. Name the file .pk3 instead.";
        return false;
      }
    if (!vfs::write_pak(files, &out, error)) return false;
  } else {
    out = vfs::write_stored_zip(files);
  }
  if (!classic::write_whole(o.out, out)) {
    *error = "cannot write " + o.out.string() + "; check the folder is there and the disk has room";
    return false;
  }
  *bytes = out.size();
  return true;
}

}  // namespace

bool share_upscaled(const Source& source, const fs::path& cache, const ShareOptions& opts,
                    ShareReport* report, std::string* error) {
  *report = {};
  const Kind kind = kind_of(opts.out);
  std::error_code ec;
  if (opts.out.empty()) {
    *error = "Say where to: a folder, or a file ending in .pak, .pk3 or .zip.";
    return false;
  }
  if (kind != Kind::folder && fs::exists(opts.out, ec) &&
      (!opts.replace || fs::is_directory(opts.out, ec))) {
    *error = opts.out.string() +
             " is there already. Choose another name, or say --replace to write over it.";
    return false;
  }
  if (kind == Kind::folder && fs::exists(opts.out, ec) && !fs::is_directory(opts.out, ec)) {
    *error = opts.out.string() + " is a file. Give a folder, or a name ending in .pak or .pk3.";
    return false;
  }
  RunOptions run = opts.run;
  run.only = {Stage::pack, Stage::pictures, Stage::textures, Stage::models};
  if (opts.sounds) run.only.push_back(Stage::sounds);
  classic::Palette palette;
  std::vector<PackTexture> of_map;
  std::set<std::string> asked;
  if (!opts.map.empty()) {
    if (!map_textures(source, opts.map, &palette, &of_map, error)) return false;
    for (const PackTexture& t : of_map) asked.insert("textures/" + classic::safe_name(t.name));
    run.only = {Stage::pack, Stage::textures};
    run.sooner = [&asked](const std::string& folder) { return asked.contains(folder); };
    run.only_sooner = true;
  }
  run.leg = opts.run.leg.part(0, 0.95);
  RunReport made;
  if (!run_pipeline(source, cache, run, &made, error)) return false;

  const fs::path from = made.dir / classic::kDropIn;
  std::vector<Take> paths;
  if (opts.map.empty()) {
    paths = taken(from, opts.sounds);
  } else if (!map_taken(source, made.dir, opts.map, of_map, palette, run.textures, &paths, error)) {
    return false;
  }
  if (paths.empty()) {
    *error = "There is nothing upscaled of " + std::string(source.profile->what) + " to take.";
    return false;
  }
  std::vector<File> files(paths.size());
  std::mutex lock;
  std::string unread;
  core::SideThreads how;
  how.most = run.textures.workers;
  const core::Ended ended =
      core::run_pieces(paths.size(), how, opts.run.leg.part(0.95, 1), [&](size_t i) {
        File& f = files[i];
        f.first = paths[i].as;
        const bool read =
            core::read_file(from / paths[i].from, f.second) &&
            (f.first.ends_with(".wav") || make_small(f.second, f.first, opts.jpeg_quality));
        if (read) return;
        const std::lock_guard<std::mutex> held(lock);
        unread = paths[i].from;
      });
  if (ended == core::Ended::given_up) {
    *error = "cancelled";
    return false;
  }
  if (!unread.empty()) {
    *error = "cannot read " + (from / unread).string() + "; delete it and upscale again";
    return false;
  }
  report->files = uint32_t(files.size());
  for (const File& f : files) report->bytes += f.second.size();
  return kind == Kind::folder ? write_folder(files, opts, error)
                              : write_file(files, kind, opts, &report->bytes, error);
}

std::string share_words(const classic::content::Profile& profile, const fs::path& out) {
  const bool folder = kind_of(out) == Kind::folder;
  const std::string what =
      folder ? "Copy what is in " + out.filename().string() : "Put " + out.filename().string();
  std::string end = out.extension().string();
  std::ranges::transform(end, end.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  // The endings ezQuake looks for.
  const bool rename = !folder && end != ".pak" && end != ".pk3" && end != ".pk4";
  if (profile.id != "q1")
    return what + " into the " + std::string(profile.base_dir) + " folder of " +
           std::string(profile.what) +
           ", for a client that reads replacement pictures. The game itself is not in it.";
  return what +
         " into the qw folder beside ezQuake (or into id1) and start it. Then type in its console: "
         "gl_lightmode 0; gl_consolefont conchars; vid_restart\n"
         "The first keeps the walls as bright as they were (ezQuake shows replaced ones darker), "
         "the "
         "second is for the new letters.\n"
         "If the walls look as before, type these too: gl_no24bit 0; gl_externalTextures_world 1; "
         "gl_externalTextures_bmodels 1; gl_lumatextures 1; vid_restart\n"
         "The game itself is not in it: whoever gets it needs their own Quake." +
         (rename ? "\nezQuake takes .pak, .pk3 and .pk4 by itself: name the file .pk3 there." : "");
}

}  // namespace ge::enhance
