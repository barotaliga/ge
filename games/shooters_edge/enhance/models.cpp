// The models stage (models.hpp).
//
// ge:summary Writes the pack's models as glTF with enhanced skins and its sprites as PNGs
// ge:keywords models stage mdl spr glb skin enhance emissive sprite alpha replaced index glow
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_pipeline_test.cpp
#include "shooters_edge/enhance/models.hpp"

#include <algorithm>
#include <cstdlib>
#include <mutex>
#include <numeric>
#include <string>
#include <vector>

#include "assets/pcx.hpp"
#include "bsp/map.hpp"
#include "lab/png.hpp"
#include "morph/glb.hpp"
#include "morph/read.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/layout.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "vfs/pak.hpp"

namespace ge::enhance {

namespace fs = std::filesystem;

namespace {

constexpr uint8_t kClear = 255;  // a sprite's transparent index

std::vector<uint8_t> png_of(const assets::Image& img) {
  return lab::encode_png({img.width, img.height, img.rgba});
}

// A picture the game keeps outside a model or sprite (`skin_paths`, a frame's `picture`), out of
// the pack as palette indices; false when the pack has none or it does not read.
bool outside_picture(const vfs::Pak& pak, std::span<const uint8_t> pack, std::string_view path,
                     assets::IndexedImage* out) {
  const vfs::PakEntry* e = vfs::pak_find(pak, path);
  std::string ignored;
  return e != nullptr && assets::decode_pcx(vfs::pak_file(pack, *e), path, out, &ignored);
}

// Where each skin of `m`, the model at `path`, is kept: a picture of the game's own under its path,
// one in the model by the model's name and its number, a group's by its number in the group too.
std::vector<fs::path> skin_places(const morph::Model& m, const std::string& name,
                                  std::span<const std::string> outside) {
  std::vector<fs::path> out;
  const size_t own = m.skins.size() - outside.size();
  for (size_t i = 0, in_group = 0; i < own; i++) {
    const morph::Skin& s = m.skins[i];
    in_group = i > 0 && m.skins[i - 1].group == s.group ? in_group + 1 : 0;
    const bool lone = s.interval <= 0;
    out.push_back(lone ? classic::skin_file(name, size_t(s.group))
                       : classic::skin_file(name + "_" + std::to_string(s.group), in_group));
  }
  for (const std::string& path : outside) out.push_back(classic::painted_file(path));
  return out;
}

// The list of those, for the readers, when they are not simply numbered.
bool list_skins(const fs::path& dir, const std::string& name, std::span<const fs::path> places) {
  std::string list;
  bool numbered = true;
  for (size_t k = 0; k < places.size(); k++) {
    numbered = numbered && places[k] == classic::skin_file(name, k);
    list += places[k].lexically_relative(classic::kDropIn).generic_string() + "\n";
  }
  std::error_code gone;
  if (!numbered) return classic::write_text(dir / classic::skins_list(name), list);
  fs::remove(dir / classic::skins_list(name), gone);
  return true;
}

// `m` with the skins the game keeps outside it that read; their paths.
std::vector<std::string> take_outside(morph::Model& m, const vfs::Pak& pak,
                                      std::span<const uint8_t> pack) {
  std::vector<std::string> out;
  for (const std::string& path : m.skin_paths) {
    assets::IndexedImage img;
    if (!outside_picture(pak, pack, path, &img)) continue;
    m.skins.push_back({img.width, img.height, std::move(img.indices), 0.0f, int(m.skins.size())});
    out.push_back(path);
  }
  return out;
}

bool write_model(const vfs::PakEntry& e, const vfs::Pak& pak, std::span<const uint8_t> pack,
                 const classic::Palette& palette, const fs::path& dir, const ModelOptions& o,
                 const EnhanceOptions& textures, std::string& index, ModelStats* stats,
                 std::string* error) {
  morph::Model m;
  if (!morph::read_model(vfs::pak_file(pack, e), e.path, &m, error)) return false;
  const std::vector<std::string> outside = take_outside(m, pak, pack);
  const classic::Replacement* rep = classic::replacement_of(e.path);
  if (rep != nullptr && !rep->keep_glowing) m = classic::drop_glowing(m);
  const std::string name = classic::safe_name(classic::model_name(e.path));
  if (m.indices.empty()) {  // all of it glowed: the engine's effect is the whole of it
    stats->models++;
    index += "model " + name + " " + e.path + " 0 0 - - - " +
             std::string(rep != nullptr ? rep->effect : "-") + "\n";
    return true;
  }
  EnhanceOptions t = textures;
  t.scale = o.skin_scale;
  t.tiles = false;
  std::vector<morph::GlbSkin> skins;
  const std::vector<fs::path> places = skin_places(m, name, outside);
  for (const morph::Skin& s : m.skins) {
    const Enhanced en = enhance_texture(e.path, s.indices, s.width, s.height, palette, t);
    skins.push_back({png_of(en.albedo), en.glows ? png_of(en.emissive) : std::vector<uint8_t>{}});
    // The skin beside the model too, for a game that draws the pack's own model with it.
    const fs::path skin = dir / places[skins.size() - 1], glow = classic::luma_file(skin);
    if (skins.back().glow_png.empty()) {  // an earlier run's glow, no longer made, is not read
      std::error_code gone;
      fs::remove(glow, gone);
    }
    if (!classic::write_whole(skin, skins.back().png) ||
        (!skins.back().glow_png.empty() && !classic::write_whole(glow, skins.back().glow_png))) {
      *error = "cannot write " + skin.string();
      return false;
    }
    stats->files += skins.back().glow_png.empty() ? 1 : 2;
  }
  if (!list_skins(dir, name, places)) {
    *error = "cannot write " + (dir / classic::skins_list(name)).string();
    return false;
  }
  morph::GlbOptions g;
  g.unit_m = float(bsp::kUnitM);
  const fs::path at = dir / "models" / (name + ".glb");
  if (!classic::write_whole(at, morph::write_glb(m, name, skins, g))) {
    *error = "cannot write " + at.string();
    return false;
  }
  stats->models++;
  stats->files++;
  index += "model " + name + " " + e.path + " " + std::to_string(m.vertex_count()) + " " +
           std::to_string(m.indices.size() / 3) + " " + std::to_string(m.frames.size()) + " " +
           std::to_string(morph::clips_of(m).names.size()) + " " + std::to_string(skins.size()) +
           " " + std::string(rep != nullptr ? rep->effect : "-") + "\n";
  return true;
}

bool write_sprite(const vfs::PakEntry& e, const vfs::Pak& pak, std::span<const uint8_t> pack,
                  const classic::Palette& palette, const fs::path& dir, std::string& index,
                  ModelStats* stats, std::string* error) {
  morph::Sprite s;
  if (!morph::read_sprite(vfs::pak_file(pack, e), e.path, &s, error)) return false;
  for (morph::SpriteFrame& f : s.frames) {
    assets::IndexedImage img;
    if (f.picture.empty() || !outside_picture(pak, pack, f.picture, &img)) continue;
    f.width = img.width;
    f.height = img.height;
    f.indices = std::move(img.indices);
  }
  std::erase_if(s.frames, [](const morph::SpriteFrame& f) { return f.indices.empty(); });
  const std::string name = classic::safe_name(classic::model_name(e.path));
  for (size_t f = 0; f < s.frames.size(); f++) {
    const morph::SpriteFrame& fr = s.frames[f];
    assets::Image img = classic::to_rgba(fr.indices, fr.width, fr.height, palette);
    for (size_t i = 0; i < fr.indices.size(); i++) {
      if (fr.indices[i] == kClear) img.rgba[i * 4 + 3] = 0;
    }
    const std::string file = (f < 10 ? "0" : "") + std::to_string(f) + ".png";
    const fs::path at = dir / "sprites" / name / file;
    if (!classic::write_whole(at, png_of(img))) {
      *error = "cannot write " + at.string();
      return false;
    }
    stats->files++;
  }
  stats->sprites++;
  const classic::Replacement* rep = classic::replacement_of(e.path);
  index += "sprite " + name + " " + e.path + " - - " + std::to_string(s.frames.size()) + " - - " +
           std::string(rep != nullptr ? rep->effect : "-") + "\n";
  return true;
}

}  // namespace

bool name_skins(std::span<const uint8_t> pack, const fs::path& dir,
                const classic::content::Profile& profile, std::string* error) {
  vfs::Pak pak;
  if (!vfs::read_pak(pack, &pak, error)) return false;
  for (const vfs::PakEntry* e : classic::content::assets_of(pak, profile.models)) {
    morph::Model m;
    std::string unread;
    if (!morph::read_model(vfs::pak_file(pack, *e), e->path, &m, &unread)) continue;
    const std::string name = classic::safe_name(classic::model_name(e->path));
    const std::vector<std::string> outside = take_outside(m, pak, pack);
    const std::vector<fs::path> places = skin_places(m, name, outside);
    std::error_code ec;
    size_t there = 0;
    for (size_t k = 0; k < places.size(); k++) {
      const fs::path from = dir / classic::skin_file(name, k), to = dir / places[k];
      if (from != to && fs::exists(from, ec)) {
        fs::create_directories(to.parent_path(), ec);
        fs::rename(classic::luma_file(from), classic::luma_file(to), ec);
        fs::rename(from, to, ec);
      }
      there += fs::exists(to, ec) ? 1 : 0;
    }
    if (there == places.size() && !places.empty() && !list_skins(dir, name, places)) {
      *error = "cannot write " + (dir / classic::skins_list(name)).string();
      return false;
    }
  }
  return true;
}

bool enhance_models(std::span<const uint8_t> pack, const classic::Palette& palette,
                    const fs::path& dir, const ModelOptions& opts, const EnhanceOptions& textures,
                    ModelStats* stats, std::string* error,
                    const classic::content::Profile& profile) {
  *stats = {};
  vfs::Pak pak;
  if (!vfs::read_pak(pack, &pak, error)) return false;
  std::vector<const vfs::PakEntry*> files = classic::content::assets_of(pak, profile.models);
  for (const vfs::PakEntry* e : classic::content::assets_of(pak, profile.sprites))
    files.push_back(e);
  std::sort(files.begin(), files.end(), [](auto* a, auto* b) { return a->path < b->path; });
  const auto is_model = [&](const vfs::PakEntry& e) {
    return !classic::content::asset_name(profile.models, e.path).empty();
  };
  std::vector<size_t> order(files.size());
  std::iota(order.begin(), order.end(), size_t{0});
  if (opts.sooner) {
    const auto rest = std::stable_partition(order.begin(), order.end(), [&](size_t i) {
      return opts.sooner((is_model(*files[i]) ? "models/" : "sprites/") +
                         classic::safe_name(classic::model_name(files[i]->path)));
    });
    if (opts.only_sooner) order.erase(rest, order.end());
  }
  if (opts.each && !opts.each({}, 0, uint32_t(order.size()))) return false;
  std::vector<std::string> lines(files.size());  // the index's, by the file's place
  std::mutex lock;                               // over everything below the workers share
  uint32_t done = 0;
  bool failed = false;
  const auto one = [&](size_t n) {
    const size_t i = order[n];
    const vfs::PakEntry& e = *files[i];
    const bool model = is_model(e);
    ModelStats wrote;
    std::string why;
    bool ok = true, made = false;
    {
      const std::lock_guard<std::mutex> held(lock);
      if (failed) return;
      // "<files written> <its index line>"
      if (const std::string* line = opts.kept ? opts.kept(e.path) : nullptr) {
        const size_t space = line->find(' ');
        wrote.files = uint32_t(std::strtoul(line->c_str(), nullptr, 10));
        if (space != std::string::npos) lines[i] = line->substr(space + 1) + "\n";
        (model ? wrote.models : wrote.sprites) = 1;
        made = true;
      }
    }
    if (!made)
      ok = model ? write_model(e, pak, pack, palette, dir, opts, textures, lines[i], &wrote, &why)
                 : write_sprite(e, pak, pack, palette, dir, lines[i], &wrote, &why);
    const std::lock_guard<std::mutex> held(lock);
    if (failed) return;
    if (!ok) {
      *error = why;
      failed = true;
      return;
    }
    stats->models += wrote.models;
    stats->sprites += wrote.sprites;
    stats->files += wrote.files;
    if (!made && opts.keep)
      opts.keep(e.path, std::to_string(wrote.files) + " " +
                            lines[i].substr(0, lines[i].find_last_not_of('\n') + 1));
    const std::string_view kind_dir = model ? profile.models.dir : profile.sprites.dir;
    failed =
        opts.each && !opts.each(e.path.substr(kind_dir.size()), ++done, uint32_t(order.size()));
  };
  if (core::run_pieces(order.size(), beside_a_game(textures), opts.leg, one) ==
      core::Ended::given_up) {
    *error = "cancelled";
    return false;
  }
  if (failed) return false;
  if (opts.only_sooner) return true;
  std::string index = "# kind name path vertices triangles frames clips skins replaced-by\n";
  for (const std::string& line : lines) index += line;
  std::string replaced = "# path effect keeps-glowing why\n";
  for (const classic::Replacement& r : classic::kReplacements) {
    replaced += std::string(r.path) + " " + std::string(r.effect) + " " +
                (r.keep_glowing ? "yes" : "no") + " " + std::string(r.why) + "\n";
    if (vfs::pak_find(pak, std::string(r.path)) != nullptr) stats->replaced++;
  }
  if (!classic::write_text(dir / "models" / "index.txt", index) ||
      !classic::write_text(dir / "replaced.txt", replaced)) {
    *error = "cannot write the models' index or replaced.txt under " + dir.string();
    return false;
  }
  stats->files += 2;
  return true;
}

}  // namespace ge::enhance
