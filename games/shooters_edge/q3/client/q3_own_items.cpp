// Our own armour and health in Quake III Arena's window (q3_own_items.hpp).
//
// ge:summary Our own items made one-surface Quake III things, their materials written and joined
// ge:keywords q3 own-items q3_read_own_item material-text ember glow-stage diffuse-light vitals
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_own_items_test.cpp
#include "shooters_edge/q3/client/q3_own_items.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <utility>

#include "assets/image.hpp"
#include "brush/app/material_surface.hpp"
#include "brush/material.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/q3/client/q3_model_meshes.hpp"

namespace shooters_edge::client {

namespace {

namespace mo = ge::morph;
using ge::classic::OwnItem;
using ge::classic::OwnItemRow;
using ge::classic::OwnItems;
using ge::classic::OwnPicture;

// The material of the set's picture `at`: a name no game's script holds.
std::string material_name(const OwnItems& set, uint32_t at) {
  return "own_items/" + set.name + "_" + std::to_string(at);
}

bool glows(const OwnPicture& p) {
  return std::ranges::find(p.marks, ge::classic::kOwnGlow) != p.marks.end();
}

// The picture alone in the grid's light; and where something in it glows, that part over it at a
// light of its own, breathing round full.
std::string material_text(const std::string& name, bool glow) {
  std::string text = name + "\n{\n{\nmap " + name + ".tga\nrgbGen lightingDiffuse\n}\n";
  if (glow)
    text += "{\nmap " + name +
            "_glow.tga\nblendFunc GL_ONE GL_ONE\nrgbGen wave sin 0.85 0.15 0 0.4\n}\n";
  return text + "}\n";
}

// What glows of `p` alone, the rest black.
ge::assets::Image glow_alone(const OwnPicture& p) {
  ge::assets::Image out = p.image;
  for (size_t i = 0; i < p.marks.size(); ++i)
    if (p.marks[i] != ge::classic::kOwnGlow) std::fill_n(&out.rgba[i * 4], 3, uint8_t{0});
  return out;
}

}  // namespace

bool q3_read_own_item(const ThingsRead& r, std::string_view path, int skin, Q3Thing& out) {
  if (r.own_items == nullptr) return false;
  const std::span<const OwnItemRow> rows = ge::classic::own_item_rows(path);
  if (rows.empty()) return false;
  const OwnItemRow& row = rows[skin >= 0 && size_t(skin) < rows.size() ? size_t(skin) : 0];
  const OwnItem* item = r.own_items->find(row.item);
  if (item == nullptr) return false;
  const OwnPicture& picture = r.own_items->pictures[item->picture].whole;
  const std::string name = material_name(*r.own_items, item->picture);

  mo::Model m = item->body;
  mo::Frame& f = m.frames[0];
  for (size_t v = 0; v < f.positions.size(); ++v) f.positions[v] += row.at[v % 3];
  for (size_t c = 0; c < 3; ++c) f.min[c] += row.at[c], f.max[c] += row.at[c];
  f.packed_normals.resize(m.vertex_count());
  for (size_t v = 0; v < f.packed_normals.size(); ++v)
    f.packed_normals[v] = mo::pack_normal(&item->normals[v * 3]);
  mo::Surface whole;
  whole.name = "item";
  whole.materials = {name};
  whole.vertex_count = m.vertex_count();
  whole.index_count = uint32_t(m.indices.size());
  m.surfaces = {whole};

  const ge::brush::ScriptFile script{"own_items.shader", material_text(name, glows(picture))};
  const ge::brush::MaterialBook book = ge::brush::read_materials(std::span(&script, 1));
  const ge::brush::app::PictureSource own = [&](std::string_view asked, ge::assets::Image* img) {
    if (asked.starts_with(name + "_glow"))
      *img = glow_alone(picture);
    else if (asked.starts_with(name))
      *img = picture.image;
    else
      return (*r.pictures)(asked, img);
    return true;
  };
  out.model.levels.clear();
  out.model.levels.push_back(std::move(m));
  out.look = ge::classic::app::q3_model_look(*r.scene, book, own, out.model, nullptr);
  const ge::classic::OwnSurface& made_of = r.own_items->surfaces[item->picture];
  if (!made_of.normal.rgba.empty() && !made_of.surface.rgba.empty())
    ge::brush::app::wear_surface(
        *r.scene, out.look.rows[0][0],
        {.colour = &picture.image, .normal = &made_of.normal, .surface = &made_of.surface});
  return true;
}

}  // namespace shooters_edge::client
