// Our own things as the HUD's pictures (own_icons.hpp).
//
// ge:summary Draws each of our weapons, boxes, armour, health and powers as a picture for a HUD
// ge:keywords own-icons hud-icon weapon-icon ammo-icon own_icon own_icon_of own_icon_rows
// ge:skill classic ui original-assets
// ge:test tests/classic_own_icons_test.cpp
#include "shooters_edge/classic/own_icons.hpp"

#include <algorithm>
#include <string>

#include "morph/overview_mesh.hpp"
#include "overview/mesh_picture.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"

namespace ge::classic {

namespace {

constexpr OwnIconRow kRows[] = {
    {"q1", "inv_shotgun", "shotgun"},
    {"q1", "inv_sshotgun", "double_shotgun"},
    {"q1", "inv_nailgun", "nailgun"},
    {"q1", "inv_snailgun", "heavy_nailgun"},
    {"q1", "inv_rlaunch", "grenade_launcher"},
    {"q1", "inv_srlaunch", "rocket_launcher"},
    {"q1", "inv_lightng", "lightning_gun"},
    {"q1", "sb_shells", "shells_small"},
    {"q1", "sb_nails", "nails_small"},
    {"q1", "sb_rocket", "rockets_small"},
    {"q1", "sb_cells", "cells_small"},
    {"q1", "sb_armor1", "armour_light"},
    {"q1", "sb_armor2", "armour_medium"},
    {"q1", "sb_armor3", "armour_heavy"},
    {"q1", "sb_invis", "power_veil"},
    {"q1", "sb_invuln", "power_ward"},
    {"q1", "sb_suit", "power_suit"},
    {"q1", "sb_quad", "power_damage"},
    // Scourge of Armagon's, then Dissolution of Eternity's, whose pictures of plasma and of many
    // rockets are named crosswise (games/q1/hud/q1_hud_items.cpp).
    {"q1", "inv_laser", "ricochet_gun"},
    {"q1", "inv_mjolnir", "power_saw"},
    {"q1", "inv_gren_prox", "grenade_launcher"},
    {"q1", "inv_prox_gren", "mine_launcher"},
    {"q1", "inv_prox", "mine_launcher"},
    {"q1", "sb_wsuit", "power_breath"},
    {"q1", "sb_eshld", "power_thorns"},
    {"q1", "r_lava", "nailgun"},
    {"q1", "r_superlava", "heavy_nailgun"},
    {"q1", "r_gren", "grenade_launcher"},
    {"q1", "r_multirock", "rocket_launcher"},
    {"q1", "r_plasma", "lightning_gun"},
    {"q1", "r_ammolava", "brands_small"},
    {"q1", "r_ammomulti", "pulses_small"},
    {"q1", "r_ammoplasma", "clusters_small"},
    {"q1", "r_shield1", "guard_parasol"},
    {"q1", "r_agrav1", "power_flight"},
    {"q2", "w_blaster", "pistol"},
    {"q2", "w_shotgun", "shotgun"},
    {"q2", "w_sshotgun", "double_shotgun"},
    {"q2", "w_machinegun", "machine_gun"},
    {"q2", "w_chaingun", "minigun"},
    {"q2", "w_glauncher", "grenade_launcher"},
    {"q2", "w_rlauncher", "rocket_launcher"},
    {"q2", "w_hyperblaster", "plasma_rifle"},
    {"q2", "w_railgun", "railgun"},
    {"q2", "w_bfg", "room_clearer"},
    {"q2", "a_shells", "shells_small"},
    {"q2", "a_bullets", "bullets_small"},
    {"q2", "a_cells", "cells_small"},
    {"q2", "a_grenades", "hand_grenade"},
    {"q2", "a_rockets", "rockets_small"},
    {"q2", "a_slugs", "slugs_small"},
    {"q2", "i_jacketarmor", "armour_light"},
    {"q2", "i_combatarmor", "armour_medium"},
    {"q2", "i_bodyarmor", "armour_heavy"},
    {"q2", "i_health", "health_small"},
    {"q2", "p_quad", "power_damage"},
    {"q2", "p_invulnerability", "power_ward"},
    {"q2", "p_silencer", "power_hush"},
    {"q2", "p_rebreather", "power_breath"},
    {"q2", "p_envirosuit", "power_suit"},
    {"q2", "i_powerscreen", "guard_screen"},
    {"q2", "i_powershield", "guard_parasol"},
    {"q2", "p_adrenaline", "heal_cuff"},
    {"q2", "p_bandolier", "load_yoke"},
    {"q2", "i_pack", "load_frame"},
    {"q2", "i_fixme", "heal_hearth"},
    // The Reckoning's, then Ground Zero's.
    {"q2", "w_ripper", "ricochet_gun"},
    {"q2", "w_phallanx", "pulse_cannon"},
    {"q2", "a_trap", "charges_small"},
    {"q2", "a_mslugs", "pulses_small"},
    {"q2", "p_quadfire", "power_double"},
    {"q2", "w_etf_rifle", "nailgun"},
    {"q2", "w_proxlaunch", "mine_launcher"},
    {"q2", "w_heatbeam", "lightning_gun"},
    {"q2", "w_chainfist", "power_saw"},
    {"q2", "w_disintegrator", "pulse_cannon"},
    {"q2", "a_flechettes", "nails_small"},
    {"q2", "a_prox", "mines_small"},
    {"q2", "a_tesla", "charges_small"},
    {"q2", "p_nuke", "power_keg"},
    {"q2", "a_disruptor", "pulses_small"},
    {"q2", "p_ir", "power_sight"},
    {"q2", "p_double", "power_double"},
    {"q2", "p_vengeance", "call_hive"},
    {"q2", "p_hunter", "call_hawk"},
    {"q2", "p_defender", "call_horn"},
    {"q3", "icons/iconw_gauntlet", "power_saw"},
    {"q3", "icons/iconw_machinegun", "machine_gun"},
    {"q3", "icons/iconw_shotgun", "double_shotgun"},
    {"q3", "icons/iconw_grenade", "grenade_launcher"},
    {"q3", "icons/iconw_rocket", "rocket_launcher"},
    {"q3", "icons/iconw_lightning", "lightning_gun"},
    {"q3", "icons/iconw_railgun", "railgun"},
    {"q3", "icons/iconw_plasma", "plasma_rifle"},
    {"q3", "icons/iconw_bfg", "room_clearer"},
    {"q3", "icons/icona_shotgun", "shells_small"},
    {"q3", "icons/icona_machinegun", "bullets_small"},
    {"q3", "icons/icona_grenade", "bombs_small"},
    {"q3", "icons/icona_plasma", "cells_small"},
    {"q3", "icons/icona_lightning", "cells_small"},
    {"q3", "icons/icona_rocket", "rockets_small"},
    {"q3", "icons/icona_railgun", "slugs_small"},
    {"q3", "icons/icona_bfg", "cells_large"},
    // The bar's turned boxes, by the model each is.
    {"q3", "models/powerups/ammo/shotgunam.md3", "shells_small"},
    {"q3", "models/powerups/ammo/machinegunam.md3", "bullets_small"},
    {"q3", "models/powerups/ammo/grenadeam.md3", "bombs_small"},
    {"q3", "models/powerups/ammo/plasmaam.md3", "cells_small"},
    {"q3", "models/powerups/ammo/lightningam.md3", "cells_small"},
    {"q3", "models/powerups/ammo/rocketam.md3", "rockets_small"},
    {"q3", "models/powerups/ammo/railgunam.md3", "slugs_small"},
    {"q3", "models/powerups/ammo/bfgam.md3", "cells_large"},
    {"q3", "icons/iconr_shard", "armour_shard"},
    {"q3", "icons/iconr_yellow", "armour_medium"},
    {"q3", "icons/iconr_red", "armour_heavy"},
    {"q3", "icons/iconh_green", "health_shard"},
    {"q3", "icons/iconh_yellow", "health_medium"},
    {"q3", "icons/iconh_red", "health_large"},
    {"q3", "icons/iconh_mega", "health_mega"},
    {"q3", "icons/quad", "power_damage"},
    {"q3", "icons/envirosuit", "power_suit"},
    {"q3", "icons/haste", "power_haste"},
    {"q3", "icons/invis", "power_veil"},
    {"q3", "icons/regen", "power_regen"},
    {"q3", "icons/flight", "power_flight"},
    {"q3", "icons/teleporter", "carry_door"},
    {"q3", "icons/medkit", "carry_case"},
    // Team Arena's.
    {"q3", "icons/iconw_nailgun", "nailgun"},
    {"q3", "icons/iconw_proxlauncher", "mine_launcher"},
    {"q3", "icons/iconw_chaingun", "minigun"},
    {"q3", "icons/icona_nailgun", "nails_small"},
    {"q3", "icons/icona_proxlauncher", "mines_small"},
    {"q3", "icons/icona_chaingun", "belts_small"},
    {"q3", "models/powerups/ammo/nailgunam.md3", "nails_small"},
    {"q3", "models/powerups/ammo/proxmineam.md3", "mines_small"},
    {"q3", "models/powerups/ammo/chaingunam.md3", "belts_small"},
    {"q3", "icons/kamikaze", "power_keg"},
    {"q3", "icons/portal", "carry_door"},
    {"q3", "icons/invulnerability", "power_ward"},
    {"q3", "icons/scout", "trait_scout"},
    {"q3", "icons/guard", "trait_guard"},
    {"q3", "icons/doubler", "power_double"},
    {"q3", "icons/ammo_regen", "trait_feed"},
    // Return to Castle Wolfenstein names a gun's two pictures one name apart ("_select": in hand).
    {"rtcw", "icons/iconw_knife_1", "axe"},
    {"rtcw", "icons/iconw_luger_1", "pistol"},
    {"rtcw", "icons/iconw_colt_1", "heavy_pistol"},
    {"rtcw", "icons/iconw_mp40_1", "machine_gun"},
    {"rtcw", "icons/iconw_thompson_1", "submachine_gun"},
    {"rtcw", "icons/iconw_sten_1", "silent_gun"},
    {"rtcw", "icons/iconw_silencer_1", "silent_gun"},
    {"rtcw", "icons/iconw_fg42_1", "automatic_rifle"},
    {"rtcw", "icons/iconw_mauser_1", "scoped_rifle"},
    {"rtcw", "icons/iconw_garand_1", "night_rifle"},
    {"rtcw", "icons/iconw_panzerfaust_1", "rocket_launcher"},
    {"rtcw", "icons/iconw_venom_1", "minigun"},
    {"rtcw", "icons/iconw_flamethrower_1", "flamethrower"},
    {"rtcw", "icons/iconw_tesla_1", "lightning_gun"},
    {"rtcw", "icons/iconw_grenade_1", "hand_grenade"},
    {"rtcw", "icons/iconw_pineapple_1", "iron_grenade"},
    {"rtcw", "icons/iconw_dynamite_1", "planted_charge"},
    {"rtcw", "icons/icona_machinegun", "bullets_small"},
    {"rtcw", "icons/icona_grenade", "bombs_small"},
    {"rtcw", "icons/icona_pineapple", "bombs_large"},
    {"rtcw", "icons/icona_dynamite", "charges_small"},
    {"rtcw", "icons/iconh_small", "health_shard"},
    {"rtcw", "icons/iconh_med", "health_medium"},
    {"rtcw", "icons/iconh_wall", "health_large"},
    {"rtcw", "icons/iconh_turkey", "heal_roast"},
};

struct View {
  double azimuth = 0, elevation = 0;  // degrees, where the eye stands (overview/mesh_picture.hpp)
};
constexpr View kGun{-90, 12};     // from its right side, a little above: the muzzle to the right
constexpr View kStood{-40, 28};   // a box or a plate from a quarter round
constexpr float kBright = 1.35f;  // a dark iron thing on a dark bar

// A box says its size in its name, armour and health their kind; the rest is a weapon.
bool is_gun(std::string_view thing) {
  constexpr std::string_view kKinds[] = {"armour_", "health_", "power_", "carry_", "guard_",
                                         "heal_",   "load_",   "trait_", "call_"};
  return !thing.ends_with("_small") && !thing.ends_with("_large") &&
         std::ranges::none_of(kKinds, [&](std::string_view k) { return thing.starts_with(k); });
}

// A long gun's muzzle raised, so that in a square picture it lies from corner to corner and not as
// a thin line across the middle.
void raise_muzzle(overview::Mesh& m) {
  constexpr float kCos = 0.819f, kSin = 0.574f;  // 35 degrees
  for (size_t v = 0; v + 2 < m.pos.size(); v += 3) {
    const float x = m.pos[v], z = m.pos[v + 2];
    m.pos[v] = x * kCos - z * kSin;
    m.pos[v + 2] = x * kSin + z * kCos;
  }
}

// What the picture's pixels cover, whole pixels; nothing when it is clear.
struct Cover {
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;  // x1, y1 past the last
  int width() const { return x1 - x0; }
  int height() const { return y1 - y0; }
};
Cover cover_of(const ui::Image& img) {
  Cover c{img.width, img.height, 0, 0};
  for (int y = 0; y < img.height; y++)
    for (int x = 0; x < img.width; x++)
      if (img.rgba[(size_t(y) * size_t(img.width) + size_t(x)) * 4 + 3] > 8) {
        c.x0 = std::min(c.x0, x), c.x1 = std::max(c.x1, x + 1);
        c.y0 = std::min(c.y0, y), c.y1 = std::max(c.y1, y + 1);
      }
  return c;
}

}  // namespace

std::span<const OwnIconRow> own_icon_rows() { return kRows; }

std::string_view own_icon_of(std::string_view game, std::string_view picture) {
  for (const OwnIconRow& r : kRows)
    if (r.game == game && r.picture == picture) return r.thing;
  return {};
}

overview::Mesh own_icon_mesh(std::string_view thing, bool fine) {
  std::string error;
  const morph::Model* model = nullptr;
  const MarkedPicture* sheet = nullptr;
  // The mission packs' things are read only when one is asked for.
  for (const bool packs : {false, true}) {
    if (model != nullptr) break;
    if (const OwnWeapons* arms = own_weapons(&error, packs))
      if (const auto it = arms->things.find(thing); it != arms->things.end()) {
        model = &it->second.model;
        sheet = &arms->sheets[it->second.sheet].picture;
      }
    if (model == nullptr)
      if (const OwnItems* items = own_items(kOwnThings, &error, packs))
        if (const OwnItem* item = items->find(thing)) {
          model = &item->body;
          sheet = &items->pictures[item->picture];
        }
  }
  if (model == nullptr) return {};
  // A halved copy of its picture: an icon reads far fewer texels than the whole has.
  const assets::Image& skin = sheet->smaller[fine ? 0 : 1].image;
  morph::SkinPaint paint;
  paint.picture = skin.rgba;
  paint.pw = skin.width;
  paint.ph = skin.height;
  return morph::overview_mesh(*model, 0, 0, paint);
}

ui::Image own_icon(std::string_view thing, int width, int height) {
  if (width <= 0 || height <= 0) return {};
  overview::Mesh mesh = own_icon_mesh(thing, std::max(width, height) > 64);
  if (mesh.idx.empty()) return {};
  if (is_gun(thing) && 4 * width < 5 * height) raise_muzzle(mesh);
  const View view = is_gun(thing) ? kGun : kStood;

  // Drawn once to see its shape, and again at the size that shape fills the picture at.
  int side = std::max(width, height);
  ui::Image drawn = overview::draw_icon(mesh, side, view.azimuth, view.elevation);
  Cover c = cover_of(drawn);
  if (c.width() <= 0 || c.height() <= 0) return {};
  const double fill = std::min(double(width) / c.width(), double(height) / c.height());
  side = std::max(1, int(side * fill));
  drawn = overview::draw_icon(mesh, side, view.azimuth, view.elevation);
  c = cover_of(drawn);

  ui::Image out = ui::make_image(width, height, {0, 0, 0, 0});
  const int left = (width - c.width()) / 2 - c.x0, top = (height - c.height()) / 2 - c.y0;
  for (int y = c.y0; y < c.y1; y++)
    for (int x = c.x0; x < c.x1; x++) {
      const int to_x = x + left, to_y = y + top;
      if (to_x < 0 || to_y < 0 || to_x >= width || to_y >= height) continue;
      const uint8_t* from = &drawn.rgba[(size_t(y) * size_t(drawn.width) + size_t(x)) * 4];
      uint8_t* to = &out.rgba[(size_t(to_y) * size_t(width) + size_t(to_x)) * 4];
      for (int k = 0; k < 3; k++) to[k] = uint8_t(std::min(255.0f, float(from[k]) * kBright));
      to[3] = from[3];
    }
  return out;
}

}  // namespace ge::classic
