// A set of textures made into the cache (texture_set.hpp).
//
// ge:summary Writes a texture's maps, drops the stale ones, and runs a set over its workers
// ge:keywords texture-set enhance_set workers threads maps alpha index journal
// ge:skill classicenhance
// ge:test tests/shooters_edge_classicenhance_pipeline_test.cpp
#include "shooters_edge/classicenhance/texture_set.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <mutex>
#include <system_error>
#include <thread>
#include <vector>

namespace ge::classicenhance {

namespace fs = std::filesystem;

namespace {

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

// The maps of `e`, made from `t`, into `at`; how many files, 0 when one could not be written. A map
// `e` lacks is removed: an earlier run's (another game's glow range, a material since without
// relief) would otherwise still be read and drawn.
uint32_t write_maps(const fs::path& at, const PackTexture& t, const Enhanced& e) {
  // A full-colour picture's own alpha (what its material blends or cuts by: an armour's shine, a
  // grate's holes) goes upscaled beside the albedo, whose alpha is the glow.
  const assets::Image alpha = alpha_of(t.rgba, e.albedo.width, e.albedo.height);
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

// One run over a set: what its workers share, under `lock` but for `next`.
struct SetRun {
  const TextureSet& set;
  const RunOptions& o;
  Reports& rep;
  std::string* error;
  std::vector<std::string> lines;  // the index's, by the texture's place in the set
  uint32_t files = 0;
  bool failed = false;
  std::atomic<size_t> next{0};
  std::mutex lock;

  SetRun(const TextureSet& s, const RunOptions& options, Reports& reports, std::string* why)
      : set(s), o(options), rep(reports), error(why), lines(s.textures.size()) {}

  // The next texture made; false when none is left or the run is over.
  bool step() {
    const size_t i = next.fetch_add(1);
    if (i >= set.textures.size()) return false;
    const PackTexture& t = set.textures[i];
    const std::string item = t.second ? t.name + " (second program)" : t.name;
    {
      const std::lock_guard<std::mutex> held(lock);
      if (failed) return false;
      if (const std::string* kept = rep.resumed(item)) {
        // "<files written> <its index line>"
        const size_t space = kept->find(' ');
        files += uint32_t(std::strtoul(kept->c_str(), nullptr, 10));
        if (space != std::string::npos) lines[i] = kept->substr(space + 1);
        failed = !rep.item(item, error);
        return !failed;
      }
    }
    const Enhanced e = set.make(t);
    const std::string folder = classic::safe_name(t.name);
    const fs::path at = classic::program_dir(set.dir, t.second) / set.folder / folder;
    const uint32_t wrote = write_maps(at, t, e);
    const assets::Image source = o.progress ? picture_of(t, *set.palette) : assets::Image{};
    const std::lock_guard<std::mutex> held(lock);
    if (failed) return false;
    if (wrote == 0) {
      *error = "cannot write the maps of texture '" + t.name + "' under " + at.string();
      failed = true;
      return false;
    }
    files += wrote;
    lines[i] = t.name + " " + (t.second ? std::string(classic::kSecondProgram) + "/" : "") +
               folder + " " + std::to_string(t.width) + " " +
               std::to_string(t.height) + " " + material_name(e.material) + " " +
               (e.glows ? "glows" : "-") + " " + t.map;
    rep.keep(item, std::to_string(wrote) + " " + lines[i]);
    failed = !(o.progress ? rep.item(item, error, &source, &e.albedo) : rep.item(item, error));
    return !failed;
  }
};

}  // namespace

assets::Image picture_of(const PackTexture& t, const classic::Palette& palette) {
  return t.indexed.empty() ? t.rgba : classic::to_rgba(t.indexed, t.width, t.height, palette);
}

bool enhance_set(const TextureSet& set, const RunOptions& o, Reports& rep, StageResult& r,
                 uint32_t* glowing, std::string* error) {
  rep.started(set.textures.size());
  SetRun run(set, o, rep, error);
  const auto work = [&run] {
    while (run.step()) {
    }
  };
  // Threads of their own, never the bakes' pool: a game goes on drawing while this runs, and its
  // own bakes need the pool.
  std::vector<std::thread> others;
  for (size_t k = 1; k < std::min(set.workers, set.textures.size()); k++) others.emplace_back(work);
  work();
  for (std::thread& t : others) t.join();
  r.files += run.files;
  if (run.failed) return false;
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
