// Our own armour and health in Quake III Arena's window (q3_own_items.hpp).
//
// ge:summary Our own items made one-surface Quake III things, their materials written and joined
// ge:keywords q3 own-items q3_read_own_thing material-text ember glow-stage diffuse-light vitals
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
#include "morph/coarser.hpp"
#include "morph/smooth.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"
#include "shooters_edge/q3/client/q3_model_meshes.hpp"

namespace shooters_edge::client {

namespace {

namespace mo = ge::morph;
using ge::classic::OwnItem;
using ge::classic::OwnPicture;

// A thing of ours lies this far under where the game places its items, on the floor; a weapon this
// much higher, for it turns as it floats and has no flat foot.
constexpr float kFloor = -15, kWeaponLow = -9;

// How much of its triangles a thing of ours keeps in its middle and its far level of detail.
constexpr float kFar[] = {0.45f, 0.25f};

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

// What a thing of ours is made of: its material's name (one no game's script holds), its picture,
// and how that meets the light (either may be empty).
struct Skin {
  std::string name;
  const OwnPicture& picture;
  const ge::assets::Image& normal;
  const ge::assets::Image& surface;
};

// `m`, one frame with a normal (xyz) a vertex, as a thing of one surface in `skin`'s material.
void one_surface(const ThingsRead& r, mo::Model m, std::span<const float> normals, const Skin& skin,
                 Q3Thing& out) {
  mo::Frame& f = m.frames[0];
  f.packed_normals.resize(m.vertex_count());
  for (size_t v = 0; v < f.packed_normals.size(); ++v)
    f.packed_normals[v] = mo::pack_normal(&normals[v * 3]);
  mo::Surface whole;
  whole.name = "item";
  whole.materials = {skin.name};
  whole.vertex_count = m.vertex_count();
  whole.index_count = uint32_t(m.indices.size());
  m.surfaces = {whole};

  const ge::brush::ScriptFile script{"own_items.shader",
                                     material_text(skin.name, glows(skin.picture))};
  const ge::brush::MaterialBook book = ge::brush::read_materials(std::span(&script, 1));
  const ge::brush::app::PictureSource own = [&](std::string_view asked, ge::assets::Image* img) {
    if (asked.starts_with(skin.name + "_glow"))
      *img = glow_alone(skin.picture);
    else if (asked.starts_with(skin.name))
      *img = skin.picture.image;
    else
      return (*r.pictures)(asked, img);
    return true;
  };
  out.model.levels.clear();
  out.model.levels.push_back(std::move(m));
  // Drawn small it is one of the coarser two, as the game's own things are.
  for (const float share : kFar)
    out.model.levels.push_back(mo::coarser(out.model.levels[0], share));
  out.look = ge::classic::app::q3_model_look(*r.scene, book, own, out.model, nullptr);
  if (!skin.normal.rgba.empty() && !skin.surface.rgba.empty())
    ge::brush::app::wear_surface(
        *r.scene, out.look.rows[0][0],
        {.colour = &skin.picture.image, .normal = &skin.normal, .surface = &skin.surface});
}

// The armour or health `item` standing at `at`.
bool read_item(const ThingsRead& r, std::string_view name, const float (&at)[3], Q3Thing& out) {
  const OwnItem* item = r.own_items != nullptr ? r.own_items->find(name) : nullptr;
  if (item == nullptr) return false;
  mo::Model m = item->body;
  mo::Frame& f = m.frames[0];
  for (size_t v = 0; v < f.positions.size(); ++v) f.positions[v] += at[v % 3];
  for (size_t c = 0; c < 3; ++c) f.min[c] += at[c], f.max[c] += at[c];
  const ge::classic::OwnSurface& made_of = r.own_items->surfaces[item->picture];
  one_surface(r, std::move(m), item->normals,
              {.name = "own_items/" + r.own_items->name + "_" + std::to_string(item->picture),
               .picture = r.own_items->pictures[item->picture].whole,
               .normal = made_of.normal,
               .surface = made_of.surface},
              out);
  return true;
}

// The weapon, box or shot `name`: in a hand, lying with its lowest point at `low`, or flying.
bool read_weapon(const ThingsRead& r, std::string_view name, ge::classic::OwnPlace place, float low,
                 Q3Thing& out) {
  mo::Model m;
  size_t sheet = 0;
  if (r.own_weapons == nullptr ||
      !ge::classic::own_weapon_named(*r.own_weapons, name, place, low, m, sheet))
    return false;
  const ge::classic::OwnSheet& made_of = r.own_weapons->sheets[sheet];
  const std::vector<float> normals = mo::frame_normals(m, m.frames[0]);
  one_surface(r, std::move(m), normals,
              {.name = "own_items/arsenal_" + std::to_string(sheet),
               .picture = made_of.picture.whole,
               .normal = made_of.normal,
               .surface = made_of.surface},
              out);
  return true;
}

}  // namespace

bool q3_read_own_thing(const ThingsRead& r, std::string_view name, Q3OwnPlace place, Q3Thing& out) {
  switch (place) {
    case Q3OwnPlace::held:
      return read_weapon(r, name, ge::classic::OwnPlace::gripped, 0, out);
    case Q3OwnPlace::weapon:
      return read_weapon(r, name, ge::classic::OwnPlace::lying, kWeaponLow, out);
    case Q3OwnPlace::shot:
      return read_weapon(r, name, ge::classic::OwnPlace::flying, 0, out);
    case Q3OwnPlace::item:
      return read_item(r, name, {0, 0, kFloor}, out) ||
             read_weapon(r, name, ge::classic::OwnPlace::lying, kFloor, out);
  }
  return false;
}

}  // namespace shooters_edge::client
