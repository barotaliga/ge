// A set of textures made into the cache (texture_set.hpp).
//
// ge:summary Writes a texture's maps, drops the stale ones, and runs a set over its workers
// ge:keywords texture-set enhance_set workers threads maps alpha index journal
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_texture_set_test.cpp
#include "shooters_edge/classicenhance/texture_set.hpp"

#include <cmath>
#include <cstdlib>
#include <mutex>
#include <set>
#include <system_error>
#include <vector>

#include "blueprint/picture.hpp"

namespace ge::classicenhance {

namespace fs = std::filesystem;

namespace {

// `rgba`'s alpha drawn `scale` times larger along its outline, grey in the colours and opaque;
// nothing when the picture is opaque everywhere (a paletted game's, or a full-colour one with no
// alpha).
assets::Image alpha_of(const assets::Image& rgba, int scale) {
  blueprint::Plane seen(rgba.width, rgba.height);
  bool any = false;
  for (size_t i = 0; i < seen.v.size(); i++) {
    const uint8_t a = rgba.rgba[4 * i + 3];
    seen.v[i] = float(a) / 255.0f;
    any = any || a != 255;
  }
  if (!any) return {};
  const blueprint::Plane big = blueprint::grown_mask(seen, scale);
  assets::Image out{big.w, big.h, std::vector<uint8_t>(big.v.size() * 4, 255)};
  for (size_t i = 0; i < big.v.size(); i++) {
    uint8_t* p = &out.rgba[4 * i];
    p[0] = p[1] = p[2] = uint8_t(std::lround(255.0f * big.v[i]));
  }
  return out;
}

// The maps of `e`, made from `t`, into `at`; how many files, 0 when one could not be written. A map
// `e` lacks is removed: an earlier run's (another game's glow range, a material since without
// relief) would otherwise still be read and drawn.
uint32_t write_maps(const fs::path& at, const PackTexture& t, const Enhanced& e) {
  // A full-colour picture's own alpha (what its material blends or cuts by: an armour's shine, a
  // grate's holes) goes upscaled beside the albedo, whose alpha is the glow.
  const assets::Image alpha = alpha_of(t.rgba, e.albedo.width / t.width);
  const bool relief = e.height.width > 0;
  const struct {
    const char* file;
    const assets::Image* map;  // null: not made
  } maps[] = {{"albedo.png", &e.albedo},
              {"height.png", relief ? &e.height : nullptr},
              {"normal.png", relief ? &e.normal : nullptr},
              {"roughness.png", relief ? &e.roughness : nullptr},
              {"emissive.png", e.glows ? &e.emissive : nullptr},
              {"alpha.png", alpha.width > 0 ? &alpha : nullptr}};
  uint32_t files = 0;
  for (const auto& m : maps) {
    if (m.map == nullptr) {
      std::error_code gone;
      fs::remove(at / m.file, gone);
    } else if (save_png(at / m.file, *m.map)) {
      files++;
    } else {
      return 0;
    }
  }
  return files;
}

// One run over a set: what its workers share, under `lock`.
struct SetRun {
  const TextureSet& set;
  const RunOptions& o;
  Reports& rep;
  std::string* error;
  std::vector<std::string> lines;  // the index's, by the texture's place in the set
  uint32_t files = 0;
  bool failed = false;
  std::mutex lock;

  SetRun(const TextureSet& s, const RunOptions& options, Reports& reports, std::string* why)
      : set(s), o(options), rep(reports), error(why), lines(s.textures.size()) {}

  // Texture `i` made, or taken from the run cut off before; nothing once an item has failed.
  void make(size_t i) {
    const PackTexture& t = set.textures[i];
    const std::string item = t.second ? t.name + " (second program)" : t.name;
    {
      const std::lock_guard<std::mutex> held(lock);
      if (failed) return;
      if (const std::string* kept = rep.resumed(item)) {
        // "<files written> <its index line>"
        const size_t space = kept->find(' ');
        files += uint32_t(std::strtoul(kept->c_str(), nullptr, 10));
        if (space != std::string::npos) lines[i] = kept->substr(space + 1);
        failed = !rep.item(item, error);
        return;
      }
    }
    const Enhanced e = set.make(t);
    const std::string folder = classic::safe_name(t.name);
    const fs::path at = classic::program_dir(set.dir, t.second) / set.folder / folder;
    const uint32_t wrote = write_maps(at, t, e);
    const assets::Image source = o.progress ? picture_of(t, *set.palette) : assets::Image{};
    const std::lock_guard<std::mutex> held(lock);
    if (failed) return;
    if (wrote == 0) {
      *error = "cannot write the maps of texture '" + t.name + "' under " + at.string();
      failed = true;
      return;
    }
    files += wrote;
    lines[i] = t.name + " " + (t.second ? std::string(classic::kSecondProgram) + "/" : "") +
               folder + " " + std::to_string(t.width) + " " + std::to_string(t.height) + " " +
               material_name(e.material) + " " + (e.glows ? "glows" : "-") + " " + t.map;
    rep.keep(item, std::to_string(wrote) + " " + lines[i]);
    failed = !(o.progress ? rep.item(item, error, &source, &e.albedo) : rep.item(item, error));
  }
};

}  // namespace

assets::Image picture_of(const PackTexture& t, const classic::Palette& palette) {
  return t.indexed.empty() ? t.rgba : classic::to_rgba(t.indexed, t.width, t.height, palette);
}

void one_a_folder(std::vector<PackTexture>* textures) {
  std::set<std::string> folders;
  std::erase_if(*textures, [&folders](const PackTexture& t) {
    return !folders.insert((t.second ? "second/" : "") + classic::safe_name(t.name)).second;
  });
}

bool enhance_set(const TextureSet& set, const RunOptions& o, Reports& rep, StageResult& r,
                 uint32_t* glowing, std::string* error) {
  rep.started(set.textures.size());
  SetRun run(set, o, rep, error);
  core::run_pieces(set.textures.size(), beside_a_game(o.textures), o.leg,
                   [&run](size_t i) { run.make(i); });
  r.files += run.files;
  if (run.failed || rep.cancelled(error)) return false;
  std::string index = "# name folder width height material glows (first map)\n";
  for (const std::string& line : run.lines) {
    index += line + "\n";
    if (line.find(" glows ") != std::string::npos) ++*glowing;
  }
  const fs::path at = set.dir / set.folder / "index.txt";
  if (!classic::write_text(at, index)) {
    *error = "cannot write " + at.string();
    return false;
  }
  r.files++;
  return true;
}

}  // namespace ge::classicenhance
