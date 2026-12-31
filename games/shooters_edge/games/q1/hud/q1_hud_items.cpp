// Quake's items word on its status bar (q1_hud_items.hpp).
//
// ge:summary Quake's items word read onto its status bar, and its mission packs' pictures
// ge:keywords q1 hud items-word mission-pack armagon eternity q1_items_bar
// ge:skill ui
#include "shooters_edge/games/q1/hud/q1_hud_items.hpp"

#include <array>
#include <memory>
#include <string>
#include <utility>

#include "shooters_edge/hud/layout.hpp"

namespace shooters_edge::hud {

namespace ui = ge::ui;

namespace {

// A gun's three looks: as held, lit in hand, and the pickup's flash frames.
struct GunPictures {
  ui::Image plain, lit;
  std::array<ui::Image, kFlashFrames> flash;
};

// Scourge of Armagon's guns on the inventory bar, by `ArmagonGun`.
enum class ArmagonGun : uint8_t { laser, hammer, launcher_and_prox, prox_and_launcher, prox };
inline constexpr int kArmagonGuns = 5;

enum class Pack : uint8_t { none, armagon, eternity };

// The packs' own pictures of things, by their names in the files, in PackArt's order.
constexpr std::array<std::string_view, kArmagonGuns> kArmagonNames = {
    "laser", "mjolnir", "gren_prox", "prox_gren", "prox"};
constexpr std::array<std::string_view, 2> kArmagonItems = {"sb_wsuit", "sb_eshld"};
constexpr std::array<std::string_view, 5> kEternityGuns = {"r_lava", "r_superlava", "r_gren",
                                                           "r_multirock", "r_plasma"};
constexpr std::array<std::string_view, 3> kEternityAmmo = {"r_ammolava", "r_ammomulti",
                                                           "r_ammoplasma"};
constexpr std::array<std::string_view, 2> kEternityItems = {"r_shield1", "r_agrav1"};

// A mission pack's own pictures, held by the fill (a set is copied and moved; these stay put).
struct PackArt {
  Pack pack = Pack::none;
  std::array<GunPictures, kArmagonGuns> armagon_gun;  // by ArmagonGun
  std::array<ui::Image, 2> armagon_item;              // the wetsuit, the empathy shields
  std::array<ui::Image, 2> eternity_bar;   // the inventory bar: a pack gun in hand, a base one
  std::array<ui::Image, 5> eternity_gun;   // lava nailgun, lava super nailgun, multi grenade
                                           // launcher, multi rocket launcher, plasma gun
  std::array<ui::Image, 3> eternity_ammo;  // lava nails, plasma, multi rockets
  std::array<ui::Image, 2> eternity_item;  // the power shield, the anti-grav belt
  ui::Image team_border;                   // the frame the team colours fill
};

bool has_bit(uint32_t word, int bit) { return (word >> bit & 1u) != 0; }

// A pack gun's picture: its flash frame, else lit in hand or plain.
const ui::Image* pack_gun(const GunPictures& g, bool lit, double since) {
  if (const int frame = flash_frame(since); frame >= 0) return &g.flash[static_cast<size_t>(frame)];
  return lit ? &g.lit : &g.plain;
}

void armagon_bar(const Status& s, const PackArt& art, const Hud& hud, ItemsBar& b) {
  const uint32_t w = s.items;
  const auto since = [&](int bit) { return s.t - hud.rose_at[static_cast<size_t>(bit)]; };
  const auto gun = [&](ArmagonGun g, int bit) {
    return pack_gun(art.armagon_gun[static_cast<size_t>(g)], s.in_hand == 1u << bit, since(bit));
  };
  constexpr int kLaser = 23, kHammer = 7, kLauncher = 4, kProx = 16;
  b.extra_guns = {bar_cell(gun(ArmagonGun::laser, kLaser), has_bit(w, kLaser)),
                  bar_cell(gun(ArmagonGun::hammer, kHammer), has_bit(w, kHammer))};
  const bool launcher = has_bit(w, kLauncher), prox = has_bit(w, kProx);
  const bool launcher_on = s.in_hand == 1u << kLauncher || flash_frame(since(kLauncher)) >= 0;
  const bool prox_on = s.in_hand == 1u << kProx || flash_frame(since(kProx)) >= 0;
  if (launcher && prox)
    b.gun[kLauncher] =
        launcher_on ? gun(ArmagonGun::launcher_and_prox, kLauncher)
        : prox_on   ? gun(ArmagonGun::prox_and_launcher, kProx)
                    : &art.armagon_gun[static_cast<size_t>(ArmagonGun::prox_and_launcher)].plain;
  else if (prox)
    b.gun[kLauncher] = gun(ArmagonGun::prox, kProx);
  b.gun_shown[kLauncher] = launcher || prox;
  b.items = {bar_cell(&art.armagon_item[0], has_bit(w, 24)),
             bar_cell(&art.armagon_item[1], has_bit(w, 25))};
  b.keys_on_bar = true;
}

void eternity_bar(const Status& s, const PackArt& art, const HudArt& base, ItemsBar& b) {
  const uint32_t w = s.items;
  for (size_t k = 0; k < 5; ++k)
    if (s.in_hand == 4096u << k) {
      b.gun[k + 2] = &art.eternity_gun[k];
      b.gun_shown[k + 2] = true;
    }
  b.inventory_bar = &art.eternity_bar[s.in_hand >= 4096 ? 0 : 1];
  b.armour = has_bit(w, 25)   ? &base.armour[2]
             : has_bit(w, 24) ? &base.armour[1]
             : has_bit(w, 23) ? &base.armour[0]
                              : nullptr;
  // The first ammunition held: the base four, then lava nails, plasma, multi rockets (bits 26-28;
  // the pack's pictures for the last two are named crosswise).
  constexpr std::array<int, 7> kAmmoBits = {7, 8, 9, 10, 26, 27, 28};
  for (size_t k = 0; k < kAmmoBits.size() && b.ammo == nullptr; ++k)
    if (has_bit(w, kAmmoBits[k])) b.ammo = k < 4 ? &base.ammo[k] : &art.eternity_ammo[k - 4];
  b.items = {bar_cell(&art.eternity_item[0], has_bit(w, 29)),
             bar_cell(&art.eternity_item[1], has_bit(w, 30))};
  if (!art.team_border.empty() && s.multiplayer && s.teamplay >= 4 && s.teamplay <= 6)
    b.team_border = &art.team_border;
}

// A mission pack's own pictures, loaded only when each of a pack's set is there: a set with one
// missing stays the base game's.
PackArt pack_art(const PictureFind& find) {
  PackArt a;
  bool ok = true;
  for (size_t k = 0; ok && k < kArmagonGuns; ++k) {
    const std::string g(kArmagonNames[k]);
    ok = find("inv_" + g, &a.armagon_gun[k].plain) && find("inv2_" + g, &a.armagon_gun[k].lit);
    for (size_t f = 0; ok && f < kFlashFrames; ++f)
      ok = find("inva" + std::to_string(f + 1) + "_" + g, &a.armagon_gun[k].flash[f]);
  }
  ok = ok && find(kArmagonItems[0], &a.armagon_item[0]) &&
       find(kArmagonItems[1], &a.armagon_item[1]);
  if (ok) {
    a.pack = Pack::armagon;
    return a;
  }
  PackArt e;
  ok = find("r_invbar1", &e.eternity_bar[0]) && find("r_invbar2", &e.eternity_bar[1]) &&
       find("r_teambord", &e.team_border);
  for (size_t k = 0; ok && k < kEternityGuns.size(); ++k)
    ok = find(kEternityGuns[k], &e.eternity_gun[k]);
  for (size_t k = 0; ok && k < kEternityAmmo.size(); ++k)
    ok = find(kEternityAmmo[k], &e.eternity_ammo[k]);
  for (size_t k = 0; ok && k < kEternityItems.size(); ++k)
    ok = find(kEternityItems[k], &e.eternity_item[k]);
  if (!ok) return {};
  e.pack = Pack::eternity;
  return e;
}

// The bar filled from `art`'s pictures.
ItemsBarFill filled_from(PackArt pictures) {
  auto art = std::make_shared<const PackArt>(std::move(pictures));
  return [art](const Status& s, const HudArt& base, const Hud& hud, ItemsBar& b) {
    if (art->pack == Pack::armagon) armagon_bar(s, *art, hud, b);
    if (art->pack == Pack::eternity) {
      eternity_bar(s, *art, base, b);  // whose own things lie in the runes' bits
      return;
    }
    b.runes = static_cast<uint8_t>(b.runes | (s.items >> 28 & 15u));
    // The ammunition icon off the word's ammunition bits (8-11, shells first) as the program sets
    // them, a pack's own weapon in hand included.
    for (size_t k = 0; k < kAmmoKinds && b.ammo == nullptr; ++k)
      if (has_bit(s.items, 8 + static_cast<int>(k))) b.ammo = &base.ammo[k];
  };
}

// A pack's pictures of things changed for others; its panels stay.
void dress_pack(PackArt& a, const PictureDress& dress) {
  for (size_t k = 0; a.pack == Pack::armagon && k < kArmagonGuns; ++k) {
    const std::string g(kArmagonNames[k]);
    dress(a.armagon_gun[k].plain, "inv_" + g);
    dress(a.armagon_gun[k].lit, "inv2_" + g);
    for (size_t f = 0; f < kFlashFrames; ++f)
      dress(a.armagon_gun[k].flash[f], "inva" + std::to_string(f + 1) + "_" + g);
  }
  for (size_t k = 0; a.pack == Pack::armagon && k < kArmagonItems.size(); ++k)
    dress(a.armagon_item[k], kArmagonItems[k]);
  if (a.pack != Pack::eternity) return;
  for (size_t k = 0; k < kEternityGuns.size(); ++k) dress(a.eternity_gun[k], kEternityGuns[k]);
  for (size_t k = 0; k < kEternityAmmo.size(); ++k) dress(a.eternity_ammo[k], kEternityAmmo[k]);
  for (size_t k = 0; k < kEternityItems.size(); ++k) dress(a.eternity_item[k], kEternityItems[k]);
}

}  // namespace

ItemsBarFill q1_items_bar(const PictureFind& find, ItemsBarDressed* dressed) {
  PackArt art = pack_art(find);
  if (dressed != nullptr && art.pack != Pack::none)
    *dressed = [art](const PictureDress& dress) {
      PackArt other = art;
      dress_pack(other, dress);
      return filled_from(std::move(other));
    };
  return filled_from(std::move(art));
}

}  // namespace shooters_edge::hud
