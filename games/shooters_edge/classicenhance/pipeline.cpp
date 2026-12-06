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
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>

#include "brush/read.hpp"
#include "brush/wal.hpp"
#include "lab/png.hpp"
#include "shooters_edge/classic/content/files.hpp"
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

std::string stage_key(Stage s, const RunOptions& o) {
  std::string text = stage_name(s);
  if (s == Stage::textures) {
    const EnhanceOptions& e = o.textures;
    text += " v" + std::to_string(kTextureStageVersion) + " scale " + std::to_string(e.scale) +
            " sharpen " + num(e.sharpen) + " grain " + num(e.grain) + " relief " + num(e.relief) +
            " limit " + std::to_string(o.texture_limit) + network_key(e);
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
            std::to_string(o.models.skin_scale) + " round " + std::to_string(o.models.round) +
            " sharpen " + num(e.sharpen) + " grain " + num(e.grain) + " relief " + num(e.relief) +
            network_key(e);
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

bool run_textures(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
                  StageResult& r, std::string* error) {
  classic::Palette palette;
  std::vector<PackTexture> textures;
  if (src.full_colour() ? !files_textures(*src.files, *src.profile, &textures, error)
                        : !pack_textures(src.content(), &palette, &textures, error, *src.profile))
    return false;
  if (o.texture_limit > 0 && textures.size() > o.texture_limit) textures.resize(o.texture_limit);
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
    const fs::path at = dir / "textures" / folder;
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
  if (!classic::write_text(dir / "textures" / "index.txt", index)) {
    *error = "cannot write " + (dir / "textures" / "index.txt").string();
    return false;
  }
  r.files++;
  r.note =
      std::to_string(textures.size()) + " textures at " + std::to_string(o.textures.scale) +
      "x by " +
      (o.textures.network ? "the trained network on the " +
                                (o.textures.device ? o.textures.device->name() : std::string("cpu"))
                          : std::string("the kernel")) +
      ", " + std::to_string(glowing) + " with glow";
  return true;
}

bool run_lightmaps(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
                   StageResult& r, std::string* error) {
  vfs::Pak pak;
  if (!vfs::read_pak(src.content(), &pak, error)) return false;
  const classic::content::Profile& profile = *src.profile;
  const std::vector<const vfs::PakEntry*> maps = classic::content::assets_of(pak, profile.maps);
  // The game's palette, in whichever form its row keeps it (Quake II's at a PCX picture's end);
  // none read: the textures' means fall back to grey.
  classic::Palette pal;
  std::string no_palette;
  std::span<const uint8_t> palette;
  if (classic::read_palette(profile, pak, src.content(), &pal, &no_palette)) palette = pal.rgb;
  rep.started(maps.size());
  uint64_t luxels = 0, bytes = 0;
  for (const vfs::PakEntry* e : maps) {
    const std::string name(classic::content::asset_name(profile.maps, e->path));
    if (const std::string* kept = rep.resumed(name)) {
      unsigned long long l = 0, b = 0;
      if (std::sscanf(kept->c_str(), "%llu %llu", &l, &b) == 2) {
        luxels += l;
        bytes += b;
      }
      r.files++;
      if (!rep.item(name, error)) return false;
      continue;
    }
    brush::Map map;
    if (!brush::read_bsp(vfs::pak_file(src.content(), *e), &map, error)) {
      *error = e->path + ": " + *error;
      return false;
    }
    const std::vector<std::array<float, 3>> albedo = texture_means(map, dir, palette);
    brush::Rebaked baked;
    size_t size = 0;
    if (!light_map(map, name, dir / "lightmaps", albedo, error, o.lightmaps, &baked, &size)) {
      return false;
    }
    luxels += baked.stats.luxels;
    bytes += size;
    r.files++;
    rep.keep(name,
             std::to_string(uint64_t(baked.stats.luxels)) + " " + std::to_string(uint64_t(size)));
    if (!rep.item(name, error)) return false;
  }
  r.note = std::to_string(r.files) + " maps rebaked, " + std::to_string(luxels / 1000) +
           " thousand luxels, " + std::to_string(bytes / (uint64_t{1024} * 1024)) + " MB";
  return true;
}

bool run_sounds(const Source& src, const fs::path& dir, const RunOptions& o, Reports& reports,
                StageResult& r, std::string* error) {
  vfs::Pak pak;
  if (!vfs::read_pak(src.content(), &pak, error)) return false;
  const size_t past = src.profile->sounds.dir.size();  // a sound's path below the sounds' folder
  const std::vector<const vfs::PakEntry*> sounds =
      classic::content::assets_of(pak, src.profile->sounds);
  reports.started(sounds.size());
  std::string index = "# path seconds loop-start source-hz noise-db removed-db added-db\n";
  for (const vfs::PakEntry* e : sounds) {
    if (const std::string* kept = reports.resumed(e->path.substr(past))) {
      index += *kept + "\n";
      r.files++;
      if (!reports.item(e->path.substr(past), error)) return false;
      continue;
    }
    Pcm in;
    if (!read_wav(vfs::pak_file(src.content(), *e), &in, error)) {
      *error = e->path + ": " + *error;
      return false;
    }
    SoundReport rep;
    const Pcm out = enhance_sound(in, o.sounds, &rep);
    const std::string rel = e->path.substr(past);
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
  r.note = std::to_string(sounds.size()) + " sounds at " + std::to_string(o.sounds.rate) + " Hz";
  return true;
}

bool run_models(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
                StageResult& r, std::string* error) {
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

bool run_pictures(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
                  StageResult& r, std::string* error) {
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
                    std::string* error) {
  out->clear();
  std::set<std::string> seen;
  for (const std::string& map : classic::content::map_names(files, profile)) {
    std::vector<uint8_t> map_store;
    const std::span<const uint8_t> file = classic::content::find_file(
        files, classic::content::asset_path(profile.maps, map), map_store);
    if (file.empty()) {
      *error = "map '" + map + "' is listed but does not read; check the packs are whole";
      return false;
    }
    std::vector<uint8_t> store;
    for (brush::MapPicture& pic : classic::content::map_textures(files, map, file, store)) {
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
    const std::string key =
        left ? fnv_hex(std::string(stage_name(s)) + " left as " + remade->id) : stage_key(s, opts);
    auto skip = [&](const char* why) {
      r.note = why;
      report->stages.push_back(r);
      if (opts.progress) opts.progress({Progress::Kind::skipped, s, 0, 0, why, nullptr, nullptr});
    };
    if (!asked) {
      skip("not asked for");
      continue;
    }
    if (source.full_colour() && s != Stage::pack && s != Stage::textures) {
      skip("not yet for a full-colour game: its textures are enhanced, this stage is not");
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
