// Our own weapons and items in numbers (games/shooters_edge/classic/own_arsenal.hpp): every row
// belongs to a thing we have built, and the numbers keep the promises the table's header makes.
//
// ge:summary Tests our own arsenal's table: a model a row, and each weapon's use of its own
// ge:keywords test own-arsenal kownarms kownhealth kownarmour own-items points-a-second
// ge:skill classic testing
#include <algorithm>
#include <string>

#include "check.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"

namespace cl = ge::classic;

namespace {
double a_second(std::string_view name) {
  const cl::OwnArm* a = cl::own_arm(name);
  CHECK_MSG(a != nullptr, std::string(name));
  return a == nullptr ? 0 : static_cast<double>(a->damage) * a->count / a->refire_s;
}
}  // namespace

TEST(every_row_is_a_thing_we_have_built) {
  std::string error;
  const cl::OwnItems* items = cl::own_items("vitals", &error);
  CHECK_MSG(items != nullptr, error);
  const cl::OwnWeapons* weapons = cl::own_weapons(&error);
  CHECK_MSG(weapons != nullptr, error);
  if (items == nullptr || weapons == nullptr) return;
  for (const cl::OwnHealthRow& h : cl::kOwnHealth)
    CHECK_MSG(items->find(h.name) != nullptr, std::string(h.name));
  for (const cl::OwnArmourRow& a : cl::kOwnArmour)
    CHECK_MSG(items->find(a.name) != nullptr, std::string(a.name));
  for (const cl::OwnArm& w : cl::kOwnArms)  // the axe never lies on a floor
    CHECK_MSG(w.ammo == cl::OwnAmmoKind::none || weapons->models.contains(std::string(w.name)),
              std::string(w.name));
}

TEST(what_a_weapon_and_a_box_hold_can_be_carried_and_fired) {
  for (const cl::OwnArm& w : cl::kOwnArms) {
    CHECK(w.refire_s > 0);
    if (w.ammo == cl::OwnAmmoKind::none) continue;
    const cl::OwnAmmoRow* ammo = cl::own_ammo(w.ammo);
    CHECK(ammo != nullptr && w.cost > 0 && w.found_with >= w.cost && w.found_with <= ammo->most);
  }
  for (const cl::OwnAmmoRow& a : cl::kOwnAmmo) CHECK(a.box > 0 && a.box * 2 <= a.most);
  for (const cl::OwnArmourRow& a : cl::kOwnArmour) CHECK(a.points <= cl::kOwnArmourMost);
  for (const cl::OwnHealthRow& h : cl::kOwnHealth)
    CHECK(h.limit == cl::kOwnHealthFull || h.limit == cl::kOwnHealthOver);
  CHECK(cl::own_arm("railgun") == nullptr && cl::own_ammo(cl::OwnAmmoKind::none) == nullptr);
}

// Side by side in one game, the second of a pair is the stronger and spends more.
TEST(each_of_a_pair_has_its_own_use) {
  CHECK(a_second("double_shotgun") > a_second("shotgun"));
  CHECK(a_second("heavy_nailgun") > a_second("nailgun"));
  const cl::OwnArm *one = cl::own_arm("shotgun"), *two = cl::own_arm("double_shotgun");
  CHECK(one->spread < two->spread && one->cost < two->cost);
  double most = 0;
  for (const cl::OwnArm& w : cl::kOwnArms)
    most = std::max(most, static_cast<double>(w.damage) * w.count / w.refire_s);
  CHECK(most == a_second("lightning_gun"));  // nothing out-damages the one that must be held on
}
