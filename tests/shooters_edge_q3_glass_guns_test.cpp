// Quake III Arena's own guns as held models, drawn as glass while the player is unseen
// (games/q3/client/q3_glass_guns.hpp).
//
// ge:summary The third game's guns joined as held models, their barrels' turns, their placement
// ge:keywords q3_glass_guns q3_gun_placement q3_barrel_frames glass-gun invisibility barrel-spin
// ge:skill shooter held-weapons
#include "shooters_edge/games/q3/client/q3_glass_guns.hpp"

#include <array>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "assets/tga.hpp"
#include "bsp/map.hpp"
#include "check.hpp"
#include "morph/write.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "vfs/zip.hpp"

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace mo = ge::morph;

namespace {

bool near(double a, double b, double by = 1e-3) { return std::abs(a - b) < by; }

mo::Model part(const char* skin, bool barrel_tag) {
  mo::Model m = mo::sample_model();
  m.skins.clear();
  m.skin_paths = {skin};
  if (barrel_tag) {
    m.tag_names = {"tag_barrel"};
    for (mo::Frame& f : m.frames) f.tags = {mo::TagPose{{12, 0, 0}, {}}};
    for (mo::Frame& f : m.frames) f.tags[0].axis = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
  }
  return m;
}

// The machine gun with its barrel and the shotgun, which has none.
cc::SearchPath two_guns() {
  const auto image = ge::assets::encode_tga({4, 4, std::vector<uint8_t>(64, 90)});
  const std::string mg = "models/weapons2/machinegun/machinegun",
                    sg = "models/weapons2/shotgun/shotgun";
  const std::vector<std::pair<std::string, std::vector<uint8_t>>> in = {
      {mg + ".md3", mo::write_model3(part("models/m.tga", true))},
      {mg + "_barrel.md3", mo::write_model3(part("models/m.tga", false))},
      {sg + ".md3", mo::write_model3(part("models/s.tga", false))},
      {"models/m.tga", image},
      {"models/s.tga", image}};
  cc::SearchPath f;
  std::string error;
  CHECK_MSG(cc::add_archive(f, "pak0.pk3", ge::vfs::write_stored_zip(in), error), error);
  return f;
}

}  // namespace

TEST(the_guns_the_files_hold_are_held_models_by_weapon_number_and_a_barrel_has_its_turns) {
  std::vector<ge::viewmodel::HeldModel> guns(3);
  CHECK(!cl::q3_glass_guns({}, guns) && guns.empty());
  CHECK(cl::q3_glass_guns(two_guns(), guns));
  CHECK(guns.size() == size_t(gc::kQ3TeamArenaWeaponCount));
  if (guns.size() != size_t(gc::kQ3TeamArenaWeaponCount)) return;
  const auto& mg = guns[size_t(gc::kQ3Machinegun)];
  const auto& sg = guns[size_t(gc::kQ3Shotgun)];
  CHECK(mg.frames.size() == size_t(cl::kQ3BarrelTurns) && sg.frames.size() == 1);
  CHECK(mg.skin.image.width > 0 && !mg.indices.empty());
  CHECK(mg.vertex_count() == 2 * sg.vertex_count());
  CHECK(guns[size_t(gc::kQ3Railgun)].frames.empty());
  if (mg.frames.size() != size_t(cl::kQ3BarrelTurns)) return;
  // The gun stands still as its barrel goes round; half a turn brings the barrel to its other side.
  // (The files' own corners come first, the gun's and then the barrel's, the edges' strips after.)
  const size_t n = size_t(mo::sample_model().vertex_count()) * 3;
  CHECK(sg.frames[0].positions.size() > n);
  bool still = true, round = true;
  const auto& rest = mg.frames[0].positions;
  const auto& half = mg.frames[size_t(cl::kQ3BarrelTurns / 2)].positions;
  for (size_t k = 0; k < n; ++k) still = still && near(rest[k], half[k], 1e-5);
  for (size_t v = n / 3; v < 2 * n / 3; ++v)
    round = round && near(rest[v * 3], -half[v * 3]) && near(rest[v * 3 + 1], -half[v * 3 + 1]) &&
            near(rest[v * 3 + 2], half[v * 3 + 2]);
  CHECK(still);
  CHECK(round);
}

TEST(a_turning_barrel_is_drawn_between_the_two_turns_it_is_at) {
  int a = -1, b = -1;
  double t = -1;
  const float step = 360.0f / cl::kQ3BarrelTurns;
  cl::q3_barrel_frames(2.5f * step, a, b, t);
  CHECK(a == 2 && b == 3 && near(t, 0.5));
  cl::q3_barrel_frames(-0.25f * step, a, b, t);  // the last turn runs into the first
  CHECK(a == cl::kQ3BarrelTurns - 1 && b == 0 && near(t, 0.75));
}

TEST(a_gun_is_placed_in_the_view_where_the_game_holds_it_in_the_world) {
  // Looking along +y from (100, 200, 50), the gun 20 ahead, 8 right and 6 down, turned as the view.
  const ge::shooter::ViewAxes view = ge::shooter::angle_vectors({0, 90, 0});
  mo::TagPose gun;
  gun.origin = {108, 220, 44};
  gun.axis = {{{view.forward.x, view.forward.y, view.forward.z},
               {-view.right.x, -view.right.y, -view.right.z},
               {view.up.x, view.up.y, view.up.z}}};
  const ge::viewmodel::Placement p = cl::q3_gun_placement(gun, {100, 200, 50}, view);
  // A point 0.1 m right, 0.2 up and 0.3 ahead of the gun's origin, in the held frame.
  const float in[3] = {0.1f, 0.2f, 0.3f};
  float out[3];
  ge::viewmodel::place_point(p, in, out);
  const double u = ge::bsp::kUnitM;
  CHECK(near(out[0], 8 * u + 0.1) && near(out[1], -6 * u + 0.2) && near(out[2], 20 * u + 0.3));
}
