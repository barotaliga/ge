// Our own things read for Return to Castle Wolfenstein's window (gpu_rtcw_own_things.hpp).
//
// ge:summary Own models laid down, thinned for a distance and painted with a material of their own
// ge:keywords rtcw own-things material-text glow-picture lay-on-side coarser-levels
// ge:skill classic render
// ge:test tests/rtcw_own_things_test.cpp
#include "shooters_edge/rtcw/client/gpu_rtcw_own_things.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "brush/app/material_surface.hpp"
#include "brush/material.hpp"
#include "gen3/app/model_meshes.hpp"
#include "morph/coarser.hpp"
#include "morph/smooth.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"
#include "shooters_edge/rtcw/client/rtcw_own_things.hpp"

namespace shooters_edge::client {

namespace {

namespace g3 = ge::gen3;
namespace gc = ge::classic;
namespace mo = ge::morph;

enum class Place : uint8_t { kHeld, kLies, kFlies };

// A thing of ours before it is painted: its shape, and the pictures it is made of.
struct Shape {
  mo::Model body;
  std::vector<float> normals;  // xyz a vertex; empty: smooth ones are worked out
  std::string material;        // a name no script of the game has
  const gc::OwnPicture* picture = nullptr;
  const ge::assets::Image* relief = nullptr;
  const ge::assets::Image* made_of = nullptr;
};

// Turned onto its right side: what was up looks to the right.
void lay_down(mo::Model& m) {
  for (mo::Frame& f : m.frames)
    for (size_t v = 0; v + 2 < f.positions.size(); v += 3) {
      const float left = f.positions[v + 1];
      f.positions[v + 1] = -f.positions[v + 2];
      f.positions[v + 2] = left;
    }
}

void resize(mo::Model& m, float size) {
  for (mo::Frame& f : m.frames)
    for (float& c : f.positions) c *= size;
}

void measure(mo::Frame& f) {
  for (size_t i = 0; i < f.positions.size(); ++i) {
    const float at = f.positions[i];
    f.min[i % 3] = i < 3 ? at : std::min(f.min[i % 3], at);
    f.max[i % 3] = i < 3 ? at : std::max(f.max[i % 3], at);
  }
}

// Its middle over the origin and its lowest point at it.
void put_on_floor(mo::Model& m) {
  mo::Frame& f = m.frames[0];
  measure(f);
  const float under[3] = {(f.min[0] + f.max[0]) / 2, (f.min[1] + f.max[1]) / 2, f.min[2]};
  for (size_t i = 0; i < f.positions.size(); ++i) f.positions[i] -= under[i % 3];
  measure(f);
}

bool weapon_shape(const gc::OwnWeapons& set, const RtcwOwnThing& row, Place place, Shape& out) {
  const gc::OwnPlace as = place == Place::kHeld   ? gc::OwnPlace::gripped
                          : place == Place::kLies ? gc::OwnPlace::lying
                                                  : gc::OwnPlace::flying;
  size_t sheet = 0;
  if (!gc::own_weapon_named(set, place == Place::kFlies ? row.flies : row.lies, as, 0, out.body,
                            sheet))
    return false;
  if (place == Place::kLies && row.gun) {
    lay_down(out.body);
    put_on_floor(out.body);
  }
  const gc::OwnSheet& from = set.sheets[sheet];
  out.material = "own_things/weapons_" + std::to_string(sheet);
  out.picture = &from.picture.whole;
  out.relief = &from.normal;
  out.made_of = &from.surface;
  return true;
}

bool item_shape(const gc::OwnItems& set, const RtcwOwnThing& row, Shape& out) {
  const gc::OwnItem* item = set.find(row.lies);
  if (item == nullptr) return false;
  out.body = item->body;
  out.normals = item->normals;
  out.material = "own_things/items_" + std::to_string(item->picture);
  out.picture = &set.pictures[item->picture].whole;
  out.relief = &set.surfaces[item->picture].normal;
  out.made_of = &set.surfaces[item->picture].surface;
  return true;
}

// `picture` with nothing left but what glows; empty when nothing does.
ge::assets::Image embers(const gc::OwnPicture& picture) {
  if (std::ranges::find(picture.marks, gc::kOwnGlow) == picture.marks.end()) return {};
  ge::assets::Image out = picture.image;
  for (size_t texel = 0; texel < picture.marks.size(); ++texel)
    if (picture.marks[texel] != gc::kOwnGlow) std::fill_n(&out.rgba[texel * 4], 3, uint8_t{0});
  return out;
}

// The script its material is read from: lit where it stands, and its embers over that, never quite
// still.
std::string script_of(const std::string& name, bool glows) {
  const auto stage = [&name](std::string_view picture, std::string_view how) {
    return "\t{\n\t\tmap " + name + std::string(picture) + "\n\t\t" + std::string(how) + "\n\t}\n";
  };
  std::string text = name + "\n{\n" + stage(".tga", "rgbGen lightingDiffuse");
  if (glows) text += stage("_embers.tga", "blendFunc add\n\t\trgbGen wave noise 0.9 0.1 0 0.5");
  return text + "}\n";
}

// `s` as a thing of one surface in its own material, at three levels of detail.
void paint(const ThingsRead& r, Shape&& s, g3::LodModel& lod, g3::ModelLook& look) {
  constexpr float kFewer[] = {0.45f, 0.25f};
  mo::Model& m = s.body;
  mo::Frame& f = m.frames[0];
  if (s.normals.empty()) s.normals = mo::frame_normals(m, f);
  f.packed_normals.resize(m.vertex_count());
  for (size_t v = 0; v < f.packed_normals.size(); ++v)
    f.packed_normals[v] = mo::pack_normal(&s.normals[v * 3]);
  mo::Surface all;
  all.name = "own";
  all.materials = {s.material};
  all.vertex_count = m.vertex_count();
  all.index_count = static_cast<uint32_t>(m.indices.size());
  m.surfaces = {all};

  const ge::assets::Image glow = embers(*s.picture);
  const ge::brush::ScriptFile file{"own_things.shader", script_of(s.material, !glow.rgba.empty())};
  const ge::brush::MaterialBook book = ge::brush::read_materials({&file, 1});
  const ge::brush::app::PictureSource pictures = [&](std::string_view name, ge::assets::Image* to) {
    if (!name.starts_with(s.material)) return (*r.pictures)(name, to);
    *to = name.substr(s.material.size()).starts_with("_embers") ? glow : s.picture->image;
    return true;
  };
  lod.levels.clear();
  lod.levels.push_back(std::move(m));
  for (const float share : kFewer) lod.levels.push_back(mo::coarser(lod.levels[0], share));
  look = g3::model_look(*r.scene, book, pictures, lod, nullptr);
  if (!s.relief->rgba.empty() && !s.made_of->rgba.empty())
    ge::brush::app::wear_surface(
        *r.scene, look.rows[0][0],
        {.colour = &s.picture->image, .normal = s.relief, .surface = s.made_of});
}

bool read_place(const ThingsRead& r, const RtcwOwnThing& row, Place place, RtcwWornModel& out) {
  Shape s;
  const bool weapon = r.own_weapons != nullptr && weapon_shape(*r.own_weapons, row, place, s);
  if (!weapon &&
      (place != Place::kLies || r.own_items == nullptr || !item_shape(*r.own_items, row, s)))
    return false;
  if (place == Place::kLies && row.size != 1) resize(s.body, row.size), measure(s.body.frames[0]);
  if (place == Place::kHeld) rtcw_worn_grip(s.body, false);
  paint(r, std::move(s), out.lod, out.look);
  return true;
}

}  // namespace

void RtcwOwnThings::read(const ThingsRead& r, int32_t number, std::string_view file) {
  const RtcwOwnThing* row = rtcw_own_thing(file);
  if (row == nullptr) return;
  RtcwWornModel made;
  if (!row->lies.empty() && read_place(r, *row, Place::kLies, made))
    lies_[number] = std::exchange(made, {});
  if (!row->flies.empty() && read_place(r, *row, Place::kFlies, made))
    flies_[number] = std::move(made);
}

bool RtcwOwnThings::arm(const ThingsRead& r, std::string_view file, gc::RtcwHeldWeapon& held) {
  const RtcwOwnThing* row = rtcw_own_thing(file);
  RtcwWornModel made;
  if (row == nullptr || !row->gun || !read_place(r, *row, Place::kHeld, made)) return false;
  held.gun = std::move(made.lod);
  held.barrel = {};
  return armed_ = true;
}

}  // namespace shooters_edge::client
