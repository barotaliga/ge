// The window's items of our own (r_item_models, shooters_edge/classic/own_items.hpp): a file on the
// server's list that one of ours stands in for, made a model kind: a morph model a skin (three
// armours of one file are three of ours), each in its group's one picture.
//
// ge:summary The window's armour and health of our own made model kinds in the game's files' places
// ge:keywords world-models own-items r_item_models own_item_kind vitals pickup worn-picture
// ge:skill render shooter classic
// ge:test tests/shooters_edge_own_items_test.cpp
#include "shooters_edge/client/world_models_internal.hpp"

#include <span>
#include <string_view>
#include <vector>

#include "shooters_edge/app/classic_models.hpp"
#include "shooters_edge/classic/own_items.hpp"

namespace shooters_edge::client::detail::world_models {

namespace {

// What a health box's faces are lit by at the least, as its map was built (lightmap units), by eye.
constexpr float kBoxLight = 0.6f;

constexpr float kMetalShare = 0.4f;

// The set's picture `at` and its smaller copies as skin-only models, listed the first time an item
// wears it; its place in `morphs`.
uint32_t own_picture(const ge::classic::OwnItems& set, uint32_t at,
                     std::vector<gr::MorphModel>& morphs, std::vector<uint32_t>& listed) {
  listed.resize(set.pictures.size(), ModelKind::kNone);
  if (listed[at] != ModelKind::kNone) return listed[at];
  listed[at] = uint32_t(morphs.size());
  const auto list = [&](const ge::classic::OwnPicture& p) {
    gr::MorphSkin& skin = morphs.emplace_back().skin;
    skin.width = uint32_t(p.image.width);
    skin.height = uint32_t(p.image.height);
    skin.rgba = p.image.rgba;
    skin.marks = p.marks;
  };
  list(set.pictures[at].whole);
  // The whole picture alone has its surface: drawn as a material it keeps its own smaller copies.
  morphs.back().skin.normal = set.surfaces[at].normal;
  gr::MorphSkin& whole = morphs.back().skin;
  whole.surface = set.surfaces[at].surface;
  // Bare metal has no colour but what it reflects, and no map here has a room drawn for it to: told
  // as part metal it keeps its painted brass and steel beside the highlight.
  for (size_t i = 2; i < whole.surface.rgba.size(); i += 4)
    whole.surface.rgba[i] = uint8_t(whole.surface.rgba[i] * kMetalShare);
  for (const ge::classic::OwnPicture& p : set.pictures[at].smaller) list(p);
  return listed[at];
}

}  // namespace

gr::MorphModel own_item_morph(const ge::classic::OwnItem& item, const float at[3]) {
  gr::MorphModel out;
  std::vector<float> places, normals;
  places.reserve(item.normals.size());
  normals.reserve(item.normals.size());
  const std::vector<float>& from = item.body.frames[0].positions;
  // The map's frame into the engine's: y and z change places, which mirrors it, so each triangle's
  // last two change too (app/classic_models.hpp's morph_from_alias does the same).
  for (size_t v = 0; v + 2 < from.size(); v += 3) {
    for (const size_t c : {size_t{0}, size_t{2}, size_t{1}}) {
      places.push_back(float(double(from[v + c] + at[c]) * br::kUnitM));
      normals.push_back(item.normals[v + c]);
    }
  }
  out.positions.push_back(std::move(places));
  out.normals.push_back(std::move(normals));
  out.uv = item.body.st;
  const std::vector<uint32_t>& tri = item.body.indices;
  out.indices.reserve(tri.size());
  for (size_t t = 0; t + 2 < tri.size(); t += 3)
    out.indices.insert(out.indices.end(), {tri[t], tri[t + 2], tri[t + 1]});
  out.skin.width = out.skin.height = 1;  // its picture is one the group shares (ModelKind::worn)
  out.skin.rgba = {128, 128, 128, 255};
  return out;
}

bool own_item_kind(const ge::classic::OwnItems* set, std::string_view path,
                   std::vector<gr::MorphModel>& morphs, std::vector<uint32_t>& pictures,
                   ModelKind& k) {
  if (set == nullptr) return false;
  const std::span<const ge::classic::OwnItemRow> rows = ge::classic::own_item_rows(path);
  if (rows.empty()) return false;
  // One picture a kind: every row of a file is of one group (the test holds it).
  const ge::classic::OwnItem* first = set->find(rows.front().item);
  if (first == nullptr) return false;
  k.worn = own_picture(*set, first->picture, morphs, pictures);
  k.worn_texels_m = first->texels_a_metre;
  k.worn_material = morphs[k.worn].skin.has_material();
  k.is = ModelKind::Is::alias;
  k.effect = {};
  // A health box brought its own light into a dark corner: ours is as easily found there.
  if (path.ends_with(".bsp")) k.least_light = kBoxLight;
  k.first = uint32_t(morphs.size());
  mo::Model shape;  // one frame, a skin a row
  shape.frames.resize(1);
  for (size_t i = 0; i < rows.size(); i++) {
    const ge::classic::OwnItem* item = set->find(rows[i].item);
    morphs.push_back(own_item_morph(item != nullptr ? *item : *first, rows[i].at));
    shape.skins.emplace_back().group = int(i);
  }
  k.frames = models::frame_groups(shape);
  k.skins = models::skin_groups(shape);
  for (const ClientModule* cm : client_modules())  // a game's items that turn where they lie
    k.q2_turns = k.q2_turns || (cm->item_turns != nullptr && cm->item_turns(path));
  return true;
}

void plain_game_skins(std::vector<gr::MorphModel>& morphs) {
  for (gr::MorphModel& m : morphs)
    if (!m.positions.empty()) models::plain_fullbrights(m.skin);
}

}  // namespace shooters_edge::client::detail::world_models
