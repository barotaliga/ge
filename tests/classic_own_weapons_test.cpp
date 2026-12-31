// Our own weapons and ammunition boxes for QuakeWorld
// (games/shooters_edge/classic/own_weapons.hpp): the built set read from the content folder, each
// thing the size and place the game needs it, and the names they stand in for.
//
// ge:summary Tests our own floor weapons and ammo boxes: the set, sizes, places, names, refusals
// ge:keywords test own-weapons cr_items forge items floor-weapon ammo-box carried
// ge:skill classic testing
#include <cmath>
#include <iterator>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "shooters_edge/classic/own_weapons.hpp"

namespace cl = ge::classic;
namespace mo = ge::morph;

namespace {

const cl::OwnWeapons& forge() {
  std::string error;
  const cl::OwnWeapons* i = cl::own_weapons(&error, true);  // with the mission packs' things
  CHECK_MSG(i != nullptr, error);
  static const cl::OwnWeapons none;
  return i != nullptr ? *i : none;
}

}  // namespace

TEST(the_set_holds_every_weapon_box_and_shot_a_sheet_a_file) {
  const cl::OwnWeapons& s = forge();
  std::vector<cl::OwnWeaponFile> files(std::begin(cl::kOwnWeaponFiles),
                                       std::end(cl::kOwnWeaponFiles));
  files.insert(files.end(), std::begin(cl::kOwnPackFiles), std::end(cl::kOwnPackFiles));
  size_t all = 0;
  for (size_t file = 0; file < files.size(); file++)
    for (const std::string_view name : files[file].names) {
      all++;
      const auto m = s.things.find(name);
      CHECK_MSG(m != s.things.end(), std::string(name));
      if (m == s.things.end()) continue;
      CHECK_MSG(m->second.sheet == file, std::string(name));
      CHECK(m->second.model.frames.size() == 1);
      const bool box = name.ends_with("_small") || name.ends_with("_large");
      const size_t most = box ? 2800 : name.starts_with("shot_") ? 900 : 2300;
      const size_t triangles = m->second.model.indices.size() / 3;
      CHECK_MSG(triangles > 50 && triangles <= most,
                std::string(name) + ": " + std::to_string(triangles));
    }
  CHECK(s.things.size() == all && s.sheets.size() == files.size());
}

TEST(each_sheet_says_what_it_is_made_of) {
  for (const cl::OwnSheet& sheet : forge().sheets) {
    const auto& colour = sheet.picture.whole.image;
    for (const auto* p : {&sheet.normal, &sheet.surface, &sheet.emissive}) {
      CHECK(p->width == colour.width);
      CHECK(p->height == colour.height);
    }
    CHECK(sheet.texels_a_metre > 0);
    // Wood and leather are matt and no metal, worn iron is metal: the picture holds both.
    size_t metal = 0, plain = 0;
    for (size_t i = 0; i + 3 < sheet.surface.rgba.size(); i += 4) {
      metal += sheet.surface.rgba[i + 2] > 200 ? 1 : 0;
      plain += sheet.surface.rgba[i + 2] < 30 && sheet.surface.rgba[i + 1] > 100 ? 1 : 0;
    }
    CHECK(metal > 1000);
    CHECK(plain > 1000);
  }
}

TEST(what_flies_is_as_long_as_its_kind_and_flies_nose_first_about_its_middle) {
  // content/models/SPEC.md "What flies": each one's length in units, least and most.
  const struct {
    const char* path;
    const char* item;
    float least, most;
  } kFlies[] = {
      {"progs/missile.mdl", "shot_rocket", 18, 22},
      {"progs/grenade.mdl", "shot_bomb", 9, 13},
      {"progs/spike.mdl", "shot_nail", 10, 13},
      {"progs/s_spike.mdl", "shot_spike", 14, 18},
      {"models/objects/rocket/tris.md2", "shot_rocket", 18, 22},
      {"models/objects/grenade/tris.md2", "shot_bomb", 9, 13},
      {"models/objects/grenade2/tris.md2", "shot_grenade", 11, 14},
      {"models/weapons/grapple/hook/tris.md2", "shot_hook", 13, 18},
      {"models/ctf/segment/tris.md2", "shot_links", 30, 33},  // a step of client/effects/chain.hpp
  };
  for (const auto& k : kFlies) {
    mo::Model m, named;
    size_t sheet = 0, again = 0;
    CHECK_MSG(cl::own_weapon_model(forge(), k.path, {}, m, sheet), std::string(k.path));
    CHECK(cl::own_weapon_named(forge(), k.item, cl::OwnPlace::flying, 0, named, again));
    CHECK(sheet == again && m.indices.size() == named.indices.size());
    if (m.frames.empty()) continue;
    const mo::Frame& f = m.frames[0];
    const float along = f.max[0] - f.min[0];
    CHECK_MSG(along >= k.least && along <= k.most,
              std::string(k.path) + ": " + std::to_string(along));
    CHECK(along > 1.5f * (f.max[1] - f.min[1]) && along > 1.5f * (f.max[2] - f.min[2]));
    // What is thrown turns about its body, its fuse or cord standing out behind.
    const bool thrown =
        k.item == std::string_view("shot_bomb") || k.item == std::string_view("shot_grenade");
    // The hook's origin stands on the wall it bites, its point a hand ahead inside it.
    if (k.item == std::string_view("shot_hook"))
      CHECK(f.max[0] > 2.5f && f.max[0] < 5 && f.min[0] < -8);
    else
      CHECK_MSG(std::fabs(f.min[0] + f.max[0]) < (thrown ? 0.2f : 0.12f) * along,
                std::string(k.path));
    CHECK(m.flags == 0);  // its trail is the weapon's, not the file's
  }
}

TEST(a_floor_weapon_turns_about_its_middle_over_the_ground) {
  for (const char* path : {"progs/g_shot.mdl", "progs/g_nail.mdl", "progs/g_nail2.mdl",
                           "progs/g_rock.mdl", "progs/g_rock2.mdl", "progs/g_light.mdl",
                           "progs/g_laserg.mdl", "progs/g_hammer.mdl", "progs/g_prox.mdl"}) {
    mo::Model m;
    size_t sheet = 0;
    CHECK_MSG(cl::own_weapon_model(forge(), path, {}, m, sheet), std::string(path));
    if (m.frames.empty()) continue;
    const mo::Frame& f = m.frames[0];
    CHECK(std::fabs(f.min[0] + f.max[0]) < 0.01f && std::fabs(f.min[1] + f.max[1]) < 0.01f);
    CHECK(std::fabs(f.min[2] - float(cl::kOwnHoverUnits)) < 0.01f);
    const float along = f.max[0] - f.min[0], across = f.max[1] - f.min[1];
    CHECK_MSG(along > 15 && along < 40 && along > 1.4f * across,
              std::string(path) + ": " + std::to_string(along) + " along, " +
                  std::to_string(across) + " across");
  }
}

TEST(a_box_fills_the_square_its_corner_starts) {
  // The game's boxes are picked up in a 32 unit square from the entity's corner; ours stands in the
  // middle of it, on the ground, and never past it.
  for (const char* kind : {"shell", "nail", "rock", "batt", "lnail", "mrock", "plas"}) {
    float size[2] = {0, 0};
    for (const int large : {0, 1}) {
      mo::Model m;
      size_t sheet = 0;
      const std::string path = std::string("maps/b_") + kind + char('0' + large) + ".bsp";
      CHECK_MSG(cl::own_weapon_model(forge(), path, {}, m, sheet), path);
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
  size_t sheet = 0;
  CHECK(!cl::own_weapon_model(forge(), "progs/armor.mdl", {}, m, sheet));
  CHECK(!cl::own_weapon_model(forge(), "maps/b_bh25.bsp", {}, m, sheet));
  CHECK(!cl::own_weapon_model(forge(), "progs/w_rock2.mdl", {}, m, sheet));  // carried by no one
}

// Read by the first game that asks, so this runs first (the last in the file is): a game without a
// mission pack holds neither its things nor their pictures.
TEST(a_mission_packs_things_are_read_when_one_is_played) {
  std::string error;
  const cl::OwnWeapons* plain = cl::own_weapons(&error);
  CHECK_MSG(plain != nullptr, error);
  if (plain == nullptr) return;
  CHECK(plain->sheets.size() == std::size(cl::kOwnWeaponFiles));
  CHECK(!plain->things.contains("mine_launcher") && plain->things.contains("rocket_launcher"));
  const size_t sheet = plain->things.find("rocket_launcher")->second.sheet;
  const cl::OwnWeapons& whole = forge();
  CHECK(whole.things.contains("mine_launcher") && whole.things.contains("shot_mine"));
  // A thing keeps its sheet, so what a window has drawn stays right.
  CHECK(whole.things.find("rocket_launcher")->second.sheet == sheet);
}
