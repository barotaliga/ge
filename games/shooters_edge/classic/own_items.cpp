// Armour and health items of our own read from their built .glb (own_items.hpp).
// voice: agent (a set's faults: whoever builds it reads them in the log and the tests; a player
// only sees the game's own items drawn instead)
//
// ge:summary A built set of armour and health read, its glow marked, and the files it stands for
// ge:keywords own-items item-models vitals make_own_items stand-in-table glow-picture health armour
// ge:skill classic morph assets
// ge:test tests/classic_own_items_test.cpp
#include "shooters_edge/classic/own_items.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <system_error>
#include <utility>

#include "assets/gltf.hpp"

namespace ge::classic {

namespace mo = ge::morph;

namespace {

// Quake's boxes are placed by a corner (32 a side), its armour by its middle; both on the floor.
// Quake II's things are placed 15 over the floor: its packs lie on it, and what turns hovers a hand
// over it. Quake III Arena's float, rising and falling 8 units over where they are placed.
constexpr float kFloor = -15, kHover = -11;

// How much of a surface's metalness counts, by eye.
constexpr float kMetalShare = 0.4f;

constexpr OwnItemRow kOwnItemRows[] = {
    {"maps/b_bh10.bsp", "health_small", 0, {16, 16, 0}},
    {"maps/b_bh25.bsp", "health_medium", 0, {16, 16, 0}},
    {"maps/b_bh100.bsp", "health_mega", 0, {16, 16, 0}},
    {"progs/armor.mdl", "armour_light", 0, {0, 0, 0}},
    {"progs/armor.mdl", "armour_medium", 1, {0, 0, 0}},
    {"progs/armor.mdl", "armour_heavy", 2, {0, 0, 0}},

    {"models/items/healing/stimpack/tris.md2", "stim", 0, {0, 0, kFloor}},
    {"models/items/healing/medium/tris.md2", "health_small", 0, {0, 0, kFloor}},
    {"models/items/healing/large/tris.md2", "health_medium", 0, {0, 0, kFloor}},
    {"models/items/mega_h/tris.md2", "health_mega", 0, {0, 0, kFloor}},
    {"models/items/armor/shard/tris.md2", "armour_shard", 0, {0, 0, kHover}},
    {"models/items/armor/jacket/tris.md2", "armour_light", 0, {0, 0, kHover}},
    {"models/items/armor/combat/tris.md2", "armour_medium", 0, {0, 0, kHover}},
    {"models/items/armor/body/tris.md2", "armour_heavy", 0, {0, 0, kHover}},

    {"models/powerups/health/small_cross.md3", "health_shard", 0, {0, 0, kFloor}},
    {"models/powerups/health/medium_cross.md3", "health_medium", 0, {0, 0, kFloor}},
    {"models/powerups/health/large_cross.md3", "health_large", 0, {0, 0, kFloor}},
    {"models/powerups/health/mega_cross.md3", "health_mega", 0, {0, 0, kFloor}},
    {"models/powerups/armor/shard.md3", "armour_shard", 0, {0, 0, kFloor}},
    {"models/powerups/armor/armor_yel.md3", "armour_medium", 0, {0, 0, kFloor}},
    {"models/powerups/armor/armor_red.md3", "armour_heavy", 0, {0, 0, kFloor}},
};

// One of the file's meshes as an item: the engine's frame (y up, metres) into the map's.
OwnItem item_of(const assets::Mesh& mesh) {
  OwnItem out;
  out.name = mesh.name;
  const auto turned = [](const float* e, double scale, std::vector<float>& to) {
    to.push_back(float(double(e[2]) * scale));
    to.push_back(float(-double(e[0]) * scale));
    to.push_back(float(double(e[1]) * scale));
  };
  mo::Frame frame;
  frame.name = "lies";
  frame.min = {1e30f, 1e30f, 1e30f};
  frame.max = {-1e30f, -1e30f, -1e30f};
  // Vertices that lie on one place are one source vertex, so a shell pushed out off the item keeps
  // whole over the picture's cuts.
  std::map<std::array<float, 3>, int> at;
  for (size_t v = 0; v < mesh.vertex_count(); v++) {
    const float* p = &mesh.positions[v * 3];
    turned(p, kOwnItemUnitsAMetre, frame.positions);
    turned(&mesh.normals[v * 3], 1, out.normals);
    for (size_t c = 0; c < 3; c++) {
      const float is = frame.positions[v * 3 + c];
      frame.min[c] = std::min(frame.min[c], is);
      frame.max[c] = std::max(frame.max[c], is);
      frame.radius = std::max(frame.radius, std::fabs(is));
    }
    const auto seen = at.try_emplace({p[0], p[1], p[2]}, int(at.size())).first;
    out.body.source_vertex.push_back(seen->second);
  }
  out.body.radius = frame.radius;
  out.body.frames.push_back(std::move(frame));
  out.body.st = mesh.uv;
  // The turn into the map's frame is a mirror: each triangle's last two swap to keep its outside.
  for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3)
    out.body.indices.insert(out.body.indices.end(),
                            {mesh.indices[i], mesh.indices[i + 2], mesh.indices[i + 1]});
  return out;
}

// How many of a `width` by `height` picture's texels a metre of the item's skin takes.
double texels_over(const mo::Model& m, int width, int height) {
  const std::vector<float>& at = m.frames[0].positions;
  double texels = 0, area = 0;
  for (size_t t = 0; t + 2 < m.indices.size(); t += 3) {
    std::array<std::array<double, 3>, 2> side{};
    std::array<std::array<double, 2>, 2> flat{};
    const size_t o = m.indices[t];
    for (size_t e = 0; e < 2; e++) {
      const size_t v = m.indices[t + e + 1];
      for (size_t c = 0; c < 3; c++)
        side[e][c] = double(at[v * 3 + c] - at[o * 3 + c]) / kOwnItemUnitsAMetre;
      flat[e][0] = double(m.st[v * 2] - m.st[o * 2]) * width;
      flat[e][1] = double(m.st[v * 2 + 1] - m.st[o * 2 + 1]) * height;
    }
    const double x = side[0][1] * side[1][2] - side[0][2] * side[1][1];
    const double y = side[0][2] * side[1][0] - side[0][0] * side[1][2];
    const double z = side[0][0] * side[1][1] - side[0][1] * side[1][0];
    area += std::sqrt(x * x + y * y + z * z);
    texels += std::abs(flat[0][0] * flat[1][1] - flat[0][1] * flat[1][0]);
  }
  return area > 0 ? std::sqrt(texels / area) : 0;
}

// The colour with what the glow picture lights laid over it and marked as glowing
// (own_picture.hpp's alpha), so the renderer shows it in the dark. No glow picture of the colour's
// size: all plain.
assets::Image with_glow(assets::Image colour, const assets::Image* glow) {
  constexpr int kLit = 60;  // of 255: fainter than this is the glass's edge, lit as the rest
  // The ember burns twice as bright as white paint is lit (the builder's own strength, 2 ^ (1
  // / 2.2) in the picture's curve): at 1 its cooler half read as painted glass in a dark corner.
  constexpr double kBurn = 1.37;
  const size_t n = size_t(colour.width) * size_t(colour.height);
  const bool any = glow != nullptr && glow->width == colour.width && glow->height == colour.height;
  for (size_t i = 0; i < n; i++) {
    uint8_t* c = &colour.rgba[i * 4];
    c[3] = 255;
    if (!any) continue;
    const uint8_t* g = &glow->rgba[i * 4];
    if (std::max({g[0], g[1], g[2]}) < kLit) continue;
    for (int k = 0; k < 3; k++) c[k] = uint8_t(std::min(255.0, g[k] * kBurn));
    c[3] = 254;
  }
  return colour;
}

std::string set_path(std::string_view name) {
  const std::string n(name);
  std::error_code ec;
  for (const std::string& dir :
       {std::string("games/shooters_edge/content/models"), std::string(SE_MODELS_DIR)}) {
    std::string path = dir;
    path.append("/").append(n).append("/").append(n).append(".glb");
    if (std::filesystem::is_regular_file(path, ec)) return path;
  }
  return "";
}

}  // namespace

std::span<const OwnItemRow> own_item_rows() { return kOwnItemRows; }

std::span<const OwnItemRow> own_item_rows(std::string_view path) {
  const auto* first = std::ranges::find(kOwnItemRows, path, &OwnItemRow::path);
  const auto* last = first;
  while (last != std::end(kOwnItemRows) && last->path == path) last++;
  return {first, last};
}

const OwnItem* OwnItems::find(std::string_view item) const {
  const auto it = std::ranges::find(items, item, &OwnItem::name);
  return it == items.end() ? nullptr : &*it;
}

bool make_own_items(const assets::Model& model, std::string_view name, OwnItems* out,
                    std::string* error) {
  *out = {};
  const auto fail = [&](const std::string& why) {
    *error = "the items " + std::string(name) + ": " + why;
    return false;
  };
  out->name = name;
  std::map<int32_t, uint32_t> picture_of;  // by the colour's image
  for (const assets::Mesh& mesh : model.meshes) {
    if (mesh.vertex_count() == 0 || mesh.uv.size() != size_t(mesh.vertex_count()) * 2)
      return fail(mesh.name + " has no texture coordinates; next: unwrap it");
    const assets::Material& skin = model.materials[mesh.parts.front()];
    if (skin.texture < 0)
      return fail(mesh.name + " has no picture; next: export it with its colour embedded");
    OwnItem item = item_of(mesh);
    const assets::Image& colour = model.images[size_t(skin.texture)];
    const auto [at, fresh] =
        picture_of.try_emplace(skin.texture, static_cast<uint32_t>(out->pictures.size()));
    if (fresh) {
      out->pictures.push_back(marked_picture(
          with_glow(colour, skin.glow < 0 ? nullptr : &model.images[size_t(skin.glow)])));
      OwnSurface& made = out->surfaces.emplace_back();
      if (skin.normal >= 0) made.normal = model.images[size_t(skin.normal)];
      if (skin.surface >= 0) made.surface = model.images[size_t(skin.surface)];
      // Bare metal has no colour but what it reflects, and no map here has a room drawn for it to:
      // told as part metal it keeps its painted brass and steel beside the highlight.
      for (size_t i = 2; i < made.surface.rgba.size(); i += 4)
        made.surface.rgba[i] = uint8_t(made.surface.rgba[i] * kMetalShare);
    }
    item.picture = at->second;
    item.texels_a_metre = texels_over(item.body, colour.width, colour.height);
    out->items.push_back(std::move(item));
  }
  for (const OwnItemRow& row : kOwnItemRows)
    if (out->find(row.item) == nullptr)
      return fail("no mesh named " + std::string(row.item) + "; next: build it, or drop its row");
  return true;
}

const OwnItems* own_items(std::string_view name, std::string* error) {
  if (name.empty() || name == "classic") return nullptr;
  // Read once a run, on whichever thread reads the first map.
  static std::mutex guard;
  static std::map<std::string, std::unique_ptr<const OwnItems>, std::less<>> kept;
  static std::map<std::string, std::string, std::less<>> faults;
  const std::lock_guard<std::mutex> lock(guard);
  if (const auto it = kept.find(name); it != kept.end()) return it->second.get();
  if (const auto it = faults.find(name); it != faults.end()) {
    *error = it->second;
    return nullptr;
  }
  const auto fault = [&](std::string why) {
    *error = why;
    faults.emplace(name, std::move(why));
    return nullptr;
  };
  const bool plain = std::all_of(name.begin(), name.end(), [](char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
  });
  const std::string path = plain ? set_path(name) : "";
  if (path.empty()) return fault("there are no item models named " + std::string(name));
  assets::LoadOptions keep;
  keep.keep_textures = true;
  const assets::LoadResult read = assets::load_gltf_file(path, keep);
  if (!read.ok) return fault(path + ": " + read.error);
  auto set = std::make_unique<OwnItems>();
  std::string why;
  if (!make_own_items(read.model, name, set.get(), &why)) return fault(why);
  return kept.emplace(std::string(name), std::move(set)).first->second.get();
}

}  // namespace ge::classic
