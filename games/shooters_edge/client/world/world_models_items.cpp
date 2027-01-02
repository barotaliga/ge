// The window's items of our own (`cr_items se`, shooters_edge/classic/own_items.hpp): a file on the
// server's list that one of ours stands in for, made a model kind: a morph model a skin (three
// armours of one file are three of ours), each in its group's one picture. And our own weapons'
// pictures listed, and one carried in Quake II laid in its figure's hands, frame by frame.
//
// ge:summary The window's items of our own made model kinds in the game's files' places
// ge:keywords world-models own-items cr_items own_item_kind vitals pickup worn-picture
// ge:skill render shooter classic
// ge:test tests/shooters_edge_own_items_test.cpp
#include "shooters_edge/client/world/world_models_internal.hpp"

#include <algorithm>
#include <array>
#include <span>
#include <string_view>
#include <vector>

#include "core/output.hpp"
#include "core/quat.hpp"
#include "shooters_edge/app/classic_models.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/world/item_motion.hpp"

namespace shooters_edge::client::detail::world_models {

namespace {

// A smaller copy whose place its sheet took: a side of one texel.
constexpr uint32_t kTaken = 1;
// What a health box's faces are lit by at the least, as its map was built (lightmap units), by eye.
constexpr float kBoxLight = 0.6f;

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
  morphs.back().skin.surface = set.surfaces[at].surface;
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
  k.spin = rows.front().turns;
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
  own_motion(k, path);
  return true;
}

void own_motion(ModelKind& k, std::string_view name) {
  const ItemMotion moves = item_motion(name, 0);
  k.q2_turns = k.q2_turns || moves.rules_turn;
  k.q2_glows = k.q2_glows || moves.glows;
}

uint32_t lamp_kinds(const ge::classic::OwnItems& set, std::vector<gr::MorphModel>& morphs,
                    std::vector<uint32_t>& pictures, std::vector<ModelKind>& kinds) {
  constexpr std::array<const char*, 10> kNames = {
      "lamp_ceiling_warm",  "lamp_ceiling_cold",     "lamp_wall_warm",        "lamp_wall_cold",
      "torch_wall",         "lamp_ceiling_warm_far", "lamp_ceiling_cold_far", "lamp_wall_warm_far",
      "lamp_wall_cold_far", "torch_wall_far"};
  for (const char* name : kNames)
    if (set.find(name) == nullptr) return ModelKind::kNone;
  const auto first = uint32_t(kinds.size());
  constexpr float kAt[3] = {0, 0, 0};
  mo::Model still;  // one frame, one skin
  still.frames.resize(1);
  still.skins.resize(1);
  for (const char* name : kNames) {
    const ge::classic::OwnItem& item = *set.find(name);
    ModelKind k;
    k.path = name;
    k.worn = own_picture(set, item.picture, morphs, pictures);
    k.worn_texels_m = item.texels_a_metre;
    k.worn_material = morphs[k.worn].skin.has_material();
    k.is = ModelKind::Is::alias;
    k.first = uint32_t(morphs.size());
    morphs.push_back(own_item_morph(item, kAt));
    k.frames = models::frame_groups(still);
    k.skins = models::skin_groups(still);
    kinds.push_back(std::move(k));
  }
  return first;
}

uint32_t list_own_sheet(const ge::classic::OwnSheet* made, const ge::classic::OwnFigure* figure,
                        std::vector<gr::MorphModel>& morphs) {
  const auto first = uint32_t(morphs.size());
  const auto list = [&](const ge::assets::Image& image, const std::vector<uint8_t>& marks) {
    gr::MorphSkin& skin = morphs.emplace_back().skin;
    skin.width = uint32_t(image.width);
    skin.height = uint32_t(image.height);
    skin.rgba = image.rgba;
    skin.marks = marks;
  };
  if (made != nullptr) {
    list(made->picture.whole.image, made->picture.whole.marks);
    gr::MorphSkin& skin = morphs.back().skin;
    skin.normal = made->normal;
    skin.surface = made->surface;
    skin.emissive = made->emissive;
    std::copy_n(made->emissive_rgb, 3, skin.emissive_rgb);
    skin.rough = made->rough;
    skin.metal = made->metal;
  } else {
    list(figure->picture, figure->marks);
  }
  for (const ge::classic::OwnPicture& p : made != nullptr ? made->picture.smaller : figure->smaller)
    list(p.image, p.marks);
  return first;
}

uint32_t sheet_halvings(std::span<const gr::MorphModel> morphs, uint32_t at) {
  uint32_t n = 0;
  while (n < ge::classic::kOwnSmaller && size_t{at} + n + 1 < morphs.size() &&
         morphs[at + n + 1].skin.width == kTaken && morphs[at + n + 1].skin.height == kTaken)
    n++;
  return n;
}

bool fit_atlas(std::vector<gr::MorphModel>& morphs, std::span<const uint32_t> sheets,
               uint32_t most) {
  std::vector<gr::AtlasRect> rects;
  while (!gr::pack_morph_atlas(morphs, rects)) {
    gr::MorphSkin* pick = nullptr;
    gr::MorphSkin* half = nullptr;
    uint32_t fewest = most;
    for (const uint32_t at : sheets) {
      const uint32_t n = sheet_halvings(morphs, at);
      if (n >= most || n >= ge::classic::kOwnSmaller || size_t{at} + n + 1 >= morphs.size())
        continue;
      gr::MorphSkin& skin = morphs[at].skin;
      gr::MorphSkin& next = morphs[at + n + 1].skin;
      if (skin.width != 2 * next.width || skin.height != 2 * next.height) continue;
      if (pick != nullptr && (n > fewest || (n == fewest && skin.width <= pick->width))) continue;
      pick = &skin;
      half = &next;
      fewest = n;
    }
    if (pick == nullptr) return false;
    pick->width = half->width;
    pick->height = half->height;
    pick->rgba = std::move(half->rgba);
    pick->marks = std::move(half->marks);
    half->width = half->height = kTaken;
    half->rgba.assign(4, 0);
    half->marks.clear();
  }
  return true;
}

namespace {
// `skin` at half its size, each texel the mean of the four it covers; a hole where most are.
void halve_skin(gr::MorphSkin& skin) {
  const uint32_t w = skin.width / 2, h = skin.height / 2;
  std::vector<uint8_t> rgba(size_t{w} * h * 4), marks(skin.marks.empty() ? 0 : size_t{w} * h);
  for (uint32_t y = 0; y < h; y++)
    for (uint32_t x = 0; x < w; x++) {
      const size_t a = (size_t{2} * y * skin.width) + (size_t{2} * x);
      const size_t four[4] = {a, a + 1, a + skin.width, a + skin.width + 1};
      const size_t out = (size_t{y} * w) + x;
      int solid = 0;  // of the four; a hole's colour is not counted beside a drawn texel's
      for (const size_t t : four) solid += marks.empty() || skin.marks[t] != gr::kMarkHole ? 1 : 0;
      for (size_t c = 0; c < 4; c++) {
        int sum = 0;
        for (const size_t t : four)
          if (solid == 0 || marks.empty() || skin.marks[t] != gr::kMarkHole)
            sum += skin.rgba[(t * 4) + c];
        const int of = solid == 0 ? 4 : solid;
        rgba[(out * 4) + c] = static_cast<uint8_t>((sum + (of / 2)) / of);
      }
      if (!marks.empty()) marks[out] = solid >= 2 ? gr::kMarkPlain : gr::kMarkHole;
    }
  skin.width = w, skin.height = h;
  skin.rgba = std::move(rgba), skin.marks = std::move(marks);
}
}  // namespace

bool fit_full_colour(std::vector<gr::MorphModel>& morphs, std::span<const uint32_t> sheets,
                     std::span<const uint32_t> only) {
  while (!fit_atlas(morphs, sheets)) {
    gr::MorphSkin* pick = nullptr;
    for (const uint32_t at : only) {
      gr::MorphSkin& s = morphs[at].skin;
      if (std::min(s.width, s.height) < 2 * kLeastHalved) continue;
      if (pick == nullptr || size_t{s.width} * s.height > size_t{pick->width} * pick->height)
        pick = &s;
    }
    if (pick == nullptr) return false;
    halve_skin(*pick);
  }
  return true;
}

std::vector<uint32_t> past_room(std::span<const gr::MorphModel> morphs, uint64_t bytes,
                                size_t keep_from) {
  constexpr uint64_t kVertexBytes = 16;
  std::vector<uint64_t> size;
  uint64_t all = 0;
  for (const gr::MorphModel& mm : morphs) {
    size.push_back(uint64_t{mm.vertex_count()} * mm.positions.size() * kVertexBytes);
    all += size.back();
  }
  std::vector<uint32_t> out;
  while (all > bytes) {
    // The smallest that is enough alone, else the biggest and then on.
    size_t pick = 0;
    uint64_t best = 0;
    for (size_t i = 0; i < std::min(size.size(), keep_from); ++i) {
      const bool enough = size[i] >= all - bytes, had = best >= all - bytes;
      if (enough ? !had || size[i] < best : !had && size[i] > best) pick = i, best = size[i];
    }
    if (best == 0) break;  // nothing left to leave out
    out.push_back(uint32_t(pick));
    all -= best;
    size[pick] = 0;
  }
  return out;
}

std::vector<LeftOut> take_past_room(ModelsRead& read, const WorldModels& m, uint64_t bytes) {
  size_t keep_from = read.morphs.size();
  if (read.fallen.there()) keep_from = std::min(keep_from, size_t{read.fallen.first});
  if (read.talking.there()) keep_from = std::min(keep_from, size_t{read.talking.first});
  std::vector<LeftOut> left;
  std::string names;  // those left out
  size_t unnamed = 0;
  for (const uint32_t at : past_room(read.morphs, bytes, keep_from)) {
    const ModelKind* of = nullptr;
    for (const std::vector<ModelKind>* kinds : {&m.kinds, &m.figure_kinds})
      for (const ModelKind& k : *kinds)
        if (k.is != ModelKind::Is::none && k.is != ModelKind::Is::sprite && k.first <= at &&
            (of == nullptr || k.first > of->first))
          of = &k;
    const std::string name = of == nullptr ? "" : !of->path.empty() ? of->path : of->carried;
    if (name.empty())
      ++unnamed;
    else if (names.find(name) == std::string::npos)
      names += (names.empty() ? "" : ", ") + name;
    gr::MorphModel& mm = read.morphs[at];
    left.push_back({at, std::move(mm.positions), std::move(mm.indices)});
    mm.positions.clear();
    mm.indices.clear();
  }
  if (unnamed > 0)
    names += (names.empty() ? "" : " and ") + std::to_string(unnamed) + " without a name";
  if (!left.empty())
    ge::core::output::warn(
        "shooters_edge: models left out, as the frames of all pass this GPU's largest buffer (" +
        std::to_string(bytes >> 20) + " MB): " + names +
        "; next: fewer kinds of people in one scene or film");
  return left;
}

void give_back(std::vector<gr::MorphModel>& morphs, std::vector<LeftOut> left) {
  for (LeftOut& l : left) {
    morphs[l.model].positions = std::move(l.positions);
    morphs[l.model].indices = std::move(l.indices);
  }
}

const OwnCarried* ours_carried(std::span<const ModelKind> kinds, std::span<const OwnCarried> all,
                               std::string_view file) {
  for (const OwnCarried& o : all)
    if (kinds[o.kind].carried == file) return &o;
  return nullptr;
}

void hold_ours(ModelKind& k, const mo::Model& ours, const mo::Model& gun) {
  k.held_at = ge::classic::poses_of_gun(ours, gun);
  k.frames = models::frame_groups(gun);
  k.synced = gun.synced;
}

void hold_in_place(std::span<const ge::classic::HeldPose> held_at, gr::MorphPose& now) {
  const auto last = uint32_t(held_at.size() - 1);
  const ge::classic::HeldPose h = ge::classic::between(
      held_at[std::min(now.frame_a, last)], held_at[std::min(now.frame_b, last)], now.blend);
  now.frame_a = now.frame_b = 0;
  now.blend = 0;
  // The file's y is the engine's z: that mirrors, so the axis swaps with them and the turn goes
  // the other way about.
  namespace gc = ge::core;
  const gc::Quat body{now.rotation[0], now.rotation[1], now.rotation[2], now.rotation[3]};
  const gc::Quat turn = gc::multiply(body, {-h.turn[0], -h.turn[2], -h.turn[1], h.turn[3]});
  const double m = br::kUnitM * double(now.scale);
  const gc::Vec3 at = gc::rotate(body, {h.at[0] * m, h.at[2] * m, h.at[1] * m});
  now.position[0] += at.x;
  now.position[1] += at.y;
  now.position[2] += at.z;
  now.rotation[0] = float(turn.x);
  now.rotation[1] = float(turn.y);
  now.rotation[2] = float(turn.z);
  now.rotation[3] = float(turn.w);
  now.scale *= h.scale;
}

void plain_game_skins(std::vector<gr::MorphModel>& morphs) {
  for (gr::MorphModel& m : morphs)
    if (!m.positions.empty()) models::plain_fullbrights(m.skin);
}

}  // namespace shooters_edge::client::detail::world_models
