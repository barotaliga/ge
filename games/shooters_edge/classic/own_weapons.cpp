// Our own weapons and ammunition boxes read from their built .glb (own_weapons.hpp).
// voice: agent (a model file's faults: whoever builds the models reads them in the log and the
// tests; a player only sees the game's own models drawn instead)
//
// ge:summary Our weapons and boxes read, turned to the game's frame, stood on the floor, carried
// ge:keywords own-weapons forge items make_own_weapons own_weapon_model floor-weapon ammo-box
// ge:keywords carried
// ge:keywords weld source_vertex hard-edge
// ge:skill classic original-assets
// ge:test tests/classic_own_weapons_test.cpp
#include "shooters_edge/classic/own_weapons.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <memory>
#include <mutex>
#include <span>
#include <system_error>
#include <utility>
#include <vector>

#include "assets/gltf.hpp"
#include "shooters_edge/games/q2/defs/q2_hook.hpp"

namespace ge::classic {

namespace mo = ge::morph;

namespace {

constexpr uint32_t kTurns = 8;  // a model file's flag: the item turns where it lies

// The pickups and boxes by the path the server lists, and ours for each.
struct Row {
  std::string_view path, item;
};
constexpr Row kFloor[] = {
    {"progs/g_shot.mdl", "double_shotgun"},   {"progs/g_nail.mdl", "nailgun"},
    {"progs/g_nail2.mdl", "heavy_nailgun"},   {"progs/g_rock.mdl", "grenade_launcher"},
    {"progs/g_rock2.mdl", "rocket_launcher"}, {"progs/g_light.mdl", "lightning_gun"},
    {"progs/g_laserg.mdl", "ricochet_gun"},   {"progs/g_hammer.mdl", "power_saw"},
    {"progs/g_prox.mdl", "mine_launcher"},
};
// Quake II's, placed 15 over the floor by their middle: a weapon hovers there (the server turns
// it), a box lies on the floor.
constexpr Row kFloor2[] = {
    {"models/weapons/g_shotg/tris.md2", "shotgun"},
    {"models/weapons/g_shotg2/tris.md2", "double_shotgun"},
    {"models/weapons/g_launch/tris.md2", "grenade_launcher"},
    {"models/weapons/g_rocket/tris.md2", "rocket_launcher"},
    {"models/weapons/g_machn/tris.md2", "machine_gun"},
    {"models/weapons/g_chain/tris.md2", "minigun"},
    {"models/weapons/g_hyperb/tris.md2", "plasma_rifle"},
    {"models/weapons/g_rail/tris.md2", "railgun"},
    {"models/weapons/g_bfg/tris.md2", "room_clearer"},
    {"models/weapons/g_boom/tris.md2", "ricochet_gun"},
    {"models/weapons/g_shotx/tris.md2", "pulse_cannon"},
    {"models/weapons/g_chainf/tris.md2", "power_saw"},
    {"models/weapons/g_etf_rifle/tris.md2", "nailgun"},
    {"models/weapons/g_plaunch/tris.md2", "mine_launcher"},
    {"models/weapons/g_beamer/tris.md2", "lightning_gun"},
    {"models/weapons/g_dist/tris.md2", "pulse_cannon"},
};
constexpr Row kBoxes2[] = {
    {"models/items/ammo/shells/medium/tris.md2", "shells_small"},
    {"models/items/ammo/rockets/medium/tris.md2", "rockets_small"},
    {"models/items/ammo/bullets/medium/tris.md2", "bullets_small"},
    {"models/items/ammo/cells/medium/tris.md2", "cells_small"},
    {"models/items/ammo/slugs/medium/tris.md2", "slugs_small"},
    {"models/items/ammo/grenades/medium/tris.md2", "bombs_small"},
    {"models/objects/ammo/tris.md2", "pulses_small"},
    {"models/ammo/am_disr/tris.md2", "pulses_small"},
    {"models/ammo/am_flechette/tris.md2", "nails_small"},
    {"models/ammo/am_prox/tris.md2", "mines_small"},
    {"models/ammo/am_tesl/tris.md2", "charges_small"},
    {"models/weapons/g_trap/tris.md2", "charges_small"},
};
// What a player of Quake II carries, by the name its server lists (a file in his figure's folder).
constexpr Row kCarried2[] = {
    {"#w_blaster.md2", "pistol"},
    {"#w_shotgun.md2", "shotgun"},
    {"#w_sshotgun.md2", "double_shotgun"},
    {"#w_machinegun.md2", "machine_gun"},
    {"#w_chaingun.md2", "minigun"},
    {"#w_glauncher.md2", "grenade_launcher"},
    {"#w_rlauncher.md2", "rocket_launcher"},
    {"#w_hyperblaster.md2", "plasma_rifle"},
    {"#w_railgun.md2", "railgun"},
    {"#w_bfg.md2", "room_clearer"},
    {"#w_ripper.md2", "ricochet_gun"},
    {"#w_phalanx.md2", "pulse_cannon"},
    {"#w_etfrifle.md2", "nailgun"},
    {"#w_plasma.md2", "lightning_gun"},
    {"#w_plauncher.md2", "mine_launcher"},
    {"#w_disrupt.md2", "pulse_cannon"},
    {"#w_chainfist.md2", "power_saw"},
    {"#w_grapple.md2", "grapple"},
};
constexpr float kPlacedOver = 15;
constexpr Row kBoxes[] = {
    {"maps/b_shell0.bsp", "shells_small"},   {"maps/b_shell1.bsp", "shells_large"},
    {"maps/b_nail0.bsp", "nails_small"},     {"maps/b_nail1.bsp", "nails_large"},
    {"maps/b_rock0.bsp", "rockets_small"},   {"maps/b_rock1.bsp", "rockets_large"},
    {"maps/b_batt0.bsp", "cells_small"},     {"maps/b_batt1.bsp", "cells_large"},
    {"maps/b_lnail0.bsp", "brands_small"},   {"maps/b_lnail1.bsp", "brands_large"},
    {"maps/b_mrock0.bsp", "clusters_small"}, {"maps/b_mrock1.bsp", "clusters_large"},
    {"maps/b_plas0.bsp", "pulses_small"},    {"maps/b_plas1.bsp", "pulses_large"},
};
constexpr Row kCarried[] = {
    {"progs/w_shot.mdl", "shotgun"},          {"progs/w_shot2.mdl", "double_shotgun"},
    {"progs/w_nail.mdl", "nailgun"},          {"progs/w_nail2.mdl", "heavy_nailgun"},
    {"progs/w_rock.mdl", "grenade_launcher"}, {"progs/w_rock2.mdl", "rocket_launcher"},
    {"progs/w_light.mdl", "lightning_gun"},   {"progs/w_axe.mdl", "axe"},
};
// What flies.
constexpr Row kShots[] = {
    {"progs/missile.mdl", "shot_rocket"},
    {"progs/grenade.mdl", "shot_bomb"},
    {"progs/spike.mdl", "shot_nail"},
    {"progs/s_spike.mdl", "shot_spike"},
    {"models/objects/rocket/tris.md2", "shot_rocket"},
    {"models/objects/grenade/tris.md2", "shot_bomb"},
    {"models/objects/grenade2/tris.md2", "shot_grenade"},
    {kQ2HookFiles.hook, "shot_hook"},  // the grapple's, whichever game it is thrown in
    {kQ2HookFiles.cable, "shot_links"},
    {"progs/lspike.mdl", "shot_spike"},  // the second kinds of Dissolution of Eternity's
    {"progs/mervup.mdl", "shot_bomb"},
    {"progs/rockup.mdl", "shot_rocket"},
    {"progs/proxbomb.mdl", "shot_mine"},
    {"models/weapons/g_prox/tris.md2", "shot_mine"},
    {"models/weapons/z_trap/tris.md2", "shot_charge"},
    {"models/weapons/g_tesla/tris.md2", "shot_charge"},
};
constexpr float kBoxCorner = 16;  // from a box's origin, its corner, to its middle

// Where a gun of the forge style is held, its builder's metres: the middle of the grip under the
// receiver (content/models/forge.py's `grip`), and the height only grips and guards hang below.
constexpr double kGripBack = 0.054, kGripDown = 0.070, kUnder = -0.028;

void bound(mo::Frame& f) {
  f.min = {1e30f, 1e30f, 1e30f};
  f.max = {-1e30f, -1e30f, -1e30f};
  for (size_t i = 0; i < f.positions.size(); i++) {
    f.min[i % 3] = std::min(f.min[i % 3], f.positions[i]);
    f.max[i % 3] = std::max(f.max[i % 3], f.positions[i]);
  }
}

void shift(mo::Model& m, float x, float y, float z) {
  std::vector<float>& p = m.frames[0].positions;
  for (size_t v = 0; v + 2 < p.size(); v += 3) {
    p[v] += x;
    p[v + 1] += y;
    p[v + 2] += z;
  }
  bound(m.frames[0]);
}

// One mesh as a still model, `units` a metre: the engine's (x, y, z) with the muzzle along -z to
// the classic files' (-z, x, y). That mirrors, so each triangle's corners turn round. The vertices
// that share a place AND a normal are one source vertex: the light runs over the picture's cuts and
// still breaks at a hard edge.
mo::Model still(const assets::Mesh& mesh, double units) {
  mo::Model m;
  mo::Frame f;
  f.name = "rest";
  std::map<std::array<float, 6>, int> at;
  for (size_t v = 0; v < mesh.vertex_count(); v++) {
    const float* p = &mesh.positions[v * 3];
    const float* n = &mesh.normals[v * 3];
    f.positions.push_back(static_cast<float>(-p[2] * units));
    f.positions.push_back(static_cast<float>(p[0] * units));
    f.positions.push_back(static_cast<float>(p[1] * units));
    std::array<float, 6> key{p[0], p[1], p[2]};
    for (size_t c = 0; c < 3; c++) key[3 + c] = std::round(n[c] * 32);
    m.source_vertex.push_back(at.try_emplace(key, static_cast<int>(at.size())).first->second);
  }
  m.st = mesh.uv;
  for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
    m.indices.insert(m.indices.end(), {mesh.indices[i], mesh.indices[i + 2], mesh.indices[i + 1]});
  bound(f);
  m.frames.push_back(std::move(f));
  return m;
}

// Which texels some triangle on the set's last sheet reads, a texel round each one's box included.
std::vector<uint8_t> read_texels(const OwnWeapons& items) {
  const assets::Image& picture = items.sheets.back().picture.whole.image;
  const int w = picture.width, h = picture.height;
  std::vector<uint8_t> used(size_t(w) * size_t(h), 0);
  for (const auto& [name, thing] : items.things) {
    if (thing.sheet + 1 != items.sheets.size()) continue;
    const mo::Model& m = thing.model;
    for (size_t t = 0; t + 2 < m.indices.size(); t += 3) {
      float lo[2] = {1, 1}, hi[2] = {0, 0};
      for (size_t k = 0; k < 3; k++)
        for (size_t c = 0; c < 2; c++) {
          const float at = m.st[size_t(m.indices[t + k]) * 2 + c];
          lo[c] = std::min(lo[c], at);
          hi[c] = std::max(hi[c], at);
        }
      const int x0 = std::max(0, int(lo[0] * float(w)) - 1);
      const int x1 = std::min(w - 1, int(hi[0] * float(w)) + 1);
      const int y0 = std::max(0, int(lo[1] * float(h)) - 1);
      const int y1 = std::min(h - 1, int(hi[1] * float(h)) + 1);
      for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) used[size_t(y) * size_t(w) + size_t(x)] = 1;
    }
  }
  return used;
}

// The picture's relief, occlusion, roughness, metal and light, as the builder's bake has them.
void take_material(const assets::Model& model, const assets::Material& worn, OwnSheet* out) {
  const auto picture = [&](int32_t at) {
    return at >= 0 && size_t(at) < model.images.size() ? model.images[size_t(at)] : assets::Image{};
  };
  out->normal = picture(worn.normal);
  out->surface = picture(worn.surface);
  out->emissive = picture(worn.glow);
  std::copy_n(worn.glow_rgb, 3, out->emissive_rgb);
  out->rough = worn.rough;
  out->metal = worn.metal;
  std::vector<uint8_t>& s = out->surface.rgba;
  for (size_t i = 0; i + 3 < s.size(); i += 4) {
    if (!worn.occlusion) s[i] = 255;
    s[i + 1] = uint8_t(std::lround(float(s[i + 1]) * std::min(worn.rough, 1.0f)));
    s[i + 2] = uint8_t(std::lround(float(s[i + 2]) * std::min(worn.metal, 1.0f)));
  }
}

double units_of(std::string_view name) {
  if (name.ends_with("_small") || name.ends_with("_large")) return kOwnBoxUnitsAMetre;
  return name.starts_with("shot_") ? kOwnShotUnitsAMetre : kOwnUnitsAMetre;
}

std::string file_path(std::string_view file) {
  std::error_code ec;
  for (const std::string& dir :
       {std::string("games/shooters_edge/content/models"), std::string(SE_MODELS_DIR)}) {
    std::string path = dir + "/" + std::string(file);
    if (std::filesystem::is_regular_file(path, ec)) return path;
  }
  return "";
}

// `files` added to `items`, in their order; `fault` says which one does not read and why.
void read_files(std::span<const OwnWeaponFile> files, OwnWeapons* items, std::string* fault) {
  assets::LoadOptions keep;
  keep.keep_textures = true;
  for (const OwnWeaponFile& file : files) {
    const std::string path = file_path(file.path);
    if (path.empty()) {
      *fault = "content/models/" + std::string(file.path) + " is not there";
    } else if (const assets::LoadResult read = assets::load_gltf_file(path, keep); !read.ok) {
      *fault = path + ": " + read.error;
    } else {
      add_own_weapons(read.model, file.names, items, fault);
    }
    if (!fault->empty()) return;
  }
}

const mo::Model* item(const OwnWeapons& items, std::span<const Row> rows, std::string_view path,
                      size_t& sheet) {
  for (const Row& r : rows)
    if (r.path == path)
      if (const auto it = items.things.find(r.item); it != items.things.end()) {
        sheet = it->second.sheet;
        return &it->second.model;
      }
  return nullptr;
}

}  // namespace

bool add_own_weapons(const assets::Model& model, std::span<const std::string_view> names,
                     OwnWeapons* out, std::string* error) {
  const auto fail = [&](const std::string& why) {
    *error = "our own weapons and boxes: " + why;
    return false;
  };
  if (model.materials.empty() || model.materials[0].texture < 0)
    return fail("no picture in the file; next: export it with its base colour texture embedded");
  const assets::Material& worn = model.materials[0];
  OwnSheet& sheet = out->sheets.emplace_back();
  OwnPicture& whole = sheet.picture.whole;
  whole.image = model.images[size_t(worn.texture)];
  const assets::Image& picture = whole.image;
  const size_t n = size_t(picture.width) * size_t(picture.height);
  whole.marks.assign(n, kOwnPlain);
  if (worn.glow >= 0) {
    const assets::Image& lit = model.images[size_t(worn.glow)];
    if (lit.width != picture.width || lit.height != picture.height)
      return fail("the glow picture is not the colour's size; next: bake both at one size");
    for (size_t i = 0; i < n; i++)
      if (std::max({lit.rgba[i * 4], lit.rgba[i * 4 + 1], lit.rgba[i * 4 + 2]}) >= 128)
        whole.marks[i] = kOwnGlow;
  }
  take_material(model, worn, &sheet);
  for (const std::string_view asked : names) {
    const std::string name(asked);
    const auto mesh = std::find_if(model.meshes.begin(), model.meshes.end(),
                                   [&](const assets::Mesh& m) { return m.name == name; });
    if (mesh == model.meshes.end())
      return fail("no mesh named " + name + "; next: lay it in its file's build.py");
    if (mesh->uv.size() != size_t(mesh->vertex_count()) * 2)
      return fail(name + " has no texture coordinates; next: unwrap it with the rest");
    out->things.insert_or_assign(name,
                                 OwnThing{still(*mesh, units_of(name)), out->sheets.size() - 1});
  }
  sheet.picture.smaller = smaller_pictures(whole, read_texels(*out));
  // One packing at one density a sheet: any model of it tells how fine it is.
  const std::string_view first = names.front();
  sheet.texels_a_metre =
      texels_over(out->things.find(first)->second.model, 0, picture, units_of(first));
  return true;
}

const OwnWeapons* own_weapons(std::string* error, bool packs) {
  // Each set read once a run, on whichever thread reads the first map that asks for it; the whole
  // one answers for both once it is there.
  struct Kept {
    std::unique_ptr<const OwnWeapons> set;
    std::string fault;
  };
  static std::mutex guard;
  static Kept plain, whole;
  const std::lock_guard<std::mutex> lock(guard);
  if (whole.set) return whole.set.get();
  Kept& kept = packs ? whole : plain;
  if (kept.set) return kept.set.get();
  if (kept.fault.empty()) {
    // The whole one starts from what is read already.
    auto items = packs && plain.set ? std::make_unique<OwnWeapons>(*plain.set)
                                    : std::make_unique<OwnWeapons>();
    if (items->sheets.empty()) read_files(kOwnWeaponFiles, items.get(), &kept.fault);
    if (packs && kept.fault.empty()) read_files(kOwnPackFiles, items.get(), &kept.fault);
    if (kept.fault.empty()) {
      kept.set = std::move(items);
      return kept.set.get();
    }
  }
  *error = kept.fault;
  return nullptr;
}

bool own_weapon_named(const OwnWeapons& items, std::string_view name, OwnPlace place, float low,
                      mo::Model& out, size_t& sheet) {
  const auto it = items.things.find(name);
  if (it == items.things.end()) return false;
  out = it->second.model;
  sheet = it->second.sheet;
  if (place == OwnPlace::flying) return true;
  if (place == OwnPlace::gripped) {
    shift(out, static_cast<float>(kGripBack * kOwnUnitsAMetre), 0,
          static_cast<float>(kGripDown * kOwnUnitsAMetre));
    return true;
  }
  const mo::Frame& f = out.frames[0];
  shift(out, -(f.min[0] + f.max[0]) / 2, -(f.min[1] + f.max[1]) / 2, low - f.min[2]);
  return true;
}

bool own_weapon_model(const OwnWeapons& items, std::string_view path,
                      const std::function<Carrier()>& carrier, mo::Model& out, size_t& sheet) {
  if (const mo::Model* m = item(items, kShots, path, sheet)) {
    out = *m;
    return true;
  }
  if (const mo::Model* m = item(items, kFloor, path, sheet)) {
    out = *m;
    const mo::Frame& f = out.frames[0];
    shift(out, -(f.min[0] + f.max[0]) / 2, -(f.min[1] + f.max[1]) / 2,
          static_cast<float>(kOwnHoverUnits) - f.min[2]);
    out.flags = kTurns;
    return true;
  }
  if (const mo::Model* m = item(items, kCarried2, path, sheet)) {
    out = *m;  // as built: poses_of_gun says where it is in each of the figure's frames
    return true;
  }
  const mo::Model* gun = item(items, kFloor2, path, sheet);
  if (const mo::Model* m = gun != nullptr ? gun : item(items, kBoxes2, path, sheet)) {
    out = *m;
    const mo::Frame& f = out.frames[0];
    const float low = (gun != nullptr ? static_cast<float>(kOwnHoverUnits) : 0) - kPlacedOver;
    shift(out, -(f.min[0] + f.max[0]) / 2, -(f.min[1] + f.max[1]) / 2, low - f.min[2]);
    return true;
  }
  if (const mo::Model* m = item(items, kBoxes, path, sheet)) {
    out = *m;
    shift(out, kBoxCorner, kBoxCorner, -out.frames[0].min[2]);
    return true;
  }
  const mo::Model* m = item(items, kCarried, path, sheet);
  if (m == nullptr || !carrier) return false;
  const Carrier by = carrier();
  if (by.figure == nullptr || by.parts == nullptr || by.figure->frames.empty()) return false;
  if (path != "progs/w_axe.mdl") {
    HeldPoints at;
    at.grip = {-kGripBack * kOwnUnitsAMetre, 0, -kGripDown * kOwnUnitsAMetre};
    at.under = kUnder * kOwnUnitsAMetre;
    return carry_weapon(*m, at, *by.figure, *by.parts, out);
  }
  // The axe is built with its edge toward -x, its shaft up: turned half round, as carry_axe takes
  // it.
  mo::Model axe = *m;
  std::vector<float>& p = axe.frames[0].positions;
  for (size_t v = 0; v + 2 < p.size(); v += 3) {
    p[v] = -p[v];
    p[v + 1] = -p[v + 1];
  }
  bound(axe.frames[0]);
  return carry_axe(axe, *by.figure, *by.parts, out);
}

}  // namespace ge::classic
