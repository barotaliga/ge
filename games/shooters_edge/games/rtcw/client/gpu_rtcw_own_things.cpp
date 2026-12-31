// Our own things read for Return to Castle Wolfenstein's window (gpu_rtcw_own_things.hpp).
//
// ge:summary Own models laid down, thinned for a distance and painted with a material of their own
// ge:keywords rtcw own-things material-text glow-picture lay-on-side coarser-levels
// ge:skill classic render
// ge:test tests/rtcw_own_things_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_own_things.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "bsp/app/material_surface.hpp"
#include "bsp/material.hpp"
#include "gen3/app/model_meshes.hpp"
#include "morph/coarser.hpp"
#include "morph/smooth.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_things.hpp"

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

// The whole of `body` in one material, each vertex turned as `normals` says (its frame's own when
// there are none).
void join_surfaces(mo::Model& body, std::vector<float> normals, const std::string& material) {
  mo::Frame& pose = body.frames.front();
  if (normals.empty()) normals = mo::frame_normals(body, pose);
  pose.packed_normals.clear();
  for (auto at = normals.cbegin(); at != normals.cend(); at += 3)
    pose.packed_normals.push_back(mo::pack_normal(&*at));
  mo::Surface joined;
  joined.name = "own";
  joined.materials.push_back(material);
  joined.index_count = static_cast<uint32_t>(body.indices.size());
  joined.vertex_count = body.vertex_count();
  body.surfaces = {joined};
}

// The scene's materials for `s`, whose two pictures come from ours and not from the packs.
g3::ModelLook look_of(const ThingsRead& r, const Shape& s, const g3::LodModel& lod) {
  const ge::assets::Image glow = embers(*s.picture);
  const std::array scripts{
      ge::bsp::ScriptFile{"own_things.shader", script_of(s.material, !glow.rgba.empty())}};
  const std::string lit_by = s.material + "_embers";
  const auto hand_out = [&](std::string_view name, ge::assets::Image* to) {
    const bool ours = name.starts_with(s.material);
    if (ours) *to = name.starts_with(lit_by) ? glow : s.picture->image;
    return ours || (*r.pictures)(name, to);
  };
  return g3::model_look(*r.scene, ge::bsp::read_materials(scripts), hand_out, lod, nullptr);
}

// `s` in its own material, at three levels of detail.
void paint(const ThingsRead& r, Shape&& s, g3::LodModel& lod, g3::ModelLook& look) {
  join_surfaces(s.body, std::move(s.normals), s.material);
  mo::Model half = mo::coarser(s.body, 0.45f), quarter = mo::coarser(s.body, 0.25f);
  lod.levels = {std::move(s.body), std::move(half), std::move(quarter)};
  look = look_of(r, s, lod);
  const bool has_relief = !s.relief->rgba.empty(), has_make = !s.made_of->rgba.empty();
  if (has_relief && has_make)
    ge::bsp::app::wear_surface(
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

bool rtcw_read_own_shot(const ThingsRead& r, std::string_view name, RtcwWornModel& out) {
  return read_place(r, {.file = {}, .flies = name}, Place::kFlies, out);
}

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
