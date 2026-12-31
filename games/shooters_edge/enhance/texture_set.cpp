// A set of textures made into the cache (texture_set.hpp).
//
// ge:summary Writes a texture's maps, drops the stale ones, and runs a set over its workers
// ge:keywords texture-set enhance_set workers threads maps alpha index journal disk-full free-space
// ge:skill enhance
// ge:test tests/shooters_edge_enhance_texture_set_test.cpp
#include "shooters_edge/enhance/texture_set.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <numeric>
#include <set>
#include <system_error>
#include <vector>

#include "blueprint/picture.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/layout.hpp"

namespace ge::enhance {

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

// The maps of `e`, made from `t`, into the program's folder `dir`, its colours at `file` below it
// and the relief among them when `relief`; how many files, 0 when one could not be written. A map
// `e` lacks is removed: an earlier run's (another game's glow range, a material since without
// relief) would otherwise still be read and drawn.
uint32_t write_maps(const fs::path& dir, const fs::path& file, const PackTexture& t, Enhanced& e,
                    bool relief) {
  // A full-colour picture's own alpha (what its material blends or cuts by: an armour's shine, a
  // grate's holes) goes upscaled with its colours.
  const assets::Image alpha = alpha_of(t.rgba, e.albedo.width / t.width);
  for (size_t i = 3; i < e.albedo.rgba.size(); i += 4)
    e.albedo.rgba[i] = alpha.rgba.size() == e.albedo.rgba.size() ? alpha.rgba[i - 3] : uint8_t{255};
  const assets::Image surface = relief && e.height.width > 0 ? relief_of(e) : assets::Image{};
  const struct {
    fs::path at;
    const assets::Image* map;  // null: not made
  } maps[] = {{dir / file, &e.albedo},
              {dir / classic::luma_file(file), e.glows ? &e.emissive : nullptr},
              {dir / classic::relief_file(file), surface.width > 0 ? &surface : nullptr}};
  uint32_t files = 0;
  for (const auto& m : maps) {
    if (!relief && &m == &maps[2]) continue;  // the set has none, a wall of that picture may
    if (m.map == nullptr) {
      std::error_code gone;
      fs::remove(m.at, gone);
    } else if (save_png(m.at, *m.map)) {
      files++;
    } else {
      return 0;
    }
  }
  return files;
}

// What the reports and the journal call `t`.
std::string item_name(const PackTexture& t) {
  return t.second ? t.name + " (second program)" : t.name;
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
    const std::string item = item_name(t);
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
    Enhanced e = set.make(t);
    const fs::path file = set.place(t.name);
    const fs::path dir = classic::program_dir(set.dir, t.second);
    const uint32_t wrote = write_maps(dir, file, t, e, set.relief);
    const assets::Image source = o.progress ? picture_of(t, *set.palette) : assets::Image{};
    const std::lock_guard<std::mutex> held(lock);
    if (failed) return;
    if (wrote == 0) {
      *error = "cannot write the maps of texture '" + t.name + "' as " + (dir / file).string();
      failed = true;
      return;
    }
    files += wrote;
    lines[i] = t.name + " " + (t.second ? std::string(classic::kSecondProgram) + "/" : "") +
               file.generic_string() + " " + std::to_string(t.width) + " " +
               std::to_string(t.height) + " " + material_name(e.material) + " " +
               (e.glows ? "glows" : "-") + " " + t.map;
    rep.keep(item, std::to_string(wrote) + " " + lines[i]);
    failed = !(o.progress ? rep.item(item, error, &source, &e.albedo) : rep.item(item, error));
  }
};

// The bytes the pictures of `set` still to make take: the albedo of each and its relief, four bytes
// a texel, stored as they are.
uint64_t bytes_to_write(const TextureSet& set, const RunOptions& o, const Reports& rep) {
  uint64_t bytes = 0;
  for (const PackTexture& t : set.textures) {
    if (rep.made(item_name(t))) continue;
    const auto scale = uint64_t(fitted_scale(t.width, t.height, o.textures.scale));
    bytes += uint64_t(t.width) * uint64_t(t.height) * scale * scale * 4 * (set.relief ? 2 : 1);
  }
  return bytes;
}

// "7.5 GB", for a player.
std::string gigabytes(uint64_t bytes) {
  char text[32];
  std::snprintf(text, sizeof text, "%.1f GB", double(bytes) / 1e9);
  return text;
}

// Whether the disk holds what the set writes and leaves the player some; the reason in `*error`.
bool room_for(const TextureSet& set, const RunOptions& o, const Reports& rep, std::string* error) {
  constexpr uint64_t kLeft = uint64_t{1000} * 1000 * 1000;
  std::error_code ec;
  fs::create_directories(set.dir, ec);
  const fs::space_info disk = fs::space(set.dir, ec);
  const uint64_t need = bytes_to_write(set, o, rep);
  if (ec || need == 0 || disk.available >= need + kLeft) return true;
  *error = "The disk has " + gigabytes(disk.available) + " free and this needs " +
           gigabytes(need + kLeft) + ". Free some space, then type \"enhance\".";
  return false;
}

}  // namespace

assets::Image relief_of(const Enhanced& e) {
  assets::Image out = e.normal;
  for (size_t i = 0; i + 3 < out.rgba.size(); i += 4) {
    out.rgba[i + 2] = e.height.rgba[i];
    out.rgba[i + 3] = e.roughness.rgba[i];
  }
  return out;
}

assets::Image picture_of(const PackTexture& t, const classic::Palette& palette) {
  return t.indexed.empty() ? t.rgba : classic::to_rgba(t.indexed, t.width, t.height, palette);
}

void one_a_file(std::vector<PackTexture>* textures, FilePlace place) {
  std::set<std::string> files;
  std::erase_if(*textures, [&](const PackTexture& t) {
    return !files.insert((t.second ? "second/" : "") + place(t.name).generic_string()).second;
  });
}

bool write_skies(std::span<const PackTexture> textures, const classic::Palette& palette,
                 const EnhanceOptions& how, const fs::path& dir, uint32_t* files,
                 std::string* error) {
  for (const PackTexture& t : textures) {
    if (!t.marks.sky || t.indexed.empty() || t.width != 2 * t.height) continue;
    const assets::Image both = picture_of(t, palette);
    const int side = t.height;
    for (const bool front : {true, false}) {
      assets::Image half{side, side, std::vector<uint8_t>(size_t(side) * size_t(side) * 4)};
      for (int y = 0; y < side; y++)
        for (int x = 0; x < side; x++) {
          const size_t from = size_t(y) * size_t(t.width) + size_t(front ? x : x + side);
          uint8_t* to = &half.rgba[(size_t(y) * size_t(side) + size_t(x)) * 4];
          std::copy_n(&both.rgba[from * 4], 3, to);
          to[3] = front && t.indexed[from] == 0 ? 0 : 255;  // the first colour is no cloud
        }
      blueprint::PictureOptions as;
      as.grow.scale = fitted_scale(side, side, how.scale);
      as.grow.kind = blueprint::Kind::unknown;
      as.cut = front;
      blueprint::MapSet big = how.draw(half, as, {});
      const fs::path at = classic::program_dir(dir, t.second) /
                          classic::texture_file(t.name + (front ? "_alpha" : "_solid"));
      if (!save_png(at, {big.w, big.h, std::move(big.colour)})) {
        *error = "cannot write " + at.string();
        return false;
      }
      ++*files;
    }
  }
  return true;
}

bool enhance_set(const TextureSet& set, const RunOptions& o, Reports& rep, StageResult& r,
                 uint32_t* glowing, std::string* error) {
  SetRun run(set, o, rep, error);
  std::vector<size_t> order(set.textures.size());
  std::iota(order.begin(), order.end(), size_t{0});
  if (o.sooner) {
    const auto rest = std::stable_partition(order.begin(), order.end(), [&](size_t i) {
      return o.sooner(set.folder + ("/" + classic::safe_name(set.textures[i].name)));
    });
    if (o.only_sooner) order.erase(rest, order.end());
  }
  rep.started(order.size());
  if (!room_for(set, o, rep, error)) return false;
  core::run_pieces(order.size(), beside_a_game(o.textures), o.leg,
                   [&](size_t i) { run.make(order[i]); });
  r.files += run.files;
  if (run.failed || rep.cancelled(error)) return false;
  if (o.only_sooner) return true;  // the index is the whole set's
  std::string index = "# name file width height material glows (first map)\n";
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

}  // namespace ge::enhance
