// Another game's weapons read for this window (gpu_rtcw_worn_things.hpp).
//
// ge:summary Worn weapons' models read, painted, centred on the hand and joined from their parts
// ge:keywords rtcw classic-remix worn-things palette-skin smooth-normals joined-parts tag_flash
// ge:skill render classic
// ge:test tests/rtcw_worn_things_test.cpp
#include "shooters_edge/rtcw/client/gpu_rtcw_worn_things.hpp"

#include <algorithm>
#include <optional>
#include <span>
#include <utility>

#include "brush/material.hpp"
#include "morph/read.hpp"
#include "morph/smooth.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/classic/held_parts.hpp"

namespace shooters_edge::client {

namespace {

namespace cc = ge::classic::content;
namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace mo = ge::morph;

// The model's first picture: inside it through its game's palette, or the file it names.
bool picture_of(const SearchPath& files, const mo::Model& m, ge::assets::Image& out) {
  if (m.skins.empty()) {
    if (m.skin_paths.empty()) return false;
    std::optional<ge::assets::Image> read = cc::open_picture(files, m.skin_paths[0]);
    if (read) out = std::move(*read);
    return read.has_value();
  }
  constexpr size_t kPalette = 768;
  std::vector<uint8_t> store;
  const std::span<const uint8_t> palette = cc::game_palette(files, store, cc::q1_profile());
  const mo::Skin& skin = m.skins[0];
  const size_t pixels = size_t(std::max(skin.width, 0)) * size_t(std::max(skin.height, 0));
  if (palette.size() < kPalette || pixels == 0 || skin.indices.size() < pixels) return false;
  out.width = skin.width, out.height = skin.height;
  out.rgba.resize(pixels * 4);
  for (size_t i = 0; i < pixels; ++i) {
    std::copy_n(&palette[size_t(skin.indices[i]) * 3], 3, &out.rgba[i * 4]);
    out.rgba[i * 4 + 3] = 255;
  }
  return true;
}

void smooth(mo::Model& m) {
  for (mo::Frame& f : m.frames) {
    const std::vector<float> normals = mo::frame_normals(m, f);
    f.packed_normals.resize(m.vertex_count());
    for (size_t v = 0; v < f.packed_normals.size() && v * 3 + 2 < normals.size(); ++v)
      f.packed_normals[v] = mo::pack_normal(&normals[v * 3]);
  }
}

// The middle of what reaches the farthest forward.
std::array<float, 3> far_end(const mo::Frame& f) {
  constexpr float kNearly = 1;
  std::array<float, 3> sum{};
  float count = 0, most = 0;
  for (size_t i = 0; i + 2 < f.positions.size(); i += 3)
    if (i == 0 || f.positions[i] > most) most = f.positions[i];
  for (size_t i = 0; i + 2 < f.positions.size(); i += 3) {
    if (f.positions[i] < most - kNearly) continue;
    for (size_t k = 0; k < 3; ++k) sum[k] += f.positions[i + k];
    ++count;
  }
  for (float& c : sum) c /= std::max(count, 1.0f);
  return sum;
}

g3::LodFind finder(const ThingsRead& r) {
  return [files = r.files](const std::string& name, std::vector<uint8_t>& store) {
    return cc::find_file(*files, name, store);
  };
}

}  // namespace

void rtcw_worn_grip(mo::Model& m, bool centred) {
  constexpr std::string_view kFlash = "tag_flash";
  if (m.frames.empty()) return;
  if (centred) {
    std::array<float, 3> middle{};
    for (size_t k = 0; k < 3; ++k) middle[k] = (m.frames[0].min[k] + m.frames[0].max[k]) / 2;
    for (mo::Frame& f : m.frames) {
      for (size_t i = 0; i < f.positions.size(); ++i) f.positions[i] -= middle[i % 3];
      for (size_t k = 0; k < 3; ++k) f.min[k] -= middle[k], f.max[k] -= middle[k];
    }
  }
  if (std::ranges::find(m.tag_names, kFlash) != m.tag_names.end()) return;
  m.tag_names.emplace_back(kFlash);
  for (mo::Frame& f : m.frames) {
    f.tags.emplace_back().origin = far_end(f);
  }
}

// One surface over the whole model, its material named for the model and painted by `picture`.
void RtcwWornThings::take(const ThingsRead& r, mo::Model&& m, const std::string& name,
                          ge::assets::Image&& picture, RtcwWornModel& out) {
  const std::string material = name.substr(0, name.rfind('.')) + "_worn";
  mo::Surface whole;
  whole.name = "worn";
  whole.materials = {material};
  whole.vertex_count = m.vertex_count();
  whole.index_count = uint32_t(m.indices.size());
  m.surfaces = {whole};
  for (size_t i = 3; i < picture.rgba.size(); i += 4) picture.rgba[i] = 255;
  painted_[ge::brush::material_key(material)] = std::move(picture);
  out.lod.levels.clear();
  out.lod.levels.push_back(std::move(m));
  out.look = g3::model_look(*r.scene, *r.book, source_, out.lod, nullptr);
}

void RtcwWornThings::read_model(const ThingsRead& r, const std::string& name, RtcwWornModel& out) {
  std::string why;
  if (name.empty()) return;
  if (name.ends_with(".md3")) {  // by its own name: this game's packs hold others beside some
    if (g3::open_lod_model(finder(r), name, out.lod, why))
      out.look = g3::model_look(*r.scene, *r.book, source_, out.lod, nullptr);
    else
      out.lod.levels.clear();
    return;
  }
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = cc::find_file(*r.files, name, store);
  mo::Model m;
  ge::assets::Image picture;
  if (bytes.empty() || !mo::read_model(bytes, name, &m, &why) || m.frames.empty() ||
      m.vertex_count() == 0 || !picture_of(*r.files, m, picture))
    return;
  std::vector<ge::assets::Image> big;
  if (r.caches != nullptr &&
      gc::cached_skins(r.caches->of_file(name), gc::model_name(name), uint32_t(picture.width),
                       uint32_t(picture.height), &big) &&
      !big.empty())
    picture = std::move(big[0]);
  smooth(m);
  take(r, std::move(m), name, std::move(picture), out);
}

// A weapon kept in parts, joined at the eye.
void RtcwWornThings::read_joined(const ThingsRead& r, const std::string& name, RtcwWornModel& out) {
  cc::OpenedModel joined;
  std::string why;
  if (!gc::held_parts(*r.files, name, joined, why, r.book) || joined.skins.empty()) return;
  if (joined.morph.frames.empty()) return;
  smooth(joined.morph);
  take(r, std::move(joined.morph), name + ".eye", std::move(joined.skins[0]), out);
}

void RtcwWornThings::read_glow(const ThingsRead& r, const std::string& name, RtcwWornModel& out) {
  constexpr float kHalf = 16;
  if (r.book->find(name) == nullptr && !cc::open_picture(*r.files, name)) return;
  mo::Model m;
  mo::Frame& f = m.frames.emplace_back();
  f.positions = {0, kHalf, kHalf, 0, -kHalf, kHalf, 0, -kHalf, -kHalf, 0, kHalf, -kHalf};
  f.min = {0, -kHalf, -kHalf}, f.max = {0, kHalf, kHalf};
  f.radius = kHalf * 1.5f;
  constexpr float kAhead[3] = {1, 0, 0};
  f.packed_normals.assign(4, mo::pack_normal(kAhead));
  m.st = {0, 0, 1, 0, 1, 1, 0, 1};
  m.indices = {0, 1, 2, 0, 2, 3};
  mo::Surface& s = m.surfaces.emplace_back();
  s.name = "glow";
  s.materials = {name};
  s.vertex_count = 4, s.index_count = 6;
  out.lod.levels = {std::move(m)};
  out.look = g3::model_look(*r.scene, *r.book, source_, out.lod, nullptr);
}

void RtcwWornThings::read(const ThingsRead& r) {
  things_.clear();
  painted_.clear();
  source_ = [this, own = r.pictures](std::string_view asked, ge::assets::Image* img) {
    const auto at = painted_.find(ge::brush::material_key(asked));
    if (at == painted_.end()) return (*own)(asked, img);
    *img = at->second;
    return true;
  };
  for (const std::string_view id : rtcw_worn_games()) {
    // Any of a game's view models tells that its packs are open.
    const std::span<const RtcwWornLook> looks = rtcw_worn_looks(id);
    const bool open = std::ranges::any_of(looks, [&](const RtcwWornLook& look) {
      std::vector<uint8_t> store;
      return !cc::find_file(*r.files, look.view, store).empty();
    });
    if (!open) continue;
    for (const RtcwWornLook& look : looks) {
      RtcwWornThing& t = things_.emplace_back();
      t.look = &look;
      if (look.parts)
        read_joined(r, look.view, t.view);
      else
        read_model(r, look.view, t.view);
      if (look.glows)
        read_glow(r, look.missile, t.missile);
      else
        read_model(r, look.missile, t.missile);
      read_model(r, look.piece, t.piece);
      for (mo::Model& m : t.view.lod.levels) rtcw_worn_grip(m, false);
      std::ranges::copy(look.light, std::begin(t.fires.light));
      t.fires.steady = look.line == RtcwWornLine::kBeam;
      RtcwWornModel held;
      read_model(r, look.held, held);
      if (!held.has()) continue;
      for (mo::Model& m : held.lod.levels) rtcw_worn_grip(m, !look.parts);
      t.held.gun = std::move(held.lod);
      t.held.gun_path = look.held;
      if (!look.parts) continue;
      // Its parts beside it, as this game hangs its own.
      const std::string stem = look.held.substr(0, look.held.rfind('.'));
      std::string why;
      if (!g3::open_lod_model(finder(r), stem + "_barrel.md3", t.held.barrel, why))
        t.held.barrel.levels.clear();
      if (!g3::open_lod_model(finder(r), stem + "_flash.md3", t.held.flash, why))
        t.held.flash.levels.clear();
      t.fires.flashes = !t.held.flash.levels.empty();
      read_model(r, stem + "_flash.md3", t.flash);
    }
  }
}

void RtcwWornThings::done() {
  painted_.clear();
  source_ = nullptr;
}

const RtcwWornThing* RtcwWornThings::find(const gc::RtcwWorn* worn, int32_t weapon) const {
  if (worn == nullptr || things_.empty()) return nullptr;
  const RtcwWornLook* look = rtcw_worn_look(worn, weapon);
  if (look == nullptr) return nullptr;
  const auto at = std::ranges::find(things_, look, &RtcwWornThing::look);
  return at == things_.end() ? nullptr : &*at;
}

}  // namespace shooters_edge::client
