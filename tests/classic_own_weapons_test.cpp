// Our own weapons and ammunition boxes for QuakeWorld
// (games/shooters_edge/classic/own_weapons.hpp): the built set read from the content folder, each
// thing the size and place the game needs it, and the names they stand in for.
//
// ge:summary Tests our own floor weapons and ammo boxes: the set, sizes, places, names, refusals
// ge:keywords test own-weapons r_weapon_models forge items floor-weapon ammo-box carried
// ge:skill classic testing
#include <cmath>
#include <string>

#include "check.hpp"
#include "shooters_edge/classic/own_weapons.hpp"

namespace cl = ge::classic;
namespace mo = ge::morph;

namespace {

const cl::OwnWeapons& forge() {
  std::string error;
  const cl::OwnWeapons* i = cl::own_weapons("forge", &error);
  CHECK_MSG(i != nullptr, error);
  static const cl::OwnWeapons none;
  return i != nullptr ? *i : none;
}

}  // namespace

TEST(the_set_holds_every_weapon_and_box_under_one_picture) {
  const cl::OwnWeapons& s = forge();
  for (const std::string_view name : cl::kOwnWeaponNames) {
    const auto m = s.models.find(name);
    CHECK_MSG(m != s.models.end(), std::string(name));
    if (m == s.models.end()) continue;
    CHECK(m->second.frames.size() == 1);
    const size_t most = name.ends_with("_small") || name.ends_with("_large") ? 2700 : 2300;
    const size_t triangles = m->second.indices.size() / 3;
    CHECK_MSG(triangles > 100 && triangles <= most, std::string(name));
  }
  CHECK(s.models.size() == cl::kOwnWeaponNames.size());
}

TEST(the_set_says_what_it_is_made_of) {
  const cl::OwnWeapons& items = forge();
  const auto& colour = items.picture.whole.image;
  for (const auto* p : {&items.normal, &items.surface, &items.emissive}) {
    CHECK(p->width == colour.width);
    CHECK(p->height == colour.height);
  }
  // Wood and leather are matt and no metal, worn iron is metal: the picture holds both.
  size_t metal = 0, plain = 0;
  for (size_t i = 0; i + 3 < items.surface.rgba.size(); i += 4) {
    metal += items.surface.rgba[i + 2] > 200 ? 1 : 0;
    plain += items.surface.rgba[i + 2] < 30 && items.surface.rgba[i + 1] > 100 ? 1 : 0;
  }
  CHECK(metal > 1000);
  CHECK(plain > 1000);
}

TEST(a_floor_weapon_turns_about_its_middle_over_the_ground) {
  for (const char* path : {"progs/g_shot.mdl", "progs/g_nail.mdl", "progs/g_nail2.mdl",
                           "progs/g_rock.mdl", "progs/g_rock2.mdl", "progs/g_light.mdl"}) {
    mo::Model m;
    CHECK_MSG(cl::own_weapon_model(forge(), path, {}, m), std::string(path));
    if (m.frames.empty()) continue;
    const mo::Frame& f = m.frames[0];
    CHECK(std::fabs(f.min[0] + f.max[0]) < 0.01f && std::fabs(f.min[1] + f.max[1]) < 0.01f);
    CHECK(std::fabs(f.min[2] - float(cl::kOwnHoverUnits)) < 0.01f);
    const float along = f.max[0] - f.min[0], across = f.max[1] - f.min[1];
    CHECK_MSG(along > 16 && along < 40 && along > 1.5f * across,
              std::string(path) + ": " + std::to_string(along) + " along, " +
                  std::to_string(across) + " across");
  }
}

TEST(a_box_fills_the_square_its_corner_starts) {
  // The game's boxes are picked up in a 32 unit square from the entity's corner; ours stands in the
  // middle of it, on the ground, and never past it.
  for (const char* kind : {"shell", "nail", "rock", "batt"}) {
    float size[2] = {0, 0};
    for (const int large : {0, 1}) {
      mo::Model m;
      const std::string path = std::string("maps/b_") + kind + char('0' + large) + ".bsp";
      CHECK_MSG(cl::own_weapon_model(forge(), path, {}, m), path);
      if (m.frames.empty()) continue;
      const mo::Frame& f = m.frames[0];
      for (int k = 0; k < 2; k++) CHECK_MSG(f.min[size_t(k)] >= 0 && f.max[size_t(k)] <= 32, path);
      CHECK(std::fabs(f.min[2]) < 0.01f);
      size[large] = (f.max[0] - f.min[0]) * (f.max[1] - f.min[1]) * f.max[2];
    }
    CHECK_MSG(size[1] > size[0] * 1.2f, std::string(kind));  // told apart by size
  }
}

TEST(only_the_games_own_names_are_taken) {
  mo::Model m;
  CHECK(!cl::own_weapon_model(forge(), "progs/armor.mdl", {}, m));
  CHECK(!cl::own_weapon_model(forge(), "maps/b_bh25.bsp", {}, m));
  CHECK(!cl::own_weapon_model(forge(), "progs/w_rock2.mdl", {}, m));  // carried by no one
}

TEST(the_games_own_style_reads_nothing_and_an_unknown_one_says_why) {
  std::string error;
  CHECK(cl::own_weapons("classic", &error) == nullptr && error.empty());
  CHECK(cl::own_weapons("nothing_built", &error) == nullptr && !error.empty());
}
