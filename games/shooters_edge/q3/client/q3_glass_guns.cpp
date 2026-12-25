// ge:summary Quake III Arena's own guns joined as held models, and where the game holds them
// ge:keywords q3_glass_guns q3_gun_placement q3_barrel_frames glass-gun invisibility cloak
// ge:skill held-weapons morph
// ge:test tests/shooters_edge_q3_glass_guns_test.cpp
#include "shooters_edge/q3/client/q3_glass_guns.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <utility>

#include "brush/map.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/weapons.hpp"
#include "shooters_edge/classic/held_parts.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"

namespace shooters_edge::client {

namespace {

namespace cc = ge::classic::content;
namespace gc = ge::classic;
namespace mo = ge::morph;
namespace sh = ge::shooter;

constexpr float kTurnStep = 360.0f / kQ3BarrelTurns;
// The strips along a gun's sharp edges: how wide on each side, how far over the surface (metres),
// and the cosine two sides meet under to be sharp (35 degrees).
constexpr float kStripWide = float(0.05 * ge::brush::kUnitM);
constexpr float kStripLift = float(0.02 * ge::brush::kUnitM);
constexpr float kStripSharp = 0.82f;

bool open_part(const cc::SearchPath& files, const std::string& name, cc::OpenedModel& out) {
  std::string error;
  return cc::open_model(files, name, out, error) && out.form == cc::ModelForm::morph &&
         !out.morph.frames.empty();
}

// A turn about a part's own barrel axis.
mo::TagPose rolled(float degrees) {
  const sh::ViewAxes a = sh::angle_vectors({0, 0, degrees});
  mo::TagPose p;
  p.axis = {{{a.forward.x, a.forward.y, a.forward.z},
             {-a.right.x, -a.right.y, -a.right.z},
             {a.up.x, a.up.y, a.up.z}}};
  return p;
}

// The gun `name` ("models/weapons2/shotgun/shotgun.md3") with its barrel, in its own frame.
bool join_gun(const cc::SearchPath& files, std::string_view name,
              const ge::brush::MaterialBook& book, ge::viewmodel::HeldModel& out) {
  cc::OpenedModel gun, barrel;
  if (!open_part(files, std::string(name), gun)) return false;
  std::vector<gc::JoinedPart> parts{{&gun.morph, nullptr, {0}, {mo::TagPose{}}}};
  std::vector<std::string> names{"rest"};
  mo::TagPose tag;
  if (mo::tag_between(gun.morph, "tag_barrel", 0, 0, 1, &tag) &&
      open_part(files, std::string(name.substr(0, name.size() - 4)) + "_barrel.md3", barrel)) {
    gc::JoinedPart turning{&barrel.morph, nullptr, {0}, {}};
    names.clear();
    for (int k = 0; k < kQ3BarrelTurns; ++k) {
      turning.places.push_back(mo::hung_on(mo::TagPose{}, tag, rolled(float(k) * kTurnStep)));
      names.push_back("turn" + std::to_string(k));
    }
    parts.push_back(std::move(turning));
  }
  cc::OpenedModel joined;
  std::string error;
  if (!gc::join_parts(files, parts, names, joined, error, &book) || joined.skins.empty())
    return false;
  out = gc::held_from_morph(joined.morph, gc::Palette{}, 0);
  out.skin.image = std::move(joined.skins[0]);
  out.skin.glow.clear();
  out.flame.clear();
  const std::vector<uint8_t>& rgba = out.skin.image.rgba;
  out.skin.shine.resize(rgba.size() / 4);
  for (size_t i = 0; i < out.skin.shine.size(); ++i)
    out.skin.shine[i] = gc::skin_shine(rgba[i * 4], rgba[i * 4 + 1], rgba[i * 4 + 2]);
  q3_edge_strips(out);
  return true;
}

}  // namespace

void q3_edge_strips(ge::viewmodel::HeldModel& gun) {
  if (gun.frames.empty()) return;
  const std::vector<float>& rest = gun.frames[0].positions;
  const auto at = [](const std::vector<float>& v, size_t i) {
    return sh::Vec3f{v[i * 3], v[i * 3 + 1], v[i * 3 + 2]};
  };
  // The corners that stand in one place are one, however many skins or smooth groups meet there.
  std::map<std::array<int32_t, 3>, uint32_t> places;
  std::vector<uint32_t> place(gun.vertex_count());
  for (uint32_t v = 0; v < place.size(); ++v) {
    const sh::Vec3f p = at(rest, v);
    const auto cell = [](float x) { return int32_t(std::lround(x * 1e5f)); };
    place[v] = places.try_emplace({cell(p.x), cell(p.y), cell(p.z)}, v).first->second;
  }
  struct Side {
    uint32_t a, b, far;  // the edge's corners and the triangle's third, in its own order
  };
  std::map<std::pair<uint32_t, uint32_t>, std::vector<Side>> edges;
  for (size_t t = 0; t + 2 < gun.indices.size(); t += 3) {
    for (size_t k = 0; k < 3; ++k) {
      const Side s{gun.indices[t + k], gun.indices[t + (k + 1) % 3], gun.indices[t + (k + 2) % 3]};
      edges[std::minmax(place[s.a], place[s.b])].push_back(s);
    }
  }
  const auto unit = [](sh::Vec3f v) {
    const float n = sh::length(v);
    return n > 0 ? v * (1 / n) : v;
  };
  // A side's way out, and its way in from the edge no farther than a third of the triangle.
  struct Lie {
    sh::Vec3f out, in;
  };
  const auto lie = [&](const std::vector<float>& p, const std::vector<float>& n, const Side& s) {
    const sh::Vec3f a = at(p, s.a), along = unit(at(p, s.b) - a), to = at(p, s.far) - a;
    const sh::Vec3f in = to - along * sh::dot(to, along);
    sh::Vec3f out = unit(sh::cross(along, in));
    if (sh::dot(out, at(n, s.a) + at(n, s.b) + at(n, s.far)) < 0) out = out * -1.0f;
    return Lie{out, unit(in) * std::min(kStripWide, sh::length(in) / 3)};
  };
  std::vector<std::pair<Side, Side>> sharp;
  for (const auto& [ends, sides] : edges) {
    if (sides.size() != 2 || ends.first == ends.second) continue;
    const Lie one = lie(rest, gun.frames[0].normals, sides[0]);
    const Lie two = lie(rest, gun.frames[0].normals, sides[1]);
    if (sh::dot(one.out, two.out) < kStripSharp) sharp.push_back({sides[0], sides[1]});
  }
  const auto put = [](std::vector<float>& v, size_t i, sh::Vec3f p) {
    v[i * 3] = p.x;
    v[i * 3 + 1] = p.y;
    v[i * 3 + 2] = p.z;
  };
  // Six corners an edge: its two ends out on the side of `one`, on the ridge, on the side of `two`.
  const size_t first = gun.vertex_count(), count = first + sharp.size() * 6;
  if (!gun.uv.empty()) gun.uv.resize(count * 2);
  if (!gun.colour.empty()) gun.colour.resize(count * 3);
  for (size_t e = 0; e < sharp.size(); ++e) {
    const Side& one = sharp[e].first;
    const uint32_t v = uint32_t(first + e * 6);
    // Two bands with the ridge between, wound as `one`.
    for (const uint32_t k : {2, 3, 1, 2, 1, 0, 4, 5, 3, 4, 3, 2}) gun.indices.push_back(v + k);
    for (uint32_t k = 0; k < 6; ++k) {
      const uint32_t from = k % 2 == 0 ? one.a : one.b;
      for (uint32_t c = 0; c < 2 && !gun.uv.empty(); ++c)
        gun.uv[(v + k) * 2 + c] = gun.uv[from * 2 + c];
      if (!gun.colour.empty()) put(gun.colour, v + k, at(gun.colour, from));
    }
  }
  for (ge::viewmodel::HeldFrame& f : gun.frames) {
    f.positions.resize(count * 3);
    f.normals.resize(count * 3);
    for (size_t e = 0; e < sharp.size(); ++e) {
      const auto& [one, two] = sharp[e];
      const Lie i = lie(f.positions, f.normals, one), j = lie(f.positions, f.normals, two);
      const sh::Vec3f ridge = unit(i.out + j.out);
      const sh::Vec3f off[3] = {i.in + i.out * kStripLift, ridge * kStripLift,
                                j.in + j.out * kStripLift};
      const sh::Vec3f out[3] = {i.out, ridge, j.out};
      for (size_t k = 0; k < 6; ++k) {
        const size_t v = first + e * 6 + k;
        put(f.positions, v, at(f.positions, k % 2 == 0 ? one.a : one.b) + off[k / 2]);
        put(f.normals, v, out[k / 2]);
      }
    }
  }
}

bool q3_glass_guns(const cc::SearchPath& files, std::vector<ge::viewmodel::HeldModel>& out) {
  out.clear();
  const cc::MaterialSet materials = cc::open_materials(files);
  std::vector<ge::viewmodel::HeldModel> guns(static_cast<size_t>(gc::kQ3TeamArenaWeaponCount));
  bool any = false;
  const auto table = gc::q3_items(true);
  for (int32_t w = gc::kQ3Gauntlet; w < gc::kQ3TeamArenaWeaponCount; ++w) {
    const int32_t row = gc::q3_find_item(gc::kQ3ItemWeapon, w, true);
    if (row <= 0) continue;
    any = join_gun(files, table[size_t(row)].models[0], materials.book, guns[size_t(w)]) || any;
  }
  if (any) out = std::move(guns);
  return any;
}

ge::viewmodel::Placement q3_gun_placement(const mo::TagPose& gun, sh::Vec3f eye,
                                          const sh::ViewAxes& view) {
  ge::viewmodel::Placement p;
  const sh::Vec3f across[3] = {view.right, view.up, view.forward};
  const auto along = [](const std::array<float, 3>& v, const sh::Vec3f& a) {
    return double(v[0]) * a.x + double(v[1]) * a.y + double(v[2]) * a.z;
  };
  const std::array<float, 3> off{gun.origin[0] - eye.x, gun.origin[1] - eye.y,
                                 gun.origin[2] - eye.z};
  // The held frame is right, up and forward; the gun's axes are forward, left and up.
  for (size_t r = 0; r < 3; ++r) {
    p.m[r * 4] = -along(gun.axis[1], across[r]);
    p.m[r * 4 + 1] = along(gun.axis[2], across[r]);
    p.m[r * 4 + 2] = along(gun.axis[0], across[r]);
    p.m[r * 4 + 3] = along(off, across[r]) * ge::brush::kUnitM;
  }
  return p;
}

void q3_barrel_frames(float degrees, int& a, int& b, double& t) {
  const double turn = double(degrees) / 360.0;
  const double at = (turn - std::floor(turn)) * kQ3BarrelTurns;
  a = int(at) % kQ3BarrelTurns;
  b = (a + 1) % kQ3BarrelTurns;
  t = at - std::floor(at);
}

}  // namespace shooters_edge::client
