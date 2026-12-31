// ge:summary Quake III Arena's own guns joined as held models, and where the game holds them
// ge:keywords q3_glass_guns q3_gun_placement q3_barrel_frames glass-gun invisibility cloak
// ge:skill held-weapons morph
// ge:test tests/shooters_edge_q3_glass_guns_test.cpp
#include "shooters_edge/games/q3/client/q3_glass_guns.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

#include "bsp/map.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/enhance/weapons.hpp"
#include "shooters_edge/classic/held_parts.hpp"
#include "shooters_edge/client/held/glass_edges.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"

namespace shooters_edge::client {

namespace {

namespace cc = ge::classic::content;
namespace gc = ge::classic;
namespace mo = ge::morph;
namespace sh = ge::shooter;

constexpr float kTurnStep = 360.0f / kQ3BarrelTurns;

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
bool join_gun(const cc::SearchPath& files, std::string_view name, const ge::bsp::MaterialBook& book,
              ge::viewmodel::HeldModel& out) {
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
  glass_edges(out);
  return true;
}

}  // namespace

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
    p.m[r * 4 + 3] = along(off, across[r]) * ge::bsp::kUnitM;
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
