// What the tests of Shooter's Edge's HUDs share (shooters_edge_hud*_test.cpp): the HUD in the
// classic look, the free set, a status in arms, the classic set's picture names.
//
// ge:summary Shared by the HUD tests: a classic HUD, the free set, an armed status, picture names
// ge:keywords test hud classic_hud armed classic_names fixtures
// ge:skill ui testing
#pragma once

#include <string>
#include <vector>

#include "hud/layout.hpp"
#include "shooters_edge/hud/art.hpp"
#include "shooters_edge/hud/layout.hpp"

namespace hud_test {

namespace se = shooters_edge::hud;
namespace gh = ge::hud;
namespace ui = ge::ui;

// The HUD in the classic look (the status bar), as a classic game opens it.
inline se::Hud classic_hud() {
  se::Hud hud = se::make_hud();
  hud.look = "classic";
  return hud;
}

inline const se::HudArt& art() {
  static const se::HudArt kArt = [] {
    se::HudArt a = se::free_art();
    a.finish();
    return a;
  }();
  return kArt;
}

inline const gh::Content& content(se::Hud& hud, const char* id) {
  return hud.layout.content(hud.layout.find(id));
}

inline std::vector<gh::Placed> draw(se::Hud& hud, int w, int h) {
  const gh::Style st = se::hud_style();
  ui::DrawList dl;
  dl.begin(w, h);
  return hud.layout.draw(dl, hud.layout.frame(w, h, st), st);
}

inline se::Status armed() {
  se::Status s;
  s.t = 10;
  s.health = 64, s.armour = 87, s.armour_class = se::ArmourClass::medium;
  s.ammo = {34, 112, 23, 45};
  s.weapon = se::Weapon::rocket_launcher;
  s.owned = 0x7f;
  s.key_gold = true;
  s.power_s[3] = 12;
  s.frags = 3;
  return s;
}

// Every picture name of the classic set, as the pack names them.
inline std::vector<std::string> classic_names() {
  std::vector<std::string> names = {"sbar",        "ibar",      "disc",      "face_invis",
                                    "face_invul2", "face_inv2", "face_quad", "conchars",
                                    "sb_shells",   "sb_nails",  "sb_rocket", "sb_cells"};
  for (int k = 1; k <= 3; ++k) names.push_back("sb_armor" + std::to_string(k));
  for (int k = 1; k <= 5; ++k) {
    names.push_back("face" + std::to_string(k));
    names.push_back("face_p" + std::to_string(k));
  }
  for (const char* g :
       {"shotgun", "sshotgun", "nailgun", "snailgun", "rlaunch", "srlaunch", "lightng"}) {
    names.push_back(std::string("inv_") + g);
    names.push_back(std::string("inv2_") + g);
    for (int f = 1; f <= 5; ++f) names.push_back("inva" + std::to_string(f) + "_" + g);
  }
  for (const char* n : {"sb_key1", "sb_key2", "sb_invis", "sb_invuln", "sb_suit", "sb_quad"})
    names.emplace_back(n);
  for (int k = 1; k <= 4; ++k) names.push_back("sb_sigil" + std::to_string(k));
  for (const char* d : {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "minus"}) {
    names.push_back(std::string("num_") + d);
    names.push_back(std::string("anum_") + d);
  }
  return names;
}

}  // namespace hud_test
