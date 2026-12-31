// Another game's names and icons in Quake III Arena's HUD (q3_worn_names.hpp).
//
// ge:summary Another game's names and icons in Quake III Arena's weapon bar and pickup line
// ge:keywords q3 q3_worn_names cr_items sv_wear weapon-icon pickup-icon remix-names
// ge:skill ui classic
// ge:test tests/shooters_edge_thing_labels_test.cpp
#include "shooters_edge/games/q3/client/q3_worn_names.hpp"

#include <cstddef>
#include <string_view>

#include "shooters_edge/classic/thing_picture.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_worn_items.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/profiles/thing_labels.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace shooters_edge::client {

namespace {

namespace cl = ge::classic;

profiles::ThingLabel arm_label(const server::Q3Wear& wear, int weapon) {
  if (weapon < 0 || weapon >= cl::kQ3WeaponCount) return {};
  const profiles::WeaponRow* row = wear.arm[weapon];
  if (row == nullptr) return {};
  return profiles::thing_label(row->view, 0, server::lent_things(wear.id));
}

// The name `icon` is drawn by, in the HUD's square; empty when its game's files are not here.
std::string drawn_as(Q3HudArt& art, std::string_view icon) {
  std::string name = cl::squared_name(icon);
  return !name.empty() && q3_hud_picture(art, name) != nullptr ? name : std::string();
}

}  // namespace

void q3_worn_names(const server::Q3Wear* wear, int pickup_item, Q3HudArt& art, Q3WornNames& kept,
                   hud::Q3HudInput& in) {
  if (wear == nullptr) return;
  if (kept.wear != wear) {
    kept = {};
    kept.wear = wear;
    for (int w = 1; w < cl::kQ3TeamArenaWeaponCount && w < hud::kQ3HudSlots; ++w) {
      const auto at = static_cast<size_t>(w);
      const profiles::ThingLabel label = arm_label(*wear, w);
      kept.weapon[at] =
          wear->own[w].empty() ? std::string(label.name) : profiles::own_title(wear->own[w]);
      kept.icon[at] = drawn_as(art, label.icon);
    }
  }
  for (size_t w = 0; w < kept.weapon.size(); ++w) {
    if (!kept.weapon[w].empty()) in.weapon_name[w] = kept.weapon[w];
    if (kept.icon[w].empty()) continue;
    in.weapon_icon[w] = kept.icon[w];
    in.ammo_model[w] = {};  // the picture stands beside the rounds: its box is another weapon's
  }

  const auto items = cl::q3_items(true);
  if (pickup_item <= 0 || static_cast<size_t>(pickup_item) >= items.size()) return;
  const cl::Q3Item& item = items[static_cast<size_t>(pickup_item)];
  kept.pickup.clear();
  kept.pickup_icon.clear();
  const cl::Q3WornItem* place = cl::q3_worn_item(wear->items, item.class_name);
  if (item.kind == cl::kQ3ItemWeapon && item.tag > 0 && item.tag < hud::kQ3HudSlots) {
    kept.pickup = kept.weapon[static_cast<size_t>(item.tag)];
    kept.pickup_icon = kept.icon[static_cast<size_t>(item.tag)];
  } else if (place != nullptr && place->model != "-") {
    if (wear->id == cl::kOwnThings) {
      kept.pickup = profiles::own_title(place->model);
    } else {
      const profiles::ThingLabel label =
          profiles::thing_label(place->model, place->skin, server::lent_things(wear->id));
      kept.pickup = label.name;
      kept.pickup_icon = drawn_as(art, label.icon);
    }
  }
  if (!kept.pickup.empty()) in.pickup_name = kept.pickup;
  if (!kept.pickup_icon.empty()) in.pickup_icon = kept.pickup_icon;
}

}  // namespace shooters_edge::client
