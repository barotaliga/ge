// The pipeline's stages (pipeline.hpp).
//
// ge:summary Runs the pipeline's stages, pack to pictures, skipping the ones that are current
// ge:keywords pipeline run stage key skip textures index lightmaps sounds wav pack notice models
// ge:keywords pictures
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_pipeline_test.cpp
#include "shooters_edge/classicenhance/pipeline.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <optional>
#include <set>

#include "brush/read.hpp"
#include "brush/wal.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classicenhance/lightmaps.hpp"
#include "shooters_edge/classicenhance/pictures.hpp"
#include "shooters_edge/classicenhance/upscaler.hpp"
#include "vfs/pak.hpp"

namespace ge::classicenhance {

namespace fs = std::filesystem;

namespace {

constexpr const char* kNotice =
    "This folder was made on this machine from your own copy of the classic packs. Everything\n"
    "here is read or derived from them, so keep it on this machine and do not share or publish\n"
    "it. Delete the folder at any time: the pipeline makes it again from the packs.\n";

std::string fnv_hex(const std::string& text) {
  uint64_t h = 1469598103934665603ull;
  for (const char c : text) h = (h ^ uint8_t(c)) * 1099511628211ull;
  static constexpr char kHex[] = "0123456789abcdef";
  std::string out(16, '0');
  for (int i = 15; i >= 0; i--, h >>= 4) out[size_t(i)] = kHex[h & 15];
  return out;
}

std::string lower_ascii(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
  return out;
}

std::string num(double v) {
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.3f", v);
  return buf;
}

// Which upscaler made the pictures: none (the kernel) keeps the key a run without one always had.
std::string network_key(const EnhanceOptions& e) {
  std::string key = e.fullbright_first == classic::kFullbrightFirst
                        ? ""  // Quake's range keeps the key a run before the field had
                        : " fullbright " + std::to_string(e.fullbright_first);
  if (e.network == nullptr) return key;
  return key + " network " + e.network->digest + " on " + (e.device ? e.device->name() : "cpu");
}

// THE PROGRAMS OF A FULL-COLOUR GAME: its search path, and its second program's beside it.
std::vector<const classic::content::SearchPath*> programs_of(const Source& src) {
  std::vector<const classic::content::SearchPath*> out{src.files.get()};
  if (src.second_files != nullptr) out.push_back(src.second_files.get());
  return out;
}

// A name the programs hold and the first of them that does.
struct Held {
  std::string name;
  const classic::content::SearchPath* files = nullptr;
};

// What `list` (a search path's names) gives over every program, a name once as `same` folds it.
template <typename List, typename Same>
std::vector<Held> held_by(const Source& src, const List& list, const Same& same) {
  std::vector<Held> out;
  std::set<std::string> seen;
  for (const classic::content::SearchPath* files : programs_of(src))
    for (std::string& name : list(*files))
      if (seen.insert(same(name)).second) out.push_back({std::move(name), files});
  return out;
}

std::string stage_key(Stage s, const RunOptions& o) {
  std::string text = stage_name(s);
  if (s == Stage::textures) {
    const EnhanceOptions& e = o.textures;
    text += " v" + std::to_string(kTextureStageVersion) + " scale " + std::to_string(e.scale) +
            " sharpen " + num(e.sharpen) + " grain " + num(e.grain) + " relief " + num(e.relief) +
            " limit " + std::to_string(o.texture_limit) + network_key(e);
    for (const std::string& m : o.maps) text += " map " + m;
  } else if (s == Stage::lightmaps) {
    // The rebake reads the enhanced albedo's means: a new texture stage reruns it.
    const LightmapOptions& l = o.lightmaps;
    text += " v" + std::to_string(kLightmapStageVersion) + " luxel " + num(l.luxel_m) +
            " samples " + std::to_string(l.samples) + " bounces " + std::to_string(l.bounces) +
            " after " + stage_key(Stage::textures, o);
  } else if (s == Stage::sounds) {
    const SoundOptions& d = o.sounds;
    text += " v" + std::to_string(kSoundStageVersion) + " rate " + std::to_string(d.rate) +
            " denoise " + num(d.denoise) + " floor " + num(d.floor_db) + " extend " +
            num(d.extend) + " to " + num(d.extend_to_hz) + " rolloff " + num(d.rolloff_db) +
            " knee " + num(d.knee);
  } else if (s == Stage::models) {
    const EnhanceOptions& e = o.textures;
    text += " v" + std::to_string(kModelStageVersion) + " scale " +
            std::to_string(o.models.skin_scale) + " sharpen " + num(e.sharpen) + " grain " +
            num(e.grain) + " relief " + num(e.relief) + network_key(e);
  } else if (s == Stage::pictures) {
    const EnhanceOptions& e = o.textures;
    text += " v" + std::to_string(kPictureStageVersion) + " scale " + std::to_string(e.scale) +
            " sharpen " + num(e.sharpen) + " grain " + num(e.grain) + network_key(e);
  } else {
    text += " v1";
  }
  return fnv_hex(text);
}

bool save_png(const fs::path& path, const assets::Image& img) {
  return classic::write_whole(path, lab::encode_png({img.width, img.height, img.rgba}));
}

// A STAGE'S RESUME JOURNAL, <dir>/<stage>.partial: its key on the first line, then one line an
// item finished ("<name>\t<what the stage keeps of it>"), appended as each item's files are
// written. A stage cut off (cancelled, killed, a failure) and run again with the same key skips
// every item the journal holds and takes its kept line instead of redoing the work; a changed key
// or --force starts the stage over. The journal goes once the stage's record is written.
struct Journal {
  fs::path path;
  std::map<std::string, std::string> done;
  std::ofstream out;

  void open(const fs::path& dir, const char* stage, const std::string& key, bool force) {
    path = dir / (std::string(stage) + ".partial");
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (!force) {
      std::ifstream in(path);
      std::string line;
      if (std::getline(in, line) && line == "key " + key) {
        while (std::getline(in, line)) {
          const size_t tab = line.find('\t');
          if (tab != std::string::npos) done[line.substr(0, tab)] = line.substr(tab + 1);
        }
      }
    }
    out.open(path, std::ios::trunc);
    out << "key " << key << "\n";
    for (const auto& [name, kept] : done) out << name << "\t" << kept << "\n";
    out.flush();
  }
  void finish() {
    out.close();
    std::error_code ec;
    fs::remove(path, ec);
  }
};

// The run's reports: a stage starting with its item count, and each item done. `item` is false
// once the run has been asked to stop, with the reason in `*error`. `resumed(name)` is the kept
// line of an item an earlier cut-off run of this stage finished (the journal above), else null;
// `keep(name, line)` journals an item once its files are written.
struct Reports {
  const RunOptions& o;
  Stage stage;
  Journal* journal = nullptr;
  uint32_t total = 0, done = 0, skipped = 0;

  const std::string* resumed(const std::string& name) {
    if (journal == nullptr) return nullptr;
    const auto it = journal->done.find(name);
    if (it == journal->done.end()) return nullptr;
    skipped++;
    return &it->second;
  }
  void keep(const std::string& name, const std::string& line) {
    if (journal == nullptr || !journal->out) return;
    journal->out << name << "\t" << line << "\n";
    journal->out.flush();
  }

  void started(size_t items) {
    total = uint32_t(items);
    if (o.progress) o.progress({Progress::Kind::started, stage, 0, total, {}, nullptr, nullptr});
  }
  bool item(const std::string& name, std::string* error, const assets::Image* before = nullptr,
            const assets::Image* after = nullptr) {
    done++;
    if (o.progress) o.progress({Progress::Kind::item, stage, done, total, name, before, after});
    if (o.cancel != nullptr && o.cancel->load()) {
      *error = "cancelled";
      return false;
    }
    return true;
  }
};

constexpr const char* kUnverified = "unverified: the player's own copy";

// The sounds stage of a set whose sounds are remade: nothing written, its key recorded.
bool leave_as_held(const KnownSet& set, Reports& rep, StageResult& r) {
  rep.started(0);
  r.note = std::string("left as the packs hold them: ") + set.what + " remade its sounds";
  return true;
}

bool run_pack(const Source& src, const fs::path& dir, Reports& rep, StageResult& r,
              std::string* error) {
  rep.started(1);
  const std::string first = classic::content::pack_name(*src.profile, 0);
  if (src.full_colour()) {
    // A full-colour game's packs stay in its install: the search path reads them there.
    const std::string text = "route " + std::string(route_name(src.route)) + "\npath " + src.path +
                             "\npack-sha256 " + src.pack_sha256 + "\nset-sha256 " + src.set_sha256 +
                             "\ngame " + std::string(src.profile->what) + "\n";
    if (!classic::write_text(dir / "NOTICE.txt", kNotice) ||
        !classic::write_text(dir / "source.txt", text)) {
      *error = "cannot write into " + dir.string() + "; check the cache folder is writable";
      return false;
    }
    r.files = 2;
    r.note = std::string(src.profile->what) + "'s packs, read in place: " + kUnverified;
    return rep.item(first, error);
  }
  bool copied = classic::write_whole(dir / "pack" / first, src.pack);
  for (const LaterPack& p : src.later)
    copied = copied && classic::write_whole(dir / "pack" / p.name, p.bytes);
  if (!copied || !classic::write_text(dir / "NOTICE.txt", kNotice)) {
    *error = "cannot write into " + dir.string() + "; check the cache folder is writable";
    return false;
  }
  std::string text = "route " + std::string(route_name(src.route)) + "\npath " + src.path +
                     "\npack-sha256 " + src.pack_sha256 + "\npack " +
                     (src.known != nullptr ? src.known->what : kUnverified) + "\n";
  for (const LaterPack& p : src.later) {
    text += "later " + p.name + " " + p.sha256 + " " +
            (p.known != nullptr ? p.known->what : kUnverified) + "\n";
  }
  if (src.set != nullptr) {
    text += "set " + std::string(src.set->id) + " " + src.set->what + "\n";
  } else if (!src.set_note.empty()) {
    text += "set none: " + src.set_note + "\n";
  }
  if (!src.zip_sha256.empty()) {
    text += "zip-sha256 " + src.zip_sha256 + "\nzip " +
            (src.zip ? src.zip->what : "not a known release zip; its pack is") + "\n";
  }
  if (!classic::write_text(dir / "source.txt", text)) {
    *error = "cannot write " + (dir / "source.txt").string();
    return false;
  }
  r.files = 3 + uint32_t(src.later.size());
  r.note = src.known != nullptr ? std::string("the pack, verified: ") + src.known->what
           : src.set != nullptr ? std::string("the packs' files, verified: ") + src.set->what
                                : std::string("the pack, ") + kUnverified;
  if (!src.later.empty()) r.note += "; and " + std::to_string(src.later.size()) + " later pack(s)";
  return rep.item(first, error);
}

// `rgba`'s alpha read bilinear at `w` x `h`, grey in the colours and opaque; nothing when the
// picture is opaque everywhere (a paletted game's, or a full-colour one with no alpha).
assets::Image alpha_of(const assets::Image& rgba, int w, int h) {
  if (rgba.width <= 0 || rgba.height <= 0 || w <= 0 || h <= 0) return {};
  bool any = false;
  for (size_t i = 3; i < rgba.rgba.size() && !any; i += 4) any = rgba.rgba[i] != 255;
  if (!any) return {};
  const auto at = [&](int x, int y) {
    x = (x % rgba.width + rgba.width) % rgba.width;  // a texture wraps
    y = (y % rgba.height + rgba.height) % rgba.height;
    return float(rgba.rgba[(size_t(y) * size_t(rgba.width) + size_t(x)) * 4 + 3]);
  };
  assets::Image out{w, h, std::vector<uint8_t>(size_t(w) * size_t(h) * 4, 255)};
  for (int y = 0; y < h; y++) {
    const float sy = (float(y) + 0.5f) * float(rgba.height) / float(h) - 0.5f;
    const int iy = int(std::floor(sy));
    const float fy = sy - float(iy);
    for (int x = 0; x < w; x++) {
      const float sx = (float(x) + 0.5f) * float(rgba.width) / float(w) - 0.5f;
      const int ix = int(std::floor(sx));
      const float fx = sx - float(ix);
      const float v = (1 - fy) * ((1 - fx) * at(ix, iy) + fx * at(ix + 1, iy)) +
                      fy * ((1 - fx) * at(ix, iy + 1) + fx * at(ix + 1, iy + 1));
      uint8_t* p = &out.rgba[(size_t(y) * size_t(w) + size_t(x)) * 4];
      p[0] = p[1] = p[2] = uint8_t(std::lround(std::clamp(v, 0.0f, 255.0f)));
    }
  }
  return out;
}

// Each picture of `textures` enhanced into `dir`/`folder`/<its safe name>/ (albedo, height,
// normal, roughness, emissive) and named in `folder`/index.txt; `glowing` counts those with glow.
bool enhance_set(const Source& src, const fs::path& dir, const char* folder_name,
                 const std::vector<PackTexture>& textures, const classic::Palette& palette,
                 const RunOptions& o, Reports& rep, StageResult& r, uint32_t* glowing_out,
                 std::string* error) {
  rep.started(textures.size());
  std::string index = "# name folder width height material glows (first map)\n";
  uint32_t glowing = 0;
  for (const PackTexture& t : textures) {
    if (const std::string* kept = rep.resumed(t.name)) {
      // "<files written> <its index line>"
      const size_t space = kept->find(' ');
      r.files += uint32_t(std::strtoul(kept->c_str(), nullptr, 10));
      const std::string line = space == std::string::npos ? "" : kept->substr(space + 1);
      index += line + "\n";
      if (line.find(" glows ") != std::string::npos) glowing++;
      if (!rep.item(t.name, error)) return false;
      continue;
    }
    const Material material = material_of(t.name, t.marks, src.profile->words);
    const Enhanced e =
        t.indexed.empty()
            ? enhance_texture(t.name, material, t.rgba, t.glow, o.textures)
            : enhance_texture(t.name, material, t.indexed, t.width, t.height, palette, o.textures);
    const uint32_t files_before = r.files;
    const std::string folder = classic::safe_name(t.name);
    const fs::path at = dir / folder_name / folder;
    bool ok = save_png(at / "albedo.png", e.albedo);
    r.files++;
    // A map this run does not make is removed: an earlier run's (another game's glow range, a
    // material since without relief) would otherwise still be read and drawn.
    const auto drop = [&at](const char* file) {
      std::error_code gone;
      fs::remove(at / file, gone);
    };
    if (e.height.width > 0) {
      ok = ok && save_png(at / "height.png", e.height) && save_png(at / "normal.png", e.normal) &&
           save_png(at / "roughness.png", e.roughness);
      r.files += 3;
    } else {
      for (const char* file : {"height.png", "normal.png", "roughness.png"}) drop(file);
    }
    if (e.glows) {
      ok = ok && save_png(at / "emissive.png", e.emissive);
      r.files++;
      glowing++;
    } else {
      drop("emissive.png");
    }
    // A full-colour picture's own alpha (what its material blends or cuts by: an armour's
    // shine, a grate's holes), upscaled beside the albedo, whose alpha is the glow.
    if (const assets::Image a = alpha_of(t.rgba, e.albedo.width, e.albedo.height); a.width > 0) {
      ok = ok && save_png(at / "alpha.png", a);
      r.files++;
    } else {
      drop("alpha.png");
    }
    if (!ok) {
      *error = "cannot write the maps of texture '" + t.name + "' under " + at.string();
      return false;
    }
    const std::string line = t.name + " " + folder + " " + std::to_string(t.width) + " " +
                             std::to_string(t.height) + " " + material_name(e.material) + " " +
                             (e.glows ? "glows" : "-") + " " + t.map;
    index += line + "\n";
    rep.keep(t.name, std::to_string(r.files - files_before) + " " + line);
    if (o.progress) {
      const assets::Image source =
          t.indexed.empty() ? t.rgba : classic::to_rgba(t.indexed, t.width, t.height, palette);
      if (!rep.item(t.name, error, &source, &e.albedo)) return false;
    } else if (!rep.item(t.name, error)) {
      return false;
    }
  }
  if (!classic::write_text(dir / folder_name / "index.txt", index)) {
    *error = "cannot write " + (dir / folder_name / "index.txt").string();
    return false;
  }
  r.files++;
  *glowing_out = glowing;
  return true;
}

// Who upscaled: the note's words.
std::string upscaled_by(const RunOptions& o) {
  return o.textures.network
             ? "the trained network on the " +
                   (o.textures.device ? o.textures.device->name() : std::string("cpu"))
             : std::string("the kernel");
}

// The textures of every program's maps: a second one's from the maps only it holds, less the names
// the first's use.
bool program_textures(const Source& src, std::span<const std::string> asked,
                      std::vector<PackTexture>* out, std::string* error) {
  if (!files_textures(*src.files, *src.profile, out, error, asked)) return false;
  if (src.second_files == nullptr) return true;
  const std::vector<std::string> firsts = classic::content::map_names(*src.files, *src.profile);
  std::vector<std::string> maps;
  for (std::string& map : classic::content::map_names(*src.second_files, *src.profile))
    if (std::find(firsts.begin(), firsts.end(), map) == firsts.end() &&
        (asked.empty() || std::find(asked.begin(), asked.end(), map) != asked.end()))
      maps.push_back(std::move(map));
  if (maps.empty()) return true;
  std::set<std::string> seen;
  for (const PackTexture& t : *out) seen.insert(t.name);
  std::vector<PackTexture> more;
  if (!files_textures(*src.second_files, *src.profile, &more, error, maps)) return false;
  for (PackTexture& t : more)
    if (seen.count(t.name) == 0) out->push_back(std::move(t));
  return true;
}

bool run_textures(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
                  StageResult& r, std::string* error) {
  classic::Palette palette;
  std::vector<PackTexture> textures;
  if (src.full_colour() ? !program_textures(src, o.maps, &textures, error)
                        : !pack_textures(src.content(), &palette, &textures, error, *src.profile))
    return false;
  if (o.texture_limit > 0 && textures.size() > o.texture_limit) textures.resize(o.texture_limit);
  uint32_t glowing = 0;
  if (!enhance_set(src, dir, "textures", textures, palette, o, rep, r, &glowing, error))
    return false;
  r.note = std::to_string(textures.size()) + " textures at " + std::to_string(o.textures.scale) +
           "x by " + upscaled_by(o) + ", " + std::to_string(glowing) + " with glow";
  return true;
}

// One map's light rebaked into `dir`/lightmaps, its counts kept for a resumed run.
bool rebake_one(const std::string& name, std::span<const uint8_t> bytes, std::string_view path,
                std::span<const uint8_t> palette, const fs::path& dir, const RunOptions& o,
                Reports& rep, StageResult& r, uint64_t& luxels, uint64_t& bytes_out,
                std::string* error, const brush::MaterialBook* book = nullptr,
                const classic::content::SearchPath* src_files = nullptr) {
  brush::Map map;
  if (!brush::read_bsp(bytes, &map, error)) {
    *error = std::string(path) + ": " + *error;
    return false;
  }
  const std::vector<std::array<float, 3>> albedo = texture_means(map, dir, palette);
  // A 46-family map is lit by its compile's rules, its materials saying which faces light.
  std::optional<brush::Map46Lights> lit;
  if (book != nullptr && map.family == brush::Family::v46)
    lit = lights_46(map, *book, picture_means(dir, src_files));
  brush::Rebaked baked;
  size_t size = 0;
  if (!light_map(map, name, dir / "lightmaps", albedo, error, o.lightmaps, &baked, &size,
                 lit ? &*lit : nullptr))
    return false;
  // And again from the sources the player sees (r_light_sources 2), beside it.
  if (sourced_light(map)) {
    const std::vector<brush::TextureGlow> glows =
        brush::palette_glows(map, palette, o.textures.fullbright_first);
    brush::Rebaked sourced;
    size_t more = 0;
    if (!light_map(map, name, dir / "lightmaps", albedo, error, o.lightmaps, &sourced, &more,
                   nullptr, &glows))
      return false;
    luxels += sourced.stats.luxels;
    size += more;
  }
  luxels += baked.stats.luxels;
  bytes_out += size;
  r.files++;
  rep.keep(name,
           std::to_string(uint64_t(baked.stats.luxels)) + " " + std::to_string(uint64_t(size)));
  return rep.item(name, error);
}

// A resumed map's counts, read back from the journal; true when `name` was already done.
bool resumed_map(const std::string& name, Reports& rep, StageResult& r, uint64_t& luxels,
                 uint64_t& bytes, bool* failed, std::string* error) {
  const std::string* kept = rep.resumed(name);
  if (kept == nullptr) return false;
  unsigned long long l = 0, b = 0;
  if (std::sscanf(kept->c_str(), "%llu %llu", &l, &b) == 2) {
    luxels += l;
    bytes += b;
  }
  r.files++;
  *failed = !rep.item(name, error);
  return true;
}

bool run_lightmaps(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
                   StageResult& r, std::string* error) {
  uint64_t luxels = 0, bytes = 0;
  if (src.full_colour()) {
    // A full-colour game: its maps through its search path; the means from the enhanced albedo.
    const classic::content::Profile& profile = *src.profile;
    std::vector<Held> names = held_by(
        src,
        [&](const classic::content::SearchPath& files) {
          return classic::content::map_names(files, profile);
        },
        classic::content::folded);
    std::erase_if(names, [&](const Held& h) {
      return !o.maps.empty() && std::find(o.maps.begin(), o.maps.end(), h.name) == o.maps.end();
    });
    rep.started(names.size());
    // Its materials, read once for each program and rules its maps ask: which faces light, and the
    // sky's sun.
    std::map<std::pair<const classic::content::SearchPath*, brush::MaterialRules>,
             classic::content::MaterialSet>
        materials;
    const auto book_of = [&](const Held& map) -> const brush::MaterialBook& {
      brush::MaterialOptions reads;
      reads.rules = classic::content::material_rules_of_map(profile, map.name);
      const std::pair key{map.files, reads.rules};
      const auto at = materials.find(key);
      if (at != materials.end()) return at->second.book;
      return materials.emplace(key, classic::content::open_materials(*map.files, reads))
          .first->second.book;
    };
    for (const Held& map : names) {
      const std::string& name = map.name;
      bool failed = false;
      if (resumed_map(name, rep, r, luxels, bytes, &failed, error)) {
        if (failed) return false;
        continue;
      }
      const std::string path = classic::content::asset_path(profile.maps, name);
      std::vector<uint8_t> store;
      const std::span<const uint8_t> file = classic::content::find_file(*map.files, path, store);
      if (file.empty()) {
        *error = "map '" + name + "' is listed but does not read; check the packs are whole";
        return false;
      }
      if (!rebake_one(name, file, path, {}, dir, o, rep, r, luxels, bytes, error, &book_of(map),
                      map.files))
        return false;
    }
    r.note = std::to_string(r.files) + " maps rebaked, " + std::to_string(luxels / 1000) +
             " thousand luxels, " + std::to_string(bytes / (uint64_t{1024} * 1024)) + " MB";
    return true;
  }
  vfs::Pak pak;
  if (!vfs::read_pak(src.content(), &pak, error)) return false;
  const classic::content::Profile& profile = *src.profile;
  // --maps: only those, as for a full-colour game.
  std::vector<const vfs::PakEntry*> maps;
  for (const vfs::PakEntry* e : classic::content::assets_of(pak, profile.maps)) {
    const std::string name(classic::content::asset_name(profile.maps, e->path));
    if (o.maps.empty() || std::find(o.maps.begin(), o.maps.end(), name) != o.maps.end())
      maps.push_back(e);
  }
  // The game's palette, in whichever form its row keeps it (Quake II's at a PCX picture's end);
  // none read: the textures' means fall back to grey.
  classic::Palette pal;
  std::string no_palette;
  std::span<const uint8_t> palette;
  if (classic::read_palette(profile, pak, src.content(), &pal, &no_palette)) palette = pal.rgb;
  rep.started(maps.size());
  for (const vfs::PakEntry* e : maps) {
    const std::string name(classic::content::asset_name(profile.maps, e->path));
    bool failed = false;
    if (resumed_map(name, rep, r, luxels, bytes, &failed, error)) {
      if (failed) return false;
      continue;
    }
    if (!rebake_one(name, vfs::pak_file(src.content(), *e), e->path, palette, dir, o, rep, r,
                    luxels, bytes, error))
      return false;
  }
  r.note = std::to_string(r.files) + " maps rebaked, " + std::to_string(luxels / 1000) +
           " thousand luxels, " + std::to_string(bytes / (uint64_t{1024} * 1024)) + " MB";
  return true;
}

// Every file under `dir` ("sound/") whose name ends `ext`, any depth, through a search path: by
// path in lower case, folders in name order.
void tree_files(const classic::content::SearchPath& files, const std::string& dir,
                std::string_view ext, std::vector<std::string>* out) {
  for (const std::string& f : classic::content::files_in(files, dir, ext)) out->push_back(f);
  for (const std::string& sub : classic::content::folders_in(files, dir))
    tree_files(files, dir + sub + "/", ext, out);
}

bool run_sounds(const Source& src, const fs::path& dir, const RunOptions& o, Reports& reports,
                StageResult& r, std::string* error) {
  const size_t past = src.profile->sounds.dir.size();  // a sound's path below the sounds' folder
  // The sounds' paths and a reader of each: the pack's entries, or a full-colour game's files
  // through its search path.
  vfs::Pak pak;
  std::vector<Held> paths;
  if (src.full_colour()) {
    paths = held_by(
        src,
        [&](const classic::content::SearchPath& files) {
          std::vector<std::string> found;
          tree_files(files, std::string(src.profile->sounds.dir), src.profile->sounds.ext, &found);
          return found;
        },
        classic::content::folded);
  } else {
    if (!vfs::read_pak(src.content(), &pak, error)) return false;
    for (const vfs::PakEntry* e : classic::content::assets_of(pak, src.profile->sounds))
      paths.push_back({e->path});
  }
  std::vector<uint8_t> store;
  const auto bytes_of = [&](const Held& path) -> std::span<const uint8_t> {
    if (path.files != nullptr) return classic::content::find_file(*path.files, path.name, store);
    const vfs::PakEntry* e = vfs::pak_find(pak, path.name);
    return e != nullptr ? vfs::pak_file(src.content(), *e) : std::span<const uint8_t>{};
  };
  reports.started(paths.size());
  std::string index = "# path seconds loop-start source-hz noise-db removed-db added-db\n";
  uint32_t unread = 0;
  for (const Held& path : paths) {
    const std::string rel = path.name.substr(past);
    if (const std::string* kept = reports.resumed(rel)) {
      index += *kept + "\n";
      r.files++;
      if (!reports.item(rel, error)) return false;
      continue;
    }
    Pcm in;
    std::string why;
    if (!read_wav(bytes_of(path), &in, &why)) {
      // A palette game's pack holds only sounds its engine plays: one that does not read is
      // damage. A full-colour game's folders also hold files its engine never loads.
      if (!src.full_colour()) {
        *error = path.name;
        *error += ": ";
        *error += why;
        return false;
      }
      unread++;
      if (!reports.item(rel, error)) return false;
      continue;
    }
    SoundReport rep;
    const Pcm out = enhance_sound(in, o.sounds, &rep);
    if (!classic::write_whole(dir / "sounds" / rel, write_wav(out))) {
      *error = "cannot write " + (dir / "sounds" / rel).string();
      return false;
    }
    r.files++;
    const double seconds = out.rate > 0 ? double(out.samples.size()) / out.rate : 0.0;
    const std::string line = rel + " " + num(seconds) + " " + std::to_string(out.loop_start) + " " +
                             num(rep.source_hz) + " " + num(rep.noise_db) + " " +
                             num(rep.removed_db) + " " + num(rep.added_db);
    index += line + "\n";
    reports.keep(rel, line);
    if (!reports.item(rel, error)) return false;
  }
  if (!classic::write_text(dir / "sounds" / "index.txt", index)) {
    *error = "cannot write " + (dir / "sounds" / "index.txt").string();
    return false;
  }
  r.files++;
  r.note =
      std::to_string(paths.size() - unread) + " sounds at " + std::to_string(o.sounds.rate) + " Hz";
  if (unread > 0) r.note += "; " + std::to_string(unread) + " that do not read left as they are";
  return true;
}

// A full-colour game's pictures under `folder` (TGA and JPEG, every folder below it): each file's
// path, the first of a name's two kept (a surface names a picture `.tga` whichever of the two the
// pack keeps), sorted by path. `stem_of` is the name a game asks for: the path without its ending.
std::vector<std::string> full_colour_pictures(const classic::content::SearchPath& files,
                                              const std::string& folder) {
  std::vector<std::string> paths;
  tree_files(files, folder, ".tga", &paths);
  tree_files(files, folder, ".jpg", &paths);
  std::set<std::string> seen;
  std::vector<std::string> out;
  for (const std::string& path : paths)
    if (seen.insert(classic::content::folded(path.substr(0, path.rfind('.')))).second)
      out.push_back(path);
  std::sort(out.begin(), out.end());
  return out;
}

std::string stem_of(const std::string& path) { return path.substr(0, path.rfind('.')); }

// The same over every program, a picture's name once.
std::vector<Held> program_pictures(const Source& src, std::string_view folder) {
  return held_by(
      src,
      [&](const classic::content::SearchPath& files) {
        return full_colour_pictures(files, std::string(folder));
      },
      [](const std::string& path) { return classic::content::folded(stem_of(path)); });
}

// A full-colour game's model skins: every picture under the models' folder enhanced the textures'
// way into skins/<its safe name>/ (skins/index.txt names them), read by the game that draws the
// model by the picture's path.
bool run_skins(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
               StageResult& r, std::string* error) {
  std::vector<PackTexture> skins;
  uint32_t unread = 0;
  for (const Held& path : program_pictures(src, src.profile->models.dir)) {
    const std::string name = stem_of(path.name);
    std::optional<assets::Image> picture = classic::content::open_picture(*path.files, path.name);
    if (!picture || picture->width <= 0 || picture->height <= 0) {
      unread++;
      continue;
    }
    PackTexture t;
    t.name = name;
    t.map = "-";
    t.width = picture->width;
    t.height = picture->height;
    t.marks = marks_by_name(name);
    t.rgba = std::move(*picture);
    skins.push_back(std::move(t));
  }
  RunOptions at_skin_scale = o;  // the models' skin scale, as a paletted game's skins
  at_skin_scale.textures.scale = o.models.skin_scale;
  uint32_t glowing = 0;
  if (!enhance_set(src, dir, "skins", skins, classic::Palette{}, at_skin_scale, rep, r, &glowing,
                   error))
    return false;
  r.note = std::to_string(skins.size()) + " model skins at " + std::to_string(o.models.skin_scale) +
           "x by " + upscaled_by(o) + ", " + std::to_string(glowing) + " with glow";
  if (unread > 0) r.note += "; " + std::to_string(unread) + " that do not read left as they are";
  return true;
}

bool run_models(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
                StageResult& r, std::string* error) {
  if (src.full_colour()) return run_skins(src, dir, o, rep, r, error);
  vfs::Pak pak;
  if (!vfs::read_pak(src.content(), &pak, error)) return false;
  classic::Palette palette;
  if (!classic::read_palette(*src.profile, pak, src.content(), &palette, error)) return false;
  ModelStats stats;
  ModelOptions models = o.models;
  models.each = [&](const std::string& name, uint32_t done, uint32_t total) {
    if (done == 0) {
      rep.started(total);
      return true;
    }
    return rep.item(name, error);
  };
  if (!enhance_models(src.content(), palette, dir, models, o.textures, &stats, error, *src.profile))
    return false;
  r.files = stats.files;
  r.note = std::to_string(stats.models) + " models as glTF, skins at " +
           std::to_string(o.models.skin_scale) + "x, " + std::to_string(stats.sprites) +
           " sprites; " + std::to_string(stats.replaced) + " drawn by the engine's own effects";
  return true;
}

// A full-colour game's 2D pictures (the profile's pictures folder, every folder below it): each
// upscaled with its alpha as drawn into pictures/enhanced/<path without the ending>.png, the name
// `cached_picture` is asked by; the source is left in the packs, unlike a paletted game's.
bool run_full_colour_pictures(const Source& src, const fs::path& dir, const RunOptions& o,
                              Reports& rep, StageResult& r, std::string* error) {
  std::vector<Held> paths = program_pictures(src, src.profile->pictures.dir);
  for (const std::string_view more : src.profile->more_pictures)
    for (Held& path : program_pictures(src, more)) paths.push_back(std::move(path));
  rep.started(paths.size());
  std::string index = "# name width height\n";
  uint32_t unread = 0;
  for (const Held& path : paths) {
    const std::string name = stem_of(path.name);
    if (const std::string* kept = rep.resumed(name)) {
      index += *kept + "\n";
      r.files++;
      if (!rep.item(name, error)) return false;
      continue;
    }
    std::optional<assets::Image> picture = classic::content::open_picture(*path.files, path.name);
    if (!picture || picture->width <= 0 || picture->height <= 0) {
      unread++;
      if (!rep.item(name, error)) return false;
      continue;
    }
    // A glyph sheet ("gfx/2d/bigchars") is 16 x 16 cells, each enhanced on its own.
    const std::string_view stem = std::string_view(name).substr(name.rfind('/') + 1);
    const bool sheet = stem.size() >= 5 && stem.substr(stem.size() - 5) == "chars";
    const assets::Image after = enhance_picture(*picture, name, sheet, o.textures);
    const fs::path big = dir / "pictures" / "enhanced" / (name + ".png");
    if (!save_png(big, after)) {
      *error = "cannot write " + big.string();
      return false;
    }
    r.files++;
    const std::string line =
        name + " " + std::to_string(picture->width) + " " + std::to_string(picture->height);
    index += line + "\n";
    rep.keep(name, line);
    if (!rep.item(name, error, &*picture, &after)) return false;
  }
  if (!classic::write_text(dir / "pictures" / "index.txt", index)) {
    *error = "cannot write " + (dir / "pictures" / "index.txt").string();
    return false;
  }
  r.files++;
  r.note = std::to_string(paths.size() - unread) + " pictures at " +
           std::to_string(std::clamp(o.textures.scale, 1, 8)) + "x by " + upscaled_by(o);
  if (unread > 0) r.note += "; " + std::to_string(unread) + " that do not read left as they are";
  return true;
}

bool run_pictures(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
                  StageResult& r, std::string* error) {
  if (src.full_colour()) return run_full_colour_pictures(src, dir, o, rep, r, error);
  classic::Palette palette;
  std::vector<PackPicture> pictures;
  if (!pack_pictures(src.pack, &palette, &pictures, error, *src.profile)) return false;
  rep.started(pictures.size());
  std::string index = "# name width height transparent-index from\n";
  const int scale = std::clamp(o.textures.scale, 1, 8);
  for (const PackPicture& p : pictures) {
    if (const std::string* kept = rep.resumed(p.name)) {
      index += *kept + "\n";
      r.files += 2;
      if (!rep.item(p.name, error)) return false;
      continue;
    }
    const fs::path at = dir / "pictures" / (p.name + ".png");
    const fs::path big = dir / "pictures" / "enhanced" / (p.name + ".png");
    const assets::Image before = picture_rgba(p.picture, palette, p.transparent);
    const assets::Image after = enhance_picture(p, palette, o.textures);
    if (!save_png(at, before)) {
      *error = "cannot write " + at.string();
      return false;
    }
    if (!save_png(big, after)) {
      *error = "cannot write " + big.string();
      return false;
    }
    r.files += 2;
    const std::string line = p.name + " " + std::to_string(p.picture.width) + " " +
                             std::to_string(p.picture.height) + " " +
                             std::to_string(p.transparent) + " " + p.from;
    index += line + "\n";
    rep.keep(p.name, line);
    if (!rep.item(p.name, error, &before, &after)) return false;
  }
  if (!classic::write_text(dir / "pictures" / "index.txt", index)) {
    *error = "cannot write " + (dir / "pictures" / "index.txt").string();
    return false;
  }
  r.files++;
  r.note = std::to_string(pictures.size()) + " pictures, as the pack has them and at " +
           std::to_string(scale) + "x" + (o.textures.network != nullptr ? " by the network" : "");
  return true;
}

}  // namespace

const char* stage_name(Stage s) {
  switch (s) {
    case Stage::pack:
      return "pack";
    case Stage::textures:
      return "textures";
    case Stage::lightmaps:
      return "lightmaps";
    case Stage::sounds:
      return "sounds";
    case Stage::models:
      return "models";
    case Stage::pictures:
      return "pictures";
  }
  return "?";
}

bool stage_named(const std::string& name, Stage* out) {
  for (const Stage s : kStages) {
    if (name == stage_name(s)) {
      *out = s;
      return true;
    }
  }
  return false;
}

bool pack_textures(std::span<const uint8_t> pack_bytes, classic::Palette* palette,
                   std::vector<PackTexture>* out, std::string* error,
                   const classic::content::Profile& profile) {
  out->clear();
  vfs::Pak pak;
  if (!vfs::read_pak(pack_bytes, &pak, error)) return false;
  if (!classic::read_palette(profile, pak, pack_bytes, palette, error)) return false;
  std::set<std::string> seen;
  for (const vfs::PakEntry* e : classic::content::assets_of(pak, profile.maps)) {
    brush::Map map;
    if (!brush::read_bsp(vfs::pak_file(pack_bytes, *e), &map, error)) {
      *error = e->path + ": " + *error;
      return false;
    }
    // A texture some face is drawn with: a family that keeps its pictures outside lists every
    // brush side's texture, the clip and trigger brushes' among them, and draws none of those.
    std::vector<bool> drawn(map.textures.size(), false);
    for (const brush::Surface& s : map.surfaces) {
      if (s.texture < drawn.size()) drawn[s.texture] = true;
    }
    const std::string map_name(classic::content::asset_name(profile.maps, e->path));
    for (const brush::Texture& t : map.textures) {
      if (never_drawn(t.name) || seen.count(t.name) != 0) continue;
      const TextureMarks marks{.sky = t.sky, .liquid = t.liquid != brush::Liquid::none};
      if (!t.indexed.empty()) {
        seen.insert(t.name);
        out->push_back({t.name, map_name, int(t.width), int(t.height), t.indexed, marks, {}, {}});
        continue;
      }
      // Its own wall texture file (Quake II's). A sky face shows the sky box, never this.
      if (t.sky || !drawn[size_t(&t - map.textures.data())]) continue;
      const vfs::PakEntry* file = vfs::pak_find(pak, brush::wal_path(t.name));
      if (file == nullptr) file = vfs::pak_find(pak, brush::wal_path(lower_ascii(t.name)));
      brush::MapPicture pic;
      std::string why;
      if (file == nullptr ||
          !brush::read_wal(vfs::pak_file(pack_bytes, *file), file->path, &pic, &why)) {
        continue;  // drawn as the game draws a texture it cannot find
      }
      seen.insert(t.name);
      const size_t texels = size_t(pic.width) * size_t(pic.height);
      out->push_back({t.name,
                      map_name,
                      int(pic.width),
                      int(pic.height),
                      std::vector<uint8_t>(pic.level[0], pic.level[0] + texels),
                      marks,
                      {},
                      {}});
    }
  }
  return true;
}

bool files_textures(const classic::content::SearchPath& files,
                    const classic::content::Profile& profile, std::vector<PackTexture>* out,
                    std::string* error, std::span<const std::string> maps) {
  out->clear();
  std::set<std::string> seen;
  for (const std::string& map : classic::content::map_names(files, profile)) {
    if (!maps.empty() && std::find(maps.begin(), maps.end(), map) == maps.end()) continue;
    std::vector<uint8_t> map_store;
    const std::span<const uint8_t> file = classic::content::find_file(
        files, classic::content::asset_path(profile.maps, map), map_store);
    if (file.empty()) {
      *error = "map '" + map + "' is listed but does not read; check the packs are whole";
      return false;
    }
    std::vector<uint8_t> store;
    brush::MaterialOptions reads;
    reads.rules = classic::content::material_rules_of_map(profile, map);
    for (brush::MapPicture& pic :
         classic::content::map_textures(files, map, file, store, false, reads)) {
      if (pic.hidden || pic.rgba.empty() || never_drawn(pic.name) || seen.count(pic.name) != 0)
        continue;
      seen.insert(pic.name);
      PackTexture t;
      t.name = pic.name;
      t.map = map;
      t.width = int(pic.rgba_width);
      t.height = int(pic.rgba_height);
      t.marks = marks_by_name(pic.name);
      t.rgba = {t.width, t.height, std::move(pic.rgba)};
      t.glow = std::move(pic.glow);
      out->push_back(std::move(t));
    }
  }
  return true;
}

bool run_pipeline(const Source& source, const fs::path& root_in, const RunOptions& asked_for,
                  RunReport* report, std::string* error) {
  report->stages.clear();
  if (source.pack_sha256.empty()) {
    *error = "the source is not an opened pack; open it with open_source first";
    return false;
  }
  // The game's fullbright range, from its profile (Quake's last 32 colours; none in Quake II).
  RunOptions opts = asked_for;
  if (source.profile != nullptr) opts.textures.fullbright_first = source.profile->fullbright_first;
  const fs::path root = root_in.empty() ? classic::default_cache_root() : root_in;
  if (root.empty()) {
    *error = "no cache folder: set GE_CLASSIC_CACHE to a folder on this machine";
    return false;
  }
  report->dir =
      classic::pack_dir(root, source.set_sha256.empty() ? source.pack_sha256 : source.set_sha256);
  // A set whose sounds are remade already (known_sets.hpp): its sounds are left as the packs hold
  // them; every other stage runs as for any pack.
  const KnownSet* remade =
      source.set != nullptr && source.set->remade_sounds ? source.set : nullptr;
  for (const Stage s : kStages) {
    StageResult r;
    r.stage = s;
    const bool asked =
        opts.only.empty() || std::find(opts.only.begin(), opts.only.end(), s) != opts.only.end();
    const bool left = remade != nullptr && s == Stage::sounds;
    const std::string key = left ? fnv_hex(std::string(stage_name(s)) + " left as " + remade->id)
                            : source.second_files != nullptr
                                // a cache made before both programs' packs were read is made again
                                ? fnv_hex(stage_key(s, opts) + " second program")
                                : stage_key(s, opts);
    auto skip = [&](const char* why) {
      r.note = why;
      report->stages.push_back(r);
      if (opts.progress) opts.progress({Progress::Kind::skipped, s, 0, 0, why, nullptr, nullptr});
    };
    if (!asked) {
      skip("not asked for");
      continue;
    }
    if (!opts.force && classic::recorded_key(report->dir, stage_name(s)) == key) {
      std::error_code gone;  // a journal left by a cut-off forced rerun of a current stage
      fs::remove(report->dir / (std::string(stage_name(s)) + ".partial"), gone);
      skip("up to date");
      continue;
    }
    // The pack and the models stages have no journal: the pack is one item, and the models stage
    // writes its files inside enhance_models.
    Journal journal;
    const bool journaled = s != Stage::pack && s != Stage::models && !left;
    if (journaled) journal.open(report->dir, stage_name(s), key, opts.force);
    Reports rep{opts, s, journaled ? &journal : nullptr};
    const auto t0 = std::chrono::steady_clock::now();
    bool ok = false;
    switch (s) {
      case Stage::pack:
        ok = run_pack(source, report->dir, rep, r, error);
        break;
      case Stage::textures:
        ok = run_textures(source, report->dir, opts, rep, r, error);
        break;
      case Stage::lightmaps:
        ok = run_lightmaps(source, report->dir, opts, rep, r, error);
        break;
      case Stage::sounds:
        ok = left ? leave_as_held(*remade, rep, r)
                  : run_sounds(source, report->dir, opts, rep, r, error);
        break;
      case Stage::models:
        ok = run_models(source, report->dir, opts, rep, r, error);
        break;
      case Stage::pictures:
        ok = run_pictures(source, report->dir, opts, rep, r, error);
        break;
    }
    r.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    r.ran = true;
    report->stages.push_back(r);
    if (!ok) {
      if (opts.progress)
        opts.progress({Progress::Kind::failed, s, rep.done, rep.total, *error, nullptr, nullptr});
      *error = std::string(stage_name(s)) + " stage: " + *error;
      return false;
    }
    if (!classic::write_record(report->dir, stage_name(s), key)) {
      *error =
          "cannot record the " + std::string(stage_name(s)) + " stage in " + report->dir.string();
      return false;
    }
    if (journaled) journal.finish();
    if (rep.skipped > 0) {
      report->stages.back().note +=
          "; " + std::to_string(rep.skipped) + " kept from a run cut off before";
    }
    if (opts.progress)
      opts.progress({Progress::Kind::finished, s, rep.done, rep.total, r.note, nullptr, nullptr});
  }
  return true;
}

}  // namespace ge::classicenhance
