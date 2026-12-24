// Our own things on the status bar (own_art.hpp).
//
// ge:summary Changes a HUD set's guns, ammunition, armour and powers for pictures of our own things
// ge:keywords hud-art own-icons cr_items-se wear_own_things gun-flash
// ge:skill ui classic
// ge:test tests/classic_own_icons_test.cpp
#include "shooters_edge/hud/own_art.hpp"

#include <algorithm>
#include <array>
#include <string_view>

#include "shooters_edge/classic/own_icons.hpp"

namespace shooters_edge::hud {

namespace {

namespace ui = ge::ui;

// In the HUD's order (status.hpp's Weapon from its second, Ammo).
constexpr std::array<std::string_view, kGuns> kGunThings = {
    "shotgun",          "double_shotgun",  "nailgun",      "heavy_nailgun",
    "grenade_launcher", "rocket_launcher", "lightning_gun"};
constexpr std::array<std::string_view, kAmmoKinds> kAmmoThings = {"shells_small", "nails_small",
                                                                  "rockets_small", "cells_small"};
constexpr std::array<std::string_view, 3> kArmourThings = {"armour_light", "armour_medium",
                                                           "armour_heavy"};
// The cloak, the shield, the suit, the damage (status.hpp's Power).
constexpr std::array<std::string_view, kPowers> kPowerThings = {"power_veil", "power_ward",
                                                                "power_suit", "power_damage"};

// `img` `times` as bright with `warm` added to red and half of it to green, its shape kept.
ui::Image lit(ui::Image img, float times, float warm) {
  for (size_t i = 0; i + 3 < img.rgba.size(); i += 4)
    for (size_t c = 0; c < 3; c++) {
      const float add = 255 * warm * (c == 0 ? 1.0f : c == 1 ? 0.6f : 0.0f);
      img.rgba[i + c] =
          static_cast<uint8_t>(std::min(255.0f, static_cast<float>(img.rgba[i + c]) * times + add));
    }
  return img;
}

void wear(ui::Image& picture, std::string_view thing) {
  if (picture.empty()) return;
  if (ui::Image ours = ge::classic::own_icon(thing, picture.width, picture.height); !ours.empty())
    picture = std::move(ours);
}

}  // namespace

void wear_own_things(HudArt& art) {
  for (size_t k = 0; k < kGunThings.size(); k++) {
    if (art.gun[k].empty()) continue;
    const ui::Image ours =
        ge::classic::own_icon(kGunThings[k], art.gun[k].width, art.gun[k].height);
    if (ours.empty()) continue;
    art.gun[k] = lit(ours, 0.75f, 0);
    art.gun_lit[k] = lit(ours, 1.15f, 0.16f);
    for (size_t f = 0; f < art.gun_flash[k].size(); f++)
      art.gun_flash[k][f] = lit(ours, f % 2 == 0 ? 1.6f : 1.0f, f % 2 == 0 ? 0.3f : 0.1f);
  }
  for (size_t k = 0; k < kAmmoThings.size(); k++) wear(art.ammo[k], kAmmoThings[k]);
  for (size_t k = 0; k < kArmourThings.size(); k++) wear(art.armour[k], kArmourThings[k]);
  for (size_t k = 0; k < kPowerThings.size(); k++) wear(art.power[k], kPowerThings[k]);
}

}  // namespace shooters_edge::hud
