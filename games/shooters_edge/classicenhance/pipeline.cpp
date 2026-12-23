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
#include "shooters_edge/classicenhance/redrawn.hpp"
#include "shooters_edge/classicenhance/stage_run.hpp"
#include "shooters_edge/classicenhance/texture_set.hpp"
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

// A name the programs hold and the program it is read from. `second`: the second program's own of
// a name the first holds another by.
struct Held {
  std::string name;
  const classic::content::SearchPath* files = nullptr;
  bool second = false;
};

// Whether the file at `a` in the one search path is, byte for byte, the file at `b` in the other.
bool same_file(const Held& a, const Held& b) {
  std::vector<uint8_t> a_store, b_store;
  const std::span<const uint8_t> x = classic::content::find_file(*a.files, a.name, a_store);
  const std::span<const uint8_t> y = classic::content::find_file(*b.files, b.name, b_store);
  return std::ranges::equal(x, y);
}

// What `list` (a search path's names) gives over every program, a name once as `same` folds it;
// with `differing`, whose names are files' paths, a second time where the second program's file is
// another.
template <typename List, typename Same>
std::vector<Held> held_by(const Source& src, const List& list, const Same& same, bool differing) {
  std::vector<Held> out;
  std::map<std::string, size_t> seen;
  for (const classic::content::SearchPath* files : programs_of(src)) {
    for (std::string& name : list(*files)) {
      Held held{std::move(name), files};
      const auto [at, added] = seen.try_emplace(same(held.name), out.size());
      if (!added &&
          (!differing || out[at->second].files == files || same_file(out[at->second], held)))
        continue;
      held.second = !added;
      out.push_back(std::move(held));
    }
  }
  return out;
}

// Where what `held` names is written under `dir`, and the item its stage reports it by.
fs::path dir_of(const fs::path& dir, const Held& held) {
  return classic::program_dir(dir, held.second);
}
std::string item_of(const std::string& name, const Held& held) {
  return held.second ? name + " (second program)" : name;
}

std::string stage_key(Stage s, const RunOptions& o) {
  std::string text = stage_name(s);
  if (s == Stage::textures) {
    const EnhanceOptions& e = o.textures;
    text += " v" + std::to_string(kTextureStageVersion) + " scale " + std::to_string(e.scale) +
            " sharpen " + num(e.sharpen) + " grain " + num(e.grain) + " relief " + num(e.relief) +
            " limit " + std::to_string(o.texture_limit) + network_key(e);
    if (o.tga_from_bottom) text += " tga from the bottom";
    if (o.light_played) text += " light played";
    for (const std::string& m : o.maps) text += " map " + m;
  } else if (s == Stage::redrawn) {
    const EnhanceOptions& e = o.textures;
    text += " v" + std::to_string(kRedrawnStageVersion) + " by " +
            std::string(classic::upscaler_row(o.upscaler).word) + " scale " +
            std::to_string(e.scale) + " relief " + num(e.relief) + " fullbright " +
            std::to_string(e.fullbright_first) + " limit " + std::to_string(o.texture_limit);
    if (o.light_played) text += " light played";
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

// Who upscaled: the note's words.
std::string upscaled_by(const RunOptions& o) {
  return o.textures.network
             ? "the trained network on the " +
                   (o.textures.device ? o.textures.device->name() : std::string("cpu"))
             : std::string("the kernel");
}

// The textures of every program's maps: a second one's from the maps only it holds, less those the
// first's draw the same; one the first draws otherwise by that name is the second's own.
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
  std::map<std::string, size_t> seen;
  for (size_t i = 0; i < out->size(); ++i) seen.emplace((*out)[i].name, i);
  std::vector<PackTexture> more;
  if (!files_textures(*src.second_files, *src.profile, &more, error, maps)) return false;
  for (PackTexture& t : more) {
    if (const auto at = seen.find(t.name); at != seen.end()) {
      const PackTexture& first = (*out)[at->second];
      if (first.width == t.width && first.height == t.height && first.glow == t.glow &&
          first.rgba.rgba == t.rgba.rgba)
        continue;
      t.second = true;
    }
    out->push_back(std::move(t));
  }
  return true;
}

// The game's textures as the run asks for them: every one its maps draw, or the first few.
bool textures_asked(const Source& src, const RunOptions& o, classic::Palette* palette,
                    std::vector<PackTexture>* textures, std::string* error) {
  if (src.full_colour() ? !program_textures(src, o.maps, textures, error)
                        : !pack_textures(src.content(), palette, textures, error, *src.profile))
    return false;
  if (o.texture_limit > 0 && textures->size() > o.texture_limit) textures->resize(o.texture_limit);
  return true;
}

// The textures stage's maker: each enhanced by its material in this game.
auto enhancer(const Source& src, const classic::Palette& palette, const EnhanceOptions& how) {
  return [&](const PackTexture& t) {
    const Material material = material_of(t.name, t.marks, src.profile->words);
    return t.indexed.empty()
               ? enhance_texture(t.name, material, t.rgba, t.glow, how)
               : enhance_texture(t.name, material, t.indexed, t.width, t.height, palette, how);
  };
}

bool run_textures(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
                  StageResult& r, std::string* error) {
  classic::Palette palette;
  std::vector<PackTexture> textures;
  if (!textures_asked(src, o, &palette, &textures, error)) return false;
  uint32_t glowing = 0;
  if (!enhance_set({dir, std::string(classic::kTexturesFolder), textures, &palette,
                    enhancer(src, palette, o.textures)},
                   o, rep, r, &glowing, error))
    return false;
  r.note = std::to_string(textures.size()) + " textures at " + std::to_string(o.textures.scale) +
           "x by " + upscaled_by(o) + ", " + std::to_string(glowing) + " with glow";
  return true;
}

// The walls and floors drawn again by the upscaler that keeps its own folder (redrawn.hpp),
// several at once; what it leaves alone is drawn from the textures stage's.
bool run_redrawn(const Source& src, const fs::path& dir, const RunOptions& o, Reports& rep,
                 StageResult& r, std::string* error) {
  classic::Palette palette;
  std::vector<PackTexture> textures;
  if (!textures_asked(src, o, &palette, &textures, error)) return false;
  const size_t all = textures.size();
  const auto material = [&src](const PackTexture& t) {
    return material_of(t.name, t.marks, src.profile->words);
  };
  // Two names of one folder would be written by two workers at once: the first is kept.
  std::set<std::string> folders;
  std::erase_if(textures, [&](const PackTexture& t) {
    return left_as_enhanced(t, material(t), o.textures.scale) ||
           !folders.insert((t.second ? "second/" : "") + classic::safe_name(t.name)).second;
  });
  const classic::UpscalerRow& by = classic::upscaler_row(o.upscaler);
  uint32_t glowing = 0;
  if (!enhance_set({dir, std::string(by.folder), textures, &palette,
                    [&](const PackTexture& t) {
                      return redraw_texture(t, material(t), palette, by, o.textures);
                    },
                    redraw_workers(textures, o.textures.scale)},
                   o, rep, r, &glowing, error))
    return false;
  r.note = std::to_string(textures.size()) + " textures redrawn at " +
           std::to_string(o.textures.scale) + "x by " + std::string(by.word) + ", " +
           std::to_string(glowing) + " with glow; " + std::to_string(all - textures.size()) +
           " left as the textures stage has them";
  return true;
}

// One map's light rebaked into `dir`/lightmaps, its counts kept for a resumed run.
bool rebake_one(const std::string& name, std::span<const uint8_t> bytes, std::string_view path,
                std::span<const uint8_t> palette, const fs::path& dir, const RunOptions& o,
                Reports& rep, StageResult& r, uint64_t& luxels, uint64_t& bytes_out,
                std::string* error, const brush::MaterialBook* book = nullptr,
                const classic::content::SearchPath* src_files = nullptr, bool second = false) {
  brush::Map map;
  if (!brush::read_bsp(bytes, &map, error)) {
    *error = std::string(path) + ": " + *error;
    return false;
  }
  // Its textures as its own program draws them.
  const fs::path drawn = classic::program_dir(dir, second);
  const std::vector<std::array<float, 3>> albedo = texture_means(map, drawn, palette);
  // A 46-family map is lit by its compile's rules, its materials saying which faces light.
  std::optional<brush::Map46Lights> lit;
  if (book != nullptr && map.family == brush::Family::v46)
    lit = lights_46(map, *book, picture_means(drawn, src_files));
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
        classic::content::folded, false);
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
                      map.files, map.files == src.second_files.get()))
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
        classic::content::folded, true);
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
    const std::string item = item_of(rel, path);
    if (const std::string* kept = reports.resumed(item)) {
      index += *kept + "\n";
      r.files++;
      if (!reports.item(item, error)) return false;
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
      if (!reports.item(item, error)) return false;
      continue;
    }
    SoundReport rep;
    const Pcm out = enhance_sound(in, o.sounds, &rep);
    const fs::path file = dir_of(dir, path) / "sounds" / rel;
    if (!classic::write_whole(file, write_wav(out))) {
      *error = "cannot write " + file.string();
      return false;
    }
    r.files++;
    const double seconds = out.rate > 0 ? double(out.samples.size()) / out.rate : 0.0;
    const std::string line = item + " " + num(seconds) + " " + std::to_string(out.loop_start) +
                             " " + num(rep.source_hz) + " " + num(rep.noise_db) + " " +
                             num(rep.removed_db) + " " + num(rep.added_db);
    index += line + "\n";
    reports.keep(item, line);
    if (!reports.item(item, error)) return false;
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
      [](const std::string& path) { return classic::content::folded(stem_of(path)); }, true);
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
    t.second = path.second;
    skins.push_back(std::move(t));
  }
  RunOptions at_skin_scale = o;  // the models' skin scale, as a paletted game's skins
  at_skin_scale.textures.scale = o.models.skin_scale;
  uint32_t glowing = 0;
  const classic::Palette none;
  if (!enhance_set({dir, "skins", skins, &none, enhancer(src, none, at_skin_scale.textures)},
                   at_skin_scale, rep, r, &glowing, error))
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
    const std::string item = item_of(name, path);
    if (const std::string* kept = rep.resumed(item)) {
      index += *kept + "\n";
      r.files++;
      if (!rep.item(item, error)) return false;
      continue;
    }
    std::optional<assets::Image> picture = classic::content::open_picture(*path.files, path.name);
    if (!picture || picture->width <= 0 || picture->height <= 0) {
      unread++;
      if (!rep.item(item, error)) return false;
      continue;
    }
    // A glyph sheet ("gfx/2d/bigchars") is 16 x 16 cells, each enhanced on its own.
    const std::string_view stem = std::string_view(name).substr(name.rfind('/') + 1);
    const bool sheet = stem.size() >= 5 && stem.substr(stem.size() - 5) == "chars";
    const assets::Image after = enhance_picture(*picture, name, sheet, o.textures);
    const fs::path big = dir_of(dir, path) / "pictures" / "enhanced" / (name + ".png");
    if (!save_png(big, after)) {
      *error = "cannot write " + big.string();
      return false;
    }
    r.files++;
    const std::string line =
        item + " " + std::to_string(picture->width) + " " + std::to_string(picture->height);
    index += line + "\n";
    rep.keep(item, line);
    if (!rep.item(item, error, &*picture, &after)) return false;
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
    case Stage::redrawn:
      return "redrawn";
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
         classic::content::map_textures(files, map, file, store, true, reads)) {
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
  if (source.profile != nullptr) {
    opts.textures.fullbright_first = source.profile->fullbright_first;
    opts.tga_from_bottom = source.profile->tga_from_bottom;
  }
  opts.light_played = source.full_colour();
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
                                // a cache made before both programs' packs were read, or before the
                                // second's own of a shared name was kept, is made again
                                ? fnv_hex(stage_key(s, opts) + " second program v2")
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
    // Each upscaler that draws apart has its own record, journal and folder, by one name.
    const classic::UpscalerRow& by = classic::upscaler_row(opts.upscaler);
    if (s == Stage::redrawn && !classic::draws_apart(by)) {
      skip("not asked for: the walls stay as the textures stage has them");
      continue;
    }
    const std::string kept_as(s == Stage::redrawn ? by.folder : std::string_view(stage_name(s)));
    if (!opts.force && classic::recorded_key(report->dir, kept_as) == key) {
      std::error_code gone;  // a journal left by a cut-off forced rerun of a current stage
      fs::remove(report->dir / (kept_as + ".partial"), gone);
      skip("up to date");
      continue;
    }
    // The pack and the models stages have no journal: the pack is one item, and the models stage
    // writes its files inside enhance_models.
    Journal journal;
    const bool journaled = s != Stage::pack && s != Stage::models && !left;
    if (journaled) journal.open(report->dir, kept_as.c_str(), key, opts.force);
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
      case Stage::redrawn:
        ok = run_redrawn(source, report->dir, opts, rep, r, error);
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
    if (!classic::write_record(report->dir, kept_as, key)) {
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
