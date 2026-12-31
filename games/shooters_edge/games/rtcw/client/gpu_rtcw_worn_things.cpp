// Another game's weapons read for this window (gpu_rtcw_worn_things.hpp).
//
// ge:summary Worn weapons' models read, painted, centred on the hand and joined from their parts
// ge:keywords rtcw classic-remix worn-things palette-skin smooth-normals joined-parts tag_flash
// ge:skill render classic
// ge:test tests/rtcw_worn_things_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_things.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <filesystem>
#include <optional>
#include <span>
#include <utility>

#include "assets/pcx.hpp"
#include "bsp/map.hpp"
#include "bsp/material.hpp"
#include "bsp/read.hpp"
#include "morph/read.hpp"
#include "morph/smooth.hpp"
#include "shooters_edge/app/classic_models.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/own_pictures.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/classic/enhance/weapons.hpp"
#include "shooters_edge/classic/figure_art.hpp"
#include "shooters_edge/classic/held_parts.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_lender.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_surface_words.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_items.hpp"
#include "vfs/search.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"
#endif
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_hook.hpp"
#include "shooters_edge/games/q2/defs/q2_tech_rules.hpp"
#endif

namespace shooters_edge::client {

namespace {

namespace cc = ge::classic::content;
namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace mo = ge::morph;

// A box kept as a small level: its faces as one surface about its middle, stood on its floor.
bool read_box(const SearchPath& files, std::span<const uint8_t> bytes, mo::Model& out,
              ge::assets::Image& picture) {
  constexpr size_t kAxisOf[3] = {0, 2, 1};  // the map's axes among the drawn ones
  std::vector<uint8_t> store;
  const std::span<const uint8_t> palette = cc::game_palette(files, store, cc::q1_profile());
  ge::bsp::Map level;
  std::string why;
  if (palette.empty() || !ge::bsp::read_bsp(bytes, &level, &why)) return false;
  const ge::render::MorphModel drawn = models::morph_from_brush(level, palette);
  const size_t count = drawn.vertex_count();
  if (count == 0) return false;
  mo::Frame f;
  f.positions.reserve(count * 3);
  f.packed_normals.reserve(count);
  for (size_t v = 0; v < count; ++v) {
    float up[3];
    for (size_t k = 0; k < 3; ++k) {
      const float at = drawn.positions[0][v * 3 + kAxisOf[k]] / float(ge::bsp::kUnitM);
      f.positions.push_back(at);
      f.min[k] = v == 0 ? at : std::min(f.min[k], at);
      f.max[k] = v == 0 ? at : std::max(f.max[k], at);
      up[k] = drawn.normals[0][v * 3 + kAxisOf[k]];
    }
    f.packed_normals.push_back(mo::pack_normal(up));
  }
  const float middle[3] = {(f.min[0] + f.max[0]) / 2, (f.min[1] + f.max[1]) / 2, f.min[2]};
  for (size_t i = 0; i < f.positions.size(); ++i) f.positions[i] -= middle[i % 3];
  for (size_t k = 0; k < 3; ++k) f.min[k] -= middle[k], f.max[k] -= middle[k];
  out.frames.push_back(std::move(f));
  out.st = drawn.uv;
  out.indices.assign(drawn.indices.rbegin(), drawn.indices.rend());  // seen from the other side
  picture.width = int(drawn.skin.width), picture.height = int(drawn.skin.height);
  picture.rgba = drawn.skin.rgba;
  return true;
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

// The player's own picture for the skin `which` of the model `name`: beside the model or under
// textures/ by the skin's number, or under the name of the file the skin is. A full-colour file is
// asked for where it is opened.
std::optional<cc::OwnPicture> players_own(const SearchPath& files, std::string_view name,
                                          const mo::Model& m, size_t which) {
  if (files.pure || !files.own_shelf) return std::nullopt;
  std::vector<std::string> places;
  if (name.ends_with(".mdl")) {
    const std::string nth = "_" + std::to_string(which);
    const std::string stem(ge::classic::model_name(name));
    places = {std::string(name) + nth, "textures/models/" + stem + nth, "textures/" + stem + nth};
  } else if (which < m.skin_paths.size() && m.skin_paths[which].ends_with(".pcx")) {
    const std::string& file = m.skin_paths[which];
    places = {file.substr(0, file.size() - 4)};
  }
  if (places.empty()) return std::nullopt;
  return cc::own_picture(files, places, "the game's own skin of " + std::string(name));
}

}  // namespace

bool rtcw_worn_picture(const SearchPath& files, std::string_view name, const mo::Model& m,
                       ge::assets::Image& out, size_t which, bool* own) {
  if (own != nullptr) *own = false;
  if (std::optional<cc::OwnPicture> mine = players_own(files, name, m, which)) {
    if (own != nullptr) *own = true;
    out = std::move(mine->image);
    return true;
  }
  if (m.skins.empty()) {
    if (m.skin_paths.empty()) return false;
    which = std::min(which, m.skin_paths.size() - 1);
    std::optional<ge::assets::Image> read =
        cc::open_picture(files, m.skin_paths[which], nullptr, nullptr, own);
    if (read) out = std::move(*read);
    return read.has_value();
  }
  constexpr size_t kPalette = 768;
  std::vector<uint8_t> store;
  const std::span<const uint8_t> palette = cc::game_palette(files, store, cc::q1_profile());
  const mo::Skin& skin = m.skins[std::min(which, m.skins.size() - 1)];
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

std::optional<ge::assets::Image> rtcw_worn_clear_picture(const SearchPath& files,
                                                         const std::string& name) {
  constexpr uint8_t kOpen = 255;
  std::vector<uint8_t> store;
  std::string why;
  ge::assets::IndexedImage read;
  if (!ge::assets::decode_pcx(cc::find_file(files, name, store), name, &read, &why))
    return std::nullopt;
  ge::assets::Image out;
  out.width = read.width, out.height = read.height;
  out.rgba = ge::assets::pcx_rgba(read);
  for (size_t i = 0; i < read.indices.size(); ++i)
    if (read.indices[i] == kOpen) out.rgba[i * 4 + 3] = 0;
  return out;
}

void rtcw_worn_powers(ge::assets::Image& picture) {
  const auto was_w = uint32_t(picture.width), was_h = uint32_t(picture.height);
  const uint32_t w = std::bit_ceil(was_w), h = std::bit_ceil(was_h);
  if ((w == was_w && h == was_h) || picture.rgba.size() < size_t{4} * was_w * was_h) return;
  std::vector<uint8_t> whole(size_t{4} * w * h);
  for (uint32_t y = 0; y < h; ++y) {
    const uint32_t row = (2 * y + 1) * was_h / (2 * h);
    for (uint32_t x = 0; x < w; ++x) {
      const uint32_t column = (2 * x + 1) * was_w / (2 * w);
      std::copy_n(&picture.rgba[(size_t{row} * was_w + column) * 4], 4,
                  &whole[(size_t{y} * w + x) * 4]);
    }
  }
  picture.width = int(w), picture.height = int(h);
  picture.rgba = std::move(whole);
}

ge::bsp::MaterialBook rtcw_worn_painted(const std::string& name) {
  const std::string script =
      name + "\n{\nnopicmip\n{\nmap " + name + ".tga\nrgbgen lightingdiffuse\n}\n}\n";
  return ge::bsp::read_materials(std::vector<ge::bsp::ScriptFile>{{"scripts/worn.shader", script}});
}

void rtcw_worn_smooth(mo::Model& m) {
  for (mo::Frame& f : m.frames) {
    const std::vector<float> normals = mo::frame_normals(m, f);
    f.packed_normals.resize(m.vertex_count());
    for (size_t v = 0; v < f.packed_normals.size() && v * 3 + 2 < normals.size(); ++v)
      f.packed_normals[v] = mo::pack_normal(&normals[v * 3]);
  }
}

bool rtcw_worn_bare(mo::Model& m) {
  // Which triangles are the flash is told as for that game's own held weapons; its colours do not
  // matter to it.
  const std::vector<uint8_t> flash = gc::held_from_morph(m, {}).flame;
  size_t kept = 0;
  for (size_t t = 0; t < flash.size(); ++t)
    if (flash[t] == 0) std::copy_n(&m.indices[t * 3], 3, &m.indices[3 * kept++]);
  if (kept == flash.size()) return false;
  m.indices.resize(kept * 3);
  for (mo::Surface& s : m.surfaces) s.index_count = uint32_t(m.indices.size());
  return true;
}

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

namespace {

// Sources by their place in the search path: from `first` up to `last`.
struct SourceRun {
  size_t first = 0, last = 0;
};

std::vector<ge::bsp::ScriptFile> scripts_of(const SearchPath& files, const SourceRun& run) {
  std::vector<ge::bsp::ScriptFile> texts;
  for (std::string& path : cc::files_as_listed(files, "scripts/", ".shader", run.first, run.last)) {
    const std::optional<ge::vfs::FileRef> at = ge::vfs::find_below(files.vfs, path, run.last);
    std::vector<uint8_t> bytes;
    std::string why;
    if (at && ge::vfs::read(files.vfs, *at, &bytes, &why))
      texts.push_back({std::move(path), std::string(bytes.begin(), bytes.end())});
  }
  return texts;
}

// Where the campaign's packs lie among the other games' sources: this game's folder up to its
// first pack for matches. Every other game's source when there is no pack of either kind.
SourceRun campaign_run(const SearchPath& files) {
  const auto& all = files.vfs.sources;
  const size_t guests = std::min(files.guest_sources, all.size());
  const auto split = [&](size_t i) {
    const std::filesystem::path at(all[i].path);
    return std::pair(at.parent_path(), at.filename().string());
  };
  size_t end = guests;
  while (end > 0 && !split(end - 1).second.starts_with("sp_pak")) --end;
  if (end == 0) return {0, guests};
  SourceRun run{end - 1, end};
  const std::filesystem::path folder = split(run.first).first;
  while (run.first > 0 && split(run.first - 1).first == folder) --run.first;
  return run;
}

}  // namespace

ge::bsp::MaterialBook rtcw_worn_materials(const SearchPath& files,
                                          const ge::bsp::MaterialBook& book) {
  ge::bsp::MaterialBook out = ge::bsp::read_materials(scripts_of(files, {0, files.guest_sources}),
                                                      cc::material_files(files));
  out.fill_in(book);
  return out;
}

ge::bsp::MaterialBook rtcw_campaign_materials(const SearchPath& files,
                                              const ge::bsp::MaterialBook& book) {
  ge::bsp::MaterialOptions options;
  options.surface_words = gc::rtcw_surface_words(gc::RtcwRelease::kSingle);
  options.rules = ge::bsp::MaterialRules::rtcw_single;
  ge::bsp::MaterialBook out = ge::bsp::read_materials(scripts_of(files, campaign_run(files)),
                                                      cc::material_files(files), options);
  out.fill_in(book);
  return out;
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
  if (!name.ends_with(".md2")) rtcw_worn_powers(picture);
  painted_[ge::bsp::material_key(material)] = std::move(picture);
  out.lod.levels.clear();
  out.lod.levels.push_back(std::move(m));
  out.look = g3::model_look(*r.scene, rtcw_worn_painted(material), theirs_, out.lod, nullptr);
}

void RtcwWornThings::read_model(const ThingsRead& r, const std::string& name, RtcwWornModel& out,
                                int skin) {
  std::string why;
  if (name.empty()) return;
  if (name.ends_with(".md3")) {  // by its own name: this game's packs hold others beside some
    if (g3::open_lod_model(finder(r), name, out.lod, why))
      out.look = g3::model_look(*r.scene, *r.book, theirs_, out.lod, nullptr);
    else
      out.lod.levels.clear();
    return;
  }
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = cc::find_file(*r.files, name, store);
  mo::Model m;
  ge::assets::Image picture;
  bool own = false;
  if (name.ends_with(".bsp")) {
    if (!bytes.empty() && read_box(*r.files, bytes, m, picture))
      take(r, std::move(m), name, std::move(picture), out);
    return;
  }
  if (bytes.empty() || !mo::read_model(bytes, name, &m, &why) || m.frames.empty() ||
      m.vertex_count() == 0 || !rtcw_worn_picture(*r.files, name, m, picture, size_t(skin), &own))
    return;
  std::vector<ge::assets::Image> big;
  if (!own && r.caches != nullptr &&
      gc::cached_skins(r.caches->of_file(name), gc::model_name(name), uint32_t(picture.width),
                       uint32_t(picture.height), &big) &&
      size_t(skin) < big.size())
    picture = std::move(big[size_t(skin)]);
  rtcw_worn_smooth(m);
  std::string painted = name;  // a model in several colours is one for each
  if (skin != 0) painted.insert(name.rfind('.'), "_" + std::to_string(skin));
  take(r, std::move(m), painted, std::move(picture), out);
}

// A weapon kept in parts, joined at the eye.
void RtcwWornThings::read_joined(const ThingsRead& r, const std::string& name, RtcwWornModel& out) {
  cc::OpenedModel joined;
  std::string why;
  if (!gc::held_parts(*r.files, name, joined, why, r.book) || joined.skins.empty()) return;
  if (joined.morph.frames.empty()) return;
  rtcw_worn_smooth(joined.morph);
  take(r, std::move(joined.morph), name + ".eye", std::move(joined.skins[0]), out);
}

void RtcwWornThings::read_glow(const ThingsRead& r, const std::string& name, RtcwWornModel& out) {
  float half = 16;
  std::string material = name;
  const ge::bsp::MaterialBook* book = r.book;
  static const ge::bsp::MaterialBook seen_through =
      ge::bsp::read_materials(std::vector<ge::bsp::ScriptFile>{
          {"scripts/worn.shader",
           "worn/ball\n{\ncull none\nnopicmip\n{\nmap worn/ball_picture.tga\n"
           "blendfunc blend\n}\n}\n"}});
  if (name.ends_with(".sp2")) {  // its first picture, clear about the ball
    std::vector<uint8_t> store;
    std::string why;
    mo::Sprite sprite;
    const std::span<const uint8_t> bytes = cc::find_file(*r.files, name, store);
    if (bytes.empty() || !mo::read_sprite(bytes, name, &sprite, &why) || sprite.frames.empty())
      return;
    std::optional<ge::assets::Image> picture =
        rtcw_worn_clear_picture(*r.files, sprite.frames[0].picture);
    if (!picture) return;
    painted_[ge::bsp::material_key("worn/ball_picture")] = std::move(*picture);
    half = float(sprite.frames[0].width) / 2;
    material = "worn/ball";
    book = &seen_through;
  } else if (book->find(name) == nullptr && !cc::open_picture(*r.files, name)) {
    return;
  }
  mo::Model m;
  mo::Frame& f = m.frames.emplace_back();
  f.positions = {0, half, half, 0, -half, half, 0, -half, -half, 0, half, -half};
  f.min = {0, -half, -half}, f.max = {0, half, half};
  f.radius = half * 1.5f;
  constexpr float kAhead[3] = {1, 0, 0};
  f.packed_normals.assign(4, mo::pack_normal(kAhead));
  m.st = {0, 0, 1, 0, 1, 1, 0, 1};
  m.indices = {0, 1, 2, 0, 2, 3};
  mo::Surface& s = m.surfaces.emplace_back();
  s.name = "glow";
  s.materials = {material};
  s.vertex_count = 4, s.index_count = 6;
  out.lod.levels = {std::move(m)};
  out.look = g3::model_look(*r.scene, *book, theirs_, out.lod, nullptr);
}

// How that game's item of model `name` moves where it lies.
ItemMotion moves_lying(std::string_view name, const RtcwWornModel& of) {
  return item_motion(name, of.has() ? of.lod.levels[0].flags : 0);
}

void RtcwWornThings::read_items(const ThingsRead& r, std::string_view id) {
  constexpr int32_t kMostRows = 256;
  for (const gc::RtcwRelease release : {gc::RtcwRelease::kSingle, gc::RtcwRelease::kMulti})
    for (int32_t row = 1; row < kMostRows; ++row) {
      const gc::RtcwWornItem* item = gc::rtcw_worn_item(gc::rtcw_worn(id, release), row);
      if (item == nullptr || item->model.empty()) continue;
      const auto [at, fresh] = items_.try_emplace({std::string(item->model), item->skin});
      if (!fresh) continue;
      read_model(r, at->first.first, at->second, item->skin);
      at->second.moves = moves_lying(item->model, at->second);
    }
}

// The men worn: `folder` names each in the picture's settings; one of one piece has his model, what
// he carries, and a skin for each side when they are not inside the model.
struct RtcwWornMan {
  std::string_view folder;
  std::string_view body = {}, weapon = {}, weapon_skin = {};
  std::array<std::string_view, kRtcwWornSides> skins = {};
};

namespace {

constexpr auto kMen = std::to_array<RtcwWornMan>({
    {.folder = "q1", .body = "progs/player.mdl"},
    {.folder = "male",
     .body = "players/male/tris.md2",
     .weapon = "players/male/weapon.md2",
     .weapon_skin = "players/male/weapon.pcx",
     .skins = {"players/male/grunt.pcx", "players/male/ctf_r.pcx", "players/male/ctf_b.pcx"}},
    {.folder = "sarge"},
});

// Quake's shirt and trousers in a side's row of the palette.
void dye(mo::Skin& skin, int row) {
  for (uint8_t& texel : skin.indices)
    texel = static_cast<uint8_t>(gc::translate(int(texel), row, row));
}

mo::SkinFile dressed_in(std::string material) {
  mo::SkinFile out;
  out.pairs.push_back({"worn", std::move(material)});
  return out;
}

}  // namespace

void RtcwWornThings::read_whole(const ThingsRead& r, const RtcwWornMan& man) {
  constexpr std::array<std::string_view, kRtcwWornSides> kNamed{"_worn", "_worn_red", "_worn_blue"};
  constexpr std::array<int, kRtcwWornSides> kRows{-1, 4, 13};
  const std::string name(man.body);
  std::vector<uint8_t> store;
  std::string why;
  const std::span<const uint8_t> bytes = cc::find_file(*r.files, name, store);
  mo::Model m;
  if (bytes.empty() || !mo::read_model(bytes, name, &m, &why) || m.frames.empty()) return;
  RtcwWornFigure f;
  f.folder = man.folder;
  std::vector<std::string> names;
  names.reserve(m.frames.size());
  for (const mo::Frame& frame : m.frames) names.push_back(frame.name);
  f.runs = rtcw_worn_runs(names);
  for (size_t side = kRtcwWornSides; side-- > 0;) {  // his own dress last: the model is taken in it
    mo::Model skins;
    if (man.skins[side].empty()) {
      skins.skins.assign(m.skins.begin(), m.skins.begin() + (m.skins.empty() ? 0 : 1));
      if (side != 0 && !skins.skins.empty()) dye(skins.skins[0], kRows[side]);
    } else {
      skins.skin_paths = {std::string(man.skins[side])};
    }
    ge::assets::Image picture;
    // A side's colours are dyed into the game's own skin: a picture of the player's has none.
    bool own = false;
    const bool dyed = side != 0 && man.skins[side].empty();
    const std::string asked = dyed ? std::string() : name;
    if (!rtcw_worn_picture(*r.files, asked, skins, picture, 0, &own)) continue;
    const std::string material = name.substr(0, name.rfind('.')) + std::string(kNamed[side]);
    f.dress[side] = dressed_in(material);
    if (side == 0) {
      std::vector<ge::assets::Image> big;
      if (!own && r.caches != nullptr &&
          gc::cached_skins(r.caches->of_file(name), gc::model_name(name), uint32_t(picture.width),
                           uint32_t(picture.height), &big) &&
          !big.empty())
        picture = std::move(big[0]);
      rtcw_worn_smooth(m);
      RtcwWornModel body;
      take(r, std::move(m), name, std::move(picture), body);
      f.body = std::move(body.lod);
      f.feet = gc::find_rtcw_feet(f.body);
      break;
    }
    for (size_t i = 3; i < picture.rgba.size(); i += 4) picture.rgba[i] = 255;
    painted_[ge::bsp::material_key(material)] = std::move(picture);
    if (man.skins[side].empty()) rtcw_worn_powers(painted_[ge::bsp::material_key(material)]);
    ge::bsp::app::add_entity_material(*r.scene, rtcw_worn_painted(material), theirs_, material);
  }
  if (f.body.levels.empty()) return;
  for (mo::SkinFile& dress : f.dress)
    if (dress.pairs.empty()) dress = f.dress[0];
  const std::string carried(man.weapon);
  const std::span<const uint8_t> gun = cc::find_file(*r.files, carried, store);
  mo::Model held;
  ge::assets::Image paint;
  if (!gun.empty() && mo::read_model(gun, carried, &held, &why) && !held.frames.empty()) {
    held.skins.clear();
    held.skin_paths = {std::string(man.weapon_skin)};
    if (rtcw_worn_picture(*r.files, carried, held, paint)) {
      rtcw_worn_smooth(held);
      RtcwWornModel weapon;
      take(r, std::move(held), carried, std::move(paint), weapon);
      f.weapon = std::move(weapon.lod);
    }
  }
  figures_.push_back(std::move(f));
}

void RtcwWornThings::read_parts(const ThingsRead& r, const RtcwWornMan& man) {
#if SE_BUILT_Q3
  RtcwWornFigure f;
  f.folder = man.folder;
  for (size_t side = kRtcwWornSides; side-- > 0;) {
    cc::Q3FigureFiles files;
    std::string why;
    cc::Q3FigureAsk ask;
    ask.model = f.folder, ask.side = static_cast<cc::Q3Side>(side);
    if (!cc::open_q3_figure(*r.files, ask, files, why)) {
      if (side == 0) return;
      continue;
    }
    for (const auto& [lod, skin] :
         {std::pair(&files.legs, &files.legs_skin), std::pair(&files.torso, &files.torso_skin),
          std::pair(&files.head, &files.head_skin)})
      g3::model_look(*r.scene, *r.book, theirs_, *lod, skin);
    f.dressed[side] = {std::move(files.legs_skin), std::move(files.torso_skin),
                       std::move(files.head_skin)};
    if (side != 0) continue;
    f.legs = std::move(files.legs), f.torso = std::move(files.torso);
    f.feet = gc::find_rtcw_feet(f.legs);
    f.head = std::move(files.head);
    f.table = files.table;
  }
  for (RtcwWornFigure::Dress& dress : f.dressed)
    if (dress.torso.pairs.empty()) dress = f.dressed[0];
  figures_.push_back(std::move(f));
#else
  (void)r, (void)man;
#endif
}

void RtcwWornThings::read_guests(const ThingsRead& r) {
  for (int32_t n = 1; n <= gc::rtcw_guest_count(); ++n) {
    const gc::RtcwGuest& row = gc::rtcw_guest(n);
    if (std::ranges::find(r.models, row.model) == r.models.end()) continue;
    const auto once = [&](std::string_view model, int skin, bool walks = false) {
      if (model.empty()) return;
      const auto [at, fresh] = guests_.try_emplace({std::string(model), skin});
      if (fresh) read_model(r, at->first.first, at->second, skin);
      if (walks && at->second.feet.feet.empty())
        at->second.feet = gc::find_rtcw_feet(at->second.lod);
    };
    once(row.model, row.skin, true);
    for (const gc::RtcwGuestAttack& a : row.attacks) once(a.model, 0);
    for (const std::string_view piece : row.pieces) once(piece, 0);
    once(row.strand, 0);
  }
}

void RtcwWornThings::read_flag_things(const ThingsRead& r) {
#if SE_BUILT_Q2
  const auto read = [&](const char* name) {
    if (const auto at = std::ranges::find(r.models, name); at != r.models.end())
      read_model(r, name, flag_things_[static_cast<int32_t>(at - r.models.begin())]);
  };
  read(gc::kQ2HookFiles.hook);
  for (const gc::Q2TechRow& row : gc::kQ2TechRows) read(row.model);
#else
  (void)r;
#endif
}

const RtcwWornModel* RtcwWornThings::flag_thing(int32_t model) const {
  const auto at = flag_things_.find(model);
  return at == flag_things_.end() || !at->second.has() ? nullptr : &at->second;
}

const RtcwWornModel* RtcwWornThings::guest(int32_t guest) const {
  const gc::RtcwGuest& row = gc::rtcw_guest(guest);
  const auto at = guests_.find({std::string(row.model), row.skin});
  return at == guests_.end() || !at->second.has() ? nullptr : &at->second;
}

const RtcwWornModel* RtcwWornThings::guest_shot(int32_t damage_flags) const {
  const gc::RtcwGuestAttack* sent = gc::rtcw_guest_sender(damage_flags);
  if (sent == nullptr) return nullptr;
  const auto at = guests_.find({std::string(sent->model), 0});
  return at == guests_.end() || !at->second.has() ? nullptr : &at->second;
}

const RtcwWornModel* RtcwWornThings::guest_strand(int32_t guest) const {
  const auto at = guests_.find({std::string(gc::rtcw_guest(guest).strand), 0});
  return at == guests_.end() || !at->second.has() ? nullptr : &at->second;
}

const RtcwWornModel* RtcwWornThings::guest_piece(int32_t guest, int32_t piece) const {
  const std::vector<std::string_view>& all = gc::rtcw_guest(guest).pieces;
  if (piece < 0 || static_cast<size_t>(piece) >= all.size()) return nullptr;
  const auto at = guests_.find({std::string(all[static_cast<size_t>(piece)]), 0});
  return at == guests_.end() || !at->second.has() ? nullptr : &at->second;
}

const RtcwWornFigure* RtcwWornThings::figure(std::string_view folder) const {
  const auto at = std::ranges::find(figures_, folder, &RtcwWornFigure::folder);
  return folder.empty() || at == figures_.end() ? nullptr : &*at;
}

void RtcwWornThings::read(const ThingsRead& level) {
  const ge::bsp::MaterialBook book = rtcw_worn_materials(*level.files, *level.book);
  ThingsRead r = level;
  r.book = &book;
  things_.clear();
  items_.clear();
  guests_.clear();
  flag_things_.clear();
  figures_.clear();
  painted_.clear();
  const auto painted_over = [this](ge::bsp::app::PictureSource under) {
    return [this, under = std::move(under)](std::string_view asked, ge::assets::Image* img) {
      const auto at = painted_.find(ge::bsp::material_key(asked));
      if (at == painted_.end()) return under(asked, img);
      *img = at->second;
      return true;
    };
  };
  source_ = painted_over(*r.pictures);
  theirs_ = painted_over(rtcw_guest_pictures(*r.files, *r.pictures));
  for (const RtcwWornMan& man : kMen) man.body.empty() ? read_parts(r, man) : read_whole(r, man);
  read_guests(r);
  read_flag_things(r);
  for (const std::string_view id : rtcw_worn_games()) {
    // Any of a game's view models tells that its packs are open.
    const std::span<const RtcwWornLook> looks = rtcw_worn_looks(id);
    const bool open = std::ranges::any_of(looks, [&](const RtcwWornLook& look) {
      std::vector<uint8_t> store;
      return !cc::find_file(*r.files, look.view, store).empty();
    });
    if (!open) continue;
    read_items(r, id);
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
      t.bare = t.view;
      if (!t.bare.has() || !rtcw_worn_bare(t.bare.lod.levels[0]))
        t.bare = {};
      else  // kept on the GPU by itself: the view's own is there with its flash
        t.bare.look = g3::model_look(
            *r.scene, rtcw_worn_painted(t.bare.lod.levels[0].surfaces[0].materials[0]), theirs_,
            t.bare.lod, nullptr);
      std::ranges::copy(look.light, std::begin(t.fires.light));
      t.fires.steady = look.steady || look.line == RtcwWornLine::kBeam;
      t.fires.reach = look.reach;
      RtcwWornModel held;
      read_model(r, look.held, held);
      if (!held.has()) continue;
      t.lies = held;
      t.lies.moves = moves_lying(look.held, held);
      for (mo::Model& m : held.lod.levels) rtcw_worn_grip(m, !look.parts);
      t.held.gun = std::move(held.lod);
      t.held.gun_path = look.held;
      if (!look.parts) continue;
      // Its parts beside it, as this game hangs its own.
      const std::string stem = look.held.substr(0, look.held.rfind('.'));
      std::string why;
      if (!g3::open_lod_model(finder(r), stem + "_barrel.md3", t.held.barrel, why))
        t.held.barrel.levels.clear();
      RtcwWornModel barrel;  // for its materials
      read_model(r, stem + "_barrel.md3", barrel);
      if (!g3::open_lod_model(finder(r), stem + "_flash.md3", t.held.flash, why))
        t.held.flash.levels.clear();
      t.fires.flashes = !t.held.flash.levels.empty();
      read_model(r, stem + "_flash.md3", t.flash);
    }
  }
}

void RtcwWornThings::done() {
  painted_.clear();
  source_ = theirs_ = nullptr;
}

const RtcwWornThing* RtcwWornThings::find(const gc::RtcwWorn* worn, int32_t weapon) const {
  if (worn == nullptr || things_.empty()) return nullptr;
  const RtcwWornLook* look = rtcw_worn_look(worn, weapon);
  if (look == nullptr) return nullptr;
  const auto at = std::ranges::find(things_, look, &RtcwWornThing::look);
  return at == things_.end() ? nullptr : &*at;
}

const RtcwWornModel* RtcwWornThings::item(const gc::RtcwWorn* worn, int32_t row) const {
  const gc::RtcwWornItem* is = gc::rtcw_worn_item(worn, row);
  if (is == nullptr || things_.empty()) return nullptr;
  if (!is->model.empty()) {
    const auto at = items_.find({std::string(is->model), is->skin});
    return at == items_.end() || !at->second.has() ? nullptr : &at->second;
  }
  if (is->gift != gc::RtcwWornGift::kWeapon) return nullptr;
  const RtcwWornThing* arm = find(worn, gc::rtcw_worn_item_weapon(worn, row));
  return arm == nullptr || !arm->lies.has() ? nullptr : &arm->lies;
}

}  // namespace shooters_edge::client
