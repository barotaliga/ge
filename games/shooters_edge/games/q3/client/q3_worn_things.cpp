// Another game's weapons in Quake III Arena's window: their models read (q3_worn_things.hpp).
//
// ge:summary Another game's weapons' models read as one surface each, and found by the slot
// ge:keywords q3 remix item-box health-box ammo-box sv_wear worn-things mdl md2 one-surface
// ge:keywords palette-skin smooth-normals
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/games/q3/client/q3_worn_things.hpp"

#include <algorithm>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "assets/image.hpp"
#include "bsp/map.hpp"
#include "bsp/material.hpp"
#include "bsp/read.hpp"
#include "core/output.hpp"
#include "morph/read.hpp"
#include "morph/smooth.hpp"
#include "shooters_edge/app/classic_models.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/models.hpp"
#include "shooters_edge/classic/figure_bones.hpp"
#include "shooters_edge/classic/held_parts.hpp"
#include "shooters_edge/client/effects/power_shells.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/item_motion.hpp"
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/games/q3/client/q3_own_items.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace shooters_edge::client {
namespace {

namespace cc = ge::classic::content;
namespace mo = ge::morph;

// The model's picture `which` (its first when it has fewer): inside it through the game's palette,
// or the file it names.
bool picture_of(const ThingsRead& r, const mo::Model& m, int which, ge::assets::Image& out) {
  if (!m.skins.empty()) {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> palette = cc::game_palette(*r.files, store, cc::q1_profile());
    const mo::Skin& skin =
        m.skins[which >= 0 && size_t(which) < m.skins.size() ? size_t(which) : 0];
    if (palette.size() < 768 || skin.width <= 0 || skin.height <= 0 ||
        skin.indices.size() < size_t(skin.width) * size_t(skin.height))
      return false;
    out.width = skin.width, out.height = skin.height;
    out.rgba.resize(size_t(skin.width) * size_t(skin.height) * 4);
    for (size_t i = 0; i < skin.indices.size() && i * 4 < out.rgba.size(); ++i) {
      const size_t at = size_t(skin.indices[i]) * 3;
      out.rgba[i * 4] = palette[at];
      out.rgba[i * 4 + 1] = palette[at + 1];
      out.rgba[i * 4 + 2] = palette[at + 2];
      out.rgba[i * 4 + 3] = 255;
    }
    return true;
  }
  if (m.skin_paths.empty()) return false;
  const size_t at = which >= 0 && size_t(which) < m.skin_paths.size() ? size_t(which) : 0;
  std::optional<ge::assets::Image> img = cc::open_picture(*r.files, m.skin_paths[at]);
  if (!img) return false;
  out = std::move(*img);
  return true;
}

// The first family's items that are small maps (a health box, an ammunition box): the map's faces
// as a model of one frame, stood on its middle as this game's items are, and its picture painted
// from its textures' enhanced copies where its game's cache has them all.
bool read_box(const ThingsRead& r, const std::string& name, std::span<const uint8_t> bytes,
              mo::Model& out, ge::assets::Image& picture) {
  ge::bsp::Map map;
  std::string why;
  std::vector<uint8_t> store;
  const std::span<const uint8_t> palette = cc::game_palette(*r.files, store, cc::q1_profile());
  if (palette.size() < 768 || !ge::bsp::read_bsp(bytes, &map, &why)) return false;
  ge::render::MorphModel box = models::morph_from_brush(map, palette);
  if (box.vertex_count() == 0) return false;
  // Back from the engine's frame (x, z, y in metres) to the map's.
  mo::Frame& f = out.frames.emplace_back();
  f.min.fill(1e9f), f.max.fill(-1e9f);
  f.positions.resize(box.positions[0].size());
  f.packed_normals.resize(box.vertex_count());
  for (size_t v = 0; v < f.packed_normals.size(); ++v) {
    const float* n = &box.normals[0][v * 3];
    const float normal[3] = {n[0], n[2], n[1]};
    f.packed_normals[v] = mo::pack_normal(normal);
    for (size_t c = 0; c < 3; ++c) {
      const size_t from = c == 0 ? 0 : 3 - c;
      const float at = float(box.positions[0][v * 3 + from] / ge::bsp::kUnitM);
      f.positions[v * 3 + c] = at;
      f.min[c] = std::min(f.min[c], at);
      f.max[c] = std::max(f.max[c], at);
    }
  }
  for (size_t c = 0; c < 2; ++c) {
    const float middle = (f.min[c] + f.max[c]) / 2;
    for (size_t v = 0; v < f.packed_normals.size(); ++v) f.positions[v * 3 + c] -= middle;
    f.min[c] -= middle, f.max[c] -= middle;
  }
  for (size_t t = 0; t + 2 < box.indices.size(); t += 3)
    out.indices.insert(out.indices.end(), {box.indices[t], box.indices[t + 2], box.indices[t + 1]});
  out.st = std::move(box.uv);
  const auto enhanced = [&](const std::string& texture, uint32_t w, uint32_t h,
                            std::vector<uint8_t>* colour, std::vector<uint8_t>*) {
    return ge::classic::cached_texture(r.caches->of_file(name), texture, w, h, colour);
  };
  models::BrushSkinMaps maps;
  if (r.caches != nullptr &&
      models::enhanced_brush_skin(models::brush_skin(map), enhanced, &maps)) {
    picture = std::move(maps.colour);
  } else {
    picture.width = int(box.skin.width), picture.height = int(box.skin.height);
    picture.rgba = std::move(box.skin.rgba);
  }
  for (size_t i = 3; i < picture.rgba.size(); i += 4) picture.rgba[i] = 255;
  return true;
}

// Every frame's smooth normals, packed as the third family's.
void pack_normals(mo::Model& m) {
  for (mo::Frame& f : m.frames) {
    const std::vector<float> normals = mo::frame_normals(m, f);
    f.packed_normals.resize(m.vertex_count());
    for (size_t v = 0; v < f.packed_normals.size() && v * 3 + 2 < normals.size(); ++v)
      f.packed_normals[v] = mo::pack_normal(&normals[v * 3]);
  }
}

// The model at `name` read with its picture `which` (`picture_file`: the one a model naming none is
// painted with), enhanced where its own game's cache has it, its normals packed.
bool read_painted(const ThingsRead& r, const std::string& name, std::span<const uint8_t> bytes,
                  int which, const std::string& picture_file, mo::Model& m,
                  ge::assets::Image& picture) {
  std::string why;
  if (!mo::read_model(bytes, name, &m, &why) || m.frames.empty() || m.vertex_count() == 0)
    return false;
  if (m.skins.empty() && m.skin_paths.empty() && !picture_file.empty())
    m.skin_paths = {picture_file};
  if (!picture_of(r, m, which, picture)) return false;
  if (r.caches != nullptr) {
    std::vector<ge::assets::Image> big;
    if (ge::classic::cached_skins(r.caches->of_file(name), ge::classic::model_name(name),
                                  uint32_t(picture.width), uint32_t(picture.height), &big)) {
      picture = std::move(big[which >= 0 && size_t(which) < big.size() ? size_t(which) : 0]);
      for (size_t i = 3; i < picture.rgba.size(); i += 4) picture.rgba[i] = 255;
    }
  }
  pack_normals(m);
  return true;
}

// `m` drawn as one surface with `picture`, its material `material` (a material's name ends at its
// first dot), lit by its frames' own normals.
void one_surface(const ThingsRead& r, mo::Model m, const std::string& material,
                 const ge::assets::Image& picture, Q3Thing& out) {
  mo::Surface whole;
  whole.name = "skin";
  whole.materials = {material};
  whole.vertex_count = m.vertex_count();
  whole.index_count = uint32_t(m.indices.size());
  m.surfaces = {whole};
  const std::string key = ge::bsp::material_key(material);
  const ge::bsp::app::PictureSource own = [&](std::string_view asked, ge::assets::Image* img) {
    if (ge::bsp::material_key(asked) == key) {
      *img = picture;
      return true;
    }
    return (*r.pictures)(asked, img);
  };
  out.model.levels.clear();
  out.model.levels.push_back(std::move(m));
  out.look = ge::classic::app::q3_model_look(*r.scene, *r.book, own, out.model, nullptr);
}

// The compressed third family (Return to Castle Wolfenstein's): its surfaces joined under one
// picture (classic/held_parts.hpp), the weapon's hands and pieces with it when it is drawn at the
// eye. `book` is that game's materials, read once.
bool read_compressed(const ThingsRead& r, const std::string& name, bool at_eye,
                     std::optional<cc::MaterialSet>& book, Q3Thing& out) {
  if (!book) book = cc::open_materials(*r.files, ge::classic::joined_material_options(name));
  cc::OpenedModel joined;
  std::string why;
  if (at_eye) {
    if (!ge::classic::held_parts(*r.files, name, joined, why, &book->book)) return false;
  } else {
    std::vector<uint8_t> store;
    const std::span<const uint8_t> bytes = cc::find_file(*r.files, name, store);
    mo::Model m;
    if (bytes.empty() || !mo::read_model(bytes, name, &m, &why)) return false;
    const ge::classic::JoinedPart part{&m, nullptr, {0}, {mo::TagPose{}}};
    const std::string frame[] = {"joined"};
    if (!ge::classic::join_parts(*r.files, {&part, 1}, frame, joined, why, &book->book))
      return false;
  }
  if (joined.skins.empty() || joined.skins[0].width <= 0) return false;
  pack_normals(joined.morph);
  one_surface(r, std::move(joined.morph),
              name.substr(0, name.rfind('.')) + (at_eye ? "_joined_eye" : "_joined"),
              joined.skins[0], out);
  return true;
}

bool compressed(std::string_view name) { return name.ends_with(".mdc"); }

// What our weapon `name` throws, by its own name; "" for one whose shot has no body. The mine
// launcher has no numbers of ours: only a pack's own gun looks like it.
std::string_view own_missile(std::string_view name) {
  if (const ge::classic::OwnArm* arm = ge::classic::own_arm(name)) return arm->missile;
  return name == "mine_launcher" ? "shot_mine" : "";
}

}  // namespace

bool q3_read_any_thing(const ThingsRead& r, const std::string& name, Q3Thing& out, int skin,
                       const std::string& picture_file, ge::assets::Image* painted) {
  if (name.empty() || name == "-") return false;
  if (name.ends_with(".md3")) return q3_read_thing(r, name, out);
  if (name.ends_with('/')) {  // a figure's folder: its body on bones, in the skin `picture_file`
    cc::OpenedModel baked;
    std::string error;
    if (!ge::classic::figure_bones(*r.files, name, picture_file, baked, error)) {
      if (!error.empty()) ge::core::output::status("shooters_edge: " + error);
      return false;
    }
    pack_normals(baked.morph);
    one_surface(r, std::move(baked.morph), name + "baked", baked.skins[0], out);
    return true;
  }
  if (compressed(name)) {
    std::optional<cc::MaterialSet> book;
    return read_compressed(r, name, false, book, out);
  }
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = cc::find_file(*r.files, name, store);
  if (bytes.empty()) return false;
  mo::Model m;
  ge::assets::Image picture;
  if (!(name.ends_with(".bsp") ? read_box(r, name, bytes, m, picture)
                               : read_painted(r, name, bytes, skin, picture_file, m, picture)))
    return false;
  // The material is named for the model and its picture alone.
  one_surface(r, std::move(m),
              name.substr(0, name.rfind('.')) + "_skin" + (skin > 0 ? std::to_string(skin) : ""),
              picture, out);
  if (painted != nullptr) *painted = std::move(picture);
  return true;
}

namespace {

// `look` moves as the item the model `name` is does in its own game: Quake's turn where the model
// file says so, Quake II's where its rules turn them, and all of Quake II's glow.
void moves_as_own(Q3WornLook& look, std::string_view name) {
  look.own_motion = true;
  const std::vector<ge::morph::Model>& levels = look.thing.model.levels;
  const ItemMotion moves = item_motion(name, levels.empty() ? 0 : levels[0].flags);
  look.turns = moves.turns();
  look.glows = moves.glows;
}

}  // namespace

std::array<float, 3> q3_front_of(const ge::morph::Model& model) {
  constexpr float kFrontShare = 0.04f;  // of the model's length: how deep its front goes
  std::array<double, 3> sum{};
  int count = 0;
  if (!model.frames.empty()) {
    const std::vector<float>& p = model.frames[0].positions;
    float back = 0, front = 0;
    for (size_t v = 0; v + 2 < p.size(); v += 3) {
      back = v == 0 ? p[v] : std::min(back, p[v]);
      front = v == 0 ? p[v] : std::max(front, p[v]);
    }
    const float least = front - (front - back) * kFrontShare;
    for (size_t v = 0; v + 2 < p.size(); v += 3) {
      if (p[v] < least) continue;
      for (size_t k = 0; k < 3; ++k) sum[k] += static_cast<double>(p[v + k]);
      ++count;
    }
  }
  std::array<float, 3> at{};
  for (size_t k = 0; k < 3 && count > 0; ++k) at[k] = static_cast<float>(sum[k] / count);
  return at;
}

std::vector<Q3WornSet> q3_read_worn(const ThingsRead& r) {
  std::vector<Q3WornSet> sets;
  std::optional<cc::MaterialSet> book;  // the compressed models' game's
  const auto read_any = [&](std::string_view name, bool at_eye, Q3Thing& out, int skin = 0) {
    return compressed(name) ? read_compressed(r, std::string(name), at_eye, book, out)
                            : q3_read_any_thing(r, std::string(name), out, skin);
  };
  for (const std::string_view id : {std::string_view("q1"), std::string_view("q2"),
                                    std::string_view("rtcw"), ge::classic::kOwnThings}) {
    const server::Q3Wear* wear = server::q3_wear(id);
    if (wear == nullptr) continue;
    Q3WornSet set;
    set.wear = wear;
    bool any = false;
    for (size_t w = 0; w < set.arms.size(); ++w) {
      const profiles::WeaponRow* row = w < std::size(wear->arm) ? wear->arm[w] : nullptr;
      Q3WornArm& arm = set.arms[w];
      // One of ours: the window's own hand holds it before the eye (client/held/own_held.hpp). What
      // it throws is ours too; one that throws light has no model, and the slot's own light flies.
      if (!wear->own[w].empty()) {
        arm.has_held = q3_read_own_thing(r, wear->own[w], Q3OwnPlace::held, arm.held);
        arm.gripped = true;
        const std::string_view thrown = own_missile(wear->own[w]);
        arm.has_missile =
            !thrown.empty() && q3_read_own_thing(r, thrown, Q3OwnPlace::shot, arm.missile);
        any = any || arm.has_held;
        continue;
      }
      if (row == nullptr) continue;
      arm.has_view = read_any(row->view, true, arm.view);
      if (arm.has_view) arm.tip = q3_front_of(arm.view.model.levels[0]);
      arm.has_held = read_any(row->pickup, false, arm.held);
      arm.has_missile = read_any(row->missile, false, arm.missile);
      any = any || arm.has_view || arm.has_held || arm.has_missile;
    }
    if (wear->items != nullptr) {
      const std::span<const ge::classic::Q3Item> table = ge::classic::q3_items(true);
      set.items.resize(table.size());
      for (size_t row = 1; row < table.size(); ++row) {
        const ge::classic::Q3Item& own = table[row];
        Q3WornLook& look = set.items[row];
        // A weapon lies on the map as its slot's worn weapon does.
        if (own.kind == ge::classic::kQ3ItemWeapon && own.tag > 0 &&
            own.tag < ge::classic::kQ3TeamArenaWeaponCount &&
            (!wear->own[size_t(own.tag)].empty() ||
             (own.tag < ge::classic::kQ3WeaponCount && wear->arm[size_t(own.tag)] != nullptr))) {
          const std::string_view ours = wear->own[size_t(own.tag)];
          look.has = ours.empty() ? read_any(wear->arm[size_t(own.tag)]->pickup, false, look.thing)
                                  : q3_read_own_thing(r, ours, Q3OwnPlace::weapon, look.thing);
          look.lift = wear->items->weapon_lift;
          if (ours.empty()) moves_as_own(look, wear->arm[size_t(own.tag)]->pickup);
          any = any || look.has;
          continue;
        }
        const ge::classic::Q3WornItem* it = ge::classic::q3_worn_item(wear->items, own.class_name);
        if (it == nullptr) continue;
        look.has = wear->id == ge::classic::kOwnThings
                       ? q3_read_own_thing(r, it->model, Q3OwnPlace::item, look.thing)
                       : read_any(it->model, false, look.thing, it->skin);
        look.lift = it->lift;
        if (wear->id != ge::classic::kOwnThings) moves_as_own(look, it->model);
        any = any || look.has;
      }
    }
    if (any) sets.push_back(std::move(set));
  }
  return sets;
}

const Q3WornArm* q3_worn_arm(const std::vector<Q3WornSet>& sets, const server::Q3Wear* wear,
                             int32_t weapon) {
  if (wear == nullptr || weapon <= ge::classic::kQ3WeaponNone ||
      weapon >= ge::classic::kQ3TeamArenaWeaponCount ||
      (wear->own[size_t(weapon)].empty() &&
       (weapon >= ge::classic::kQ3WeaponCount || wear->arm[size_t(weapon)] == nullptr)))
    return nullptr;
  for (const Q3WornSet& s : sets)
    if (s.wear == wear) return &s.arms[size_t(weapon)];
  return nullptr;
}

const Q3WornLook* q3_worn_look(const std::vector<Q3WornSet>& sets, const server::Q3Wear* wear,
                               int32_t row) {
  if (wear == nullptr || row <= 0) return nullptr;
  for (const Q3WornSet& s : sets)
    if (s.wear == wear)
      return size_t(row) < s.items.size() && s.items[size_t(row)].has ? &s.items[size_t(row)]
                                                                      : nullptr;
  return nullptr;
}

}  // namespace shooters_edge::client
