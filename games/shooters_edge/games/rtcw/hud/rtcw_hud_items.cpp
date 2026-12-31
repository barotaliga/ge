// The items of Return to Castle Wolfenstein's HUD: rtcw_hud.hpp.
//
// ge:summary Return to Castle Wolfenstein's HUD items by number: values, icons, bars, the hint
// ge:keywords rtcw hud rtcw_hud_item rtcw_hud_value rtcw_hud_shown rtcw_hint_picture ammo clip
// ge:keywords stamina heat steadiness weapon-icon cursor-hint holdable
// ge:skill ui shooter
// ge:test tests/rtcw_hud_test.cpp
#include <algorithm>
#include <array>

#include "core/libm/libm.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_board.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_exit.hpp"

namespace shooters_edge::hud {

namespace gc = ge::classic;

namespace {

using Kind = RtcwHudItemKind;
using gc::RtcwHint;

constexpr float kStaminaFull = 20000;       // ms of sprint a rested player has
constexpr float kStaminaPowerFull = 60000;  // ms the stamina drink's yellow half stands for
constexpr float kByteFull = 255;
constexpr float kBarSolid = 0.5F;
constexpr float kPulseMs = 150;  // a radian of the hint's swelling
constexpr float kHintSwell = 10;
constexpr float kSecondClip = 30;  // how far left the other pistol's rounds stand

uint64_t bit(int32_t weapon) { return uint64_t{1} << uint32_t(weapon); }
template <class... W>
constexpr uint64_t weapons(W... w) {
  return ((uint64_t{1} << uint32_t(w)) | ...);
}

// Weapons whose icon is as wide as its rectangle; the others take half of it.
constexpr uint64_t kWideIcons = weapons(
    gc::kRtcwWeaponMp40, gc::kRtcwWeaponMauser, gc::kRtcwWeaponFg42, gc::kRtcwWeaponPanzerfaust,
    gc::kRtcwWeaponVenom, gc::kRtcwWeaponFlamethrower, gc::kRtcwWeaponTesla,
    gc::kRtcwWeaponThompson, gc::kRtcwWeaponGarand, gc::kRtcwWeaponSniperrifle,
    gc::kRtcwWeaponSnooperscope, gc::kRtcwWeaponFg42scope, gc::kRtcwWeaponSten);
// Weapons that keep all they have in the clip: no number for what is carried beside it.
constexpr uint64_t kClipOnly =
    weapons(gc::kRtcwWeaponGrenadeLauncher, gc::kRtcwWeaponGrenadePineapple,
            gc::kRtcwWeaponDynamite, gc::kRtcwWeaponTesla, gc::kRtcwWeaponFlamethrower);
constexpr uint64_t kUncounted = weapons(gc::kRtcwWeaponKnife, gc::kRtcwWeaponClassSpecial);
// Weapons that leave a hand free to pick up a chair.
constexpr uint64_t kOneHand =
    weapons(gc::kRtcwWeaponKnife, gc::kRtcwWeaponLuger, gc::kRtcwWeaponGrenadeLauncher,
            gc::kRtcwWeaponColt, gc::kRtcwWeaponGrenadePineapple, gc::kRtcwWeaponSilencer);

struct HintPicture {
  RtcwHint hint;
  std::string_view name;
};
constexpr std::array kHintPictures = std::to_array<HintPicture>({
    {RtcwHint::kPlayer, "gfx/2d/notUsableHint"},
    {RtcwHint::kActivate, "gfx/2d/usableHint"},
    {RtcwHint::kNoActivate, "gfx/2d/notUsableHint"},
    {RtcwHint::kDoor, "gfx/2d/doorHint"},
    {RtcwHint::kSwingingDoor, "gfx/2d/doorRotateHint"},
    {RtcwHint::kLockedDoor, "gfx/2d/doorLockHint"},
    {RtcwHint::kLockedSwingingDoor, "gfx/2d/doorRotateLockHint"},
    {RtcwHint::kMountedGun, "gfx/2d/mg42Hint"},
    {RtcwHint::kBreakable, "gfx/2d/breakableHint"},
    {RtcwHint::kBreakableBig, "gfx/2d/breakableHint"},
    {RtcwHint::kChair, "gfx/2d/chairHint"},
    {RtcwHint::kAlarm, "gfx/2d/alarmHint"},
    {RtcwHint::kHealth, "gfx/2d/healthHint"},
    {RtcwHint::kTreasure, "gfx/2d/treasureHint"},
    {RtcwHint::kKnife, "gfx/2d/knifeHint"},
    {RtcwHint::kLadder, "gfx/2d/ladderHint"},
    {RtcwHint::kButton, "gfx/2d/buttonHint"},
    {RtcwHint::kWater, "gfx/2d/waterHint"},
    {RtcwHint::kCaution, "gfx/2d/cautionHint"},
    {RtcwHint::kDanger, "gfx/2d/dangerHint"},
    {RtcwHint::kSecret, "gfx/2d/secretHint"},
    {RtcwHint::kQuestion, "gfx/2d/questionHint"},
    {RtcwHint::kExclamation, "gfx/2d/exclamationHint"},
    {RtcwHint::kClipboard, "gfx/2d/clipboardHint"},
    {RtcwHint::kWeapon, "gfx/2d/weaponHint"},
    {RtcwHint::kAmmo, "gfx/2d/ammoHint"},
    {RtcwHint::kArmor, "gfx/2d/armorHint"},
    {RtcwHint::kPowerup, "gfx/2d/powerupHint"},
    {RtcwHint::kHoldable, "gfx/2d/holdableHint"},
    {RtcwHint::kInventory, "gfx/2d/inventoryHint"},
    {RtcwHint::kExit, "gfx/2d/exitHint"},
    {RtcwHint::kNoExit, "gfx/2d/exitHint"},
    {RtcwHint::kExitFar, "gfx/2d/exitHint"},
    {RtcwHint::kNoExitFar, "gfx/2d/exitHint"},
    {RtcwHint::kBuild, "gfx/2d/buildHint"},
    {RtcwHint::kDisarm, "gfx/2d/disarmHint"},
    {RtcwHint::kRevive, "gfx/2d/reviveHint"},
    {RtcwHint::kDynamite, "gfx/2d/dynamiteHint"},
    {RtcwHint::kDynamiteOnly, "gfx/2d/dynamiteHint"},
});

int32_t carried(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return ps.ammo[gc::rtcw_sp_ammo_slot(weapon)];
}
int32_t in_clip(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return ps.ammo_clip[gc::rtcw_sp_clip_slot(weapon)];
}
float share_of(int32_t have, int32_t most) { return most > 0 ? float(have) / float(most) : 0; }

// The part of `at` a bar `full` (0..1) fills: standing it grows up from the foot, lying it grows
// from the right or the left.
RtcwRect filled(const RtcwRect& at, float full, bool standing, bool from_right) {
  RtcwRect r = at;
  if (standing) {
    r.h = at.h * full;
    r.y = at.y + (at.h - r.h);
  } else {
    r.w = at.w * full;
    if (from_right) r.x = at.x + (at.w - r.w);
  }
  return r;
}

// What the items' parts share: the state, the memory, the list.
struct Draw {
  const RtcwHudInput& in;
  const RtcwHudItem& item;
  const gc::RtcwPlayerState& ps;
  const RtcwHudMemory& m;
  RtcwHudOps& out;

  // A number in the item's font, centred across its rectangle moved `left`, its foot on the
  // rectangle's lower edge.
  void number(const std::string& text, float left, float solid) const {
    const float w = in.width ? in.width(text, item.font, item.scale) : 0;
    const RtcwRect at{item.at.x - left + (item.at.w - w) / 2, item.at.y + item.at.h, 0, 0};
    RtcwHudOp& op = put(out, RtcwHudOp::Kind::line, at, faded(item.tint, solid));
    op.text = text;
    op.font = item.font;
    op.scale = item.scale;
    op.shadow = item.shadow;
  }
  RtcwTint bar(const RtcwTint& t) const { return faded(t, in.on.alpha); }
};

void draw_health(const Draw& d) {
  d.number(std::to_string(d.ps.stats[gc::kRtcwStatHealth]), 0, d.in.on.alpha);
}
void draw_armour(const Draw& d) {
  d.number(std::to_string(d.ps.stats[gc::kRtcwStatArmor]), 0, d.in.on.alpha);
}

void draw_carried(const Draw& d) {
  const int32_t w = d.ps.weapon;
  if (d.in.worn != nullptr) return;  // its one count stands where a clip's does
  if (w == gc::kRtcwWeaponNone || ((kUncounted | kClipOnly) & bit(w)) != 0) return;
  const int32_t n = carried(d.ps, w);
  if (n >= 0) d.number(std::to_string(n), 0, d.in.on.alpha);
}

// Two pistols count apart: the right one's rounds where a clip stands, the left one's before it,
// fainter.
void draw_clip(const Draw& d) {
  const int32_t w = d.ps.weapon;
  if (d.in.worn != nullptr) {
    if (d.in.worn->rounds >= 0) d.number(std::to_string(d.in.worn->rounds), 0, d.in.on.alpha);
    return;
  }
  if (w == gc::kRtcwWeaponNone || (kUncounted & bit(w)) != 0) return;
  if (d.ps.weapon_state == gc::kRtcwSpHandsReloading) return;
  const float solid = d.in.on.alpha;
  if (w != gc::kRtcwWeaponAkimbo) {
    const int32_t n = in_clip(d.ps, w);
    if (n >= 0) d.number(std::to_string(n), 0, solid);
    return;
  }
  const int32_t right = d.ps.ammo_clip[gc::rtcw_sp_weapon_alternate(w)];
  if (right < 0) return;
  d.number(std::to_string(right), 0, solid);
  d.number(std::to_string(in_clip(d.ps, w)) + " /", kSecondClip, solid * solid);
}

void draw_weapon(const Draw& d) {
  const int32_t w = d.ps.weapon;
  if (rtcw_hud_worn_icon(d.in, d.item.at, d.out)) return;
  if (!d.in.on.icons || w == gc::kRtcwWeaponNone || w == gc::kRtcwWeaponKnife) return;
  std::string name(gc::rtcw_sp_items()[size_t(gc::rtcw_sp_find_weapon_item(w))].icon);
  if (name.empty()) return;
  if ((d.item.conditions & kRtcwShowChosen) != 0) name += "_select";
  RtcwRect at = d.item.at;
  if ((kWideIcons & bit(w)) == 0) {
    at.x += at.w / 4 * float(std::clamp(d.item.align, 0, 2));
    at.w /= 2;
  }
  // A held grenade's icon jumps up at each whole second of its fuse and shrinks to the next.
  const float swell = float(std::max(d.ps.grenade_time_left, 0) % 1000) / 100;
  at = {at.x - swell / 2, at.y - swell / 2, at.w + swell, at.h + swell};
  put_picture(d.out, at, name);
}

void draw_ammo_icon(const Draw& d) {
  if (!d.in.on.icons || d.in.worn != nullptr || d.ps.weapon == gc::kRtcwWeaponNone) return;
  const auto item = size_t(gc::rtcw_sp_find_weapon_item(d.ps.weapon));
  put_picture(d.out, d.item.at, gc::rtcw_sp_items()[item].ammo_icon);
}

void draw_stamina(const Draw& d) {
  const bool standing = d.item.align != 1;
  put_fill(d.out, filled(d.item.at, float(d.ps.sprint_time) / kStaminaFull, standing, false),
           d.bar(d.item.tint));
  const int32_t left = d.ps.powerups[gc::kRtcwPowerNofatigue];
  if (left == 0) return;
  RtcwRect half = d.item.at;
  half.w /= 2;
  put_fill(d.out, filled(half, float(left) / kStaminaPowerFull, standing, false),
           d.bar({1, 1, 0, 0.45F}));
}

void draw_heat(const Draw& d) {
  // A weapon that never heats has a heat of no meaning past the byte a snapshot carries.
  const int32_t heat = d.ps.weapon_heat & 0xff;
  if (heat == 0 || d.in.worn != nullptr) return;
  constexpr float kEdge = 2;
  const float full = float(heat) / kByteFull;
  const RtcwRect& at = d.item.at;
  put_fill(d.out, at, d.bar({1, 1, 1, 0.25F}));
  const RtcwRect inner{at.x + kEdge, at.y + kEdge, at.w - 2 * kEdge, at.h - 2 * kEdge};
  put_fill(d.out, filled(inner, full, d.item.align != 1, true),
           between(d.bar({1, 0, 0, 0.2F}), d.bar({1, 0, 0, kBarSolid}), full));
}

// Grows both ways from its middle, green while the aim is still, red as it strays.
void draw_steadiness(const Draw& d) {
  const bool scoped = d.m.chosen == gc::kRtcwWeaponSnooperscope ||
                      d.m.chosen == gc::kRtcwWeaponSniperrifle ||
                      d.m.chosen == gc::kRtcwWeaponFg42scope;
  if (d.in.on.steadiness == 0 || (d.in.on.steadiness == 1 && !scoped)) return;
  if (d.ps.aim_spread == 0) return;
  const float full = float(d.ps.aim_spread) / kByteFull;
  RtcwRect at = d.item.at;
  at.y += at.h * (1 - full) / 2;
  at.h *= full;
  put_fill(d.out, at, between(d.bar({0, 1, 0, kBarSolid}), d.bar({1, 0, 0, kBarSolid}), full));
}

void draw_held(const Draw& d) {
  if (d.m.held <= gc::kRtcwHoldNone || d.m.held >= gc::kRtcwHoldCount) return;
  put_picture(d.out, d.item.at, rtcw_held_picture(d.m.held, d.ps.holdable[d.m.held]));
}

void draw_note(const Draw& d) {
  if (d.m.note == 0) return;
  put_picture(d.out, d.item.at, d.m.note == 2 ? "gfx/2d/yougotobjective" : "gfx/2d/yougotmail");
}

void draw_hint(const Draw& d) {
  const int32_t style = d.in.on.hints;
  if (style == 0) return;
  rtcw_hud_exit(d.in, d.out);
  std::string_view name = rtcw_hint_picture(d.m.hint);
  const int32_t w = d.ps.weapon;
  if (d.m.hint == RtcwHint::kChair && w != gc::kRtcwWeaponNone && (kOneHand & bit(w)) == 0) {
    name = rtcw_hint_picture(RtcwHint::kNoActivate);
  }
  const float fresh = rtcw_hud_fresh(d.in.time, d.m.hint_since, d.in.on.hint_fade_ms);
  if (name.empty() || fresh <= 0) return;
  const auto wave = float(0.5 + 0.5 * ge::core::libm::sin(double(d.in.time) / double(kPulseMs)));
  float swell = 0;
  if (style == 1) swell = kHintSwell * wave;
  if (style == 2) swell = float(d.m.hint_since % 1000) / 100;
  const RtcwRect& at = d.item.at;
  put_picture(d.out, {at.x - swell / 2, at.y - swell / 2, at.w + swell, at.h + swell}, name,
              RtcwTint{1, 1, 1, style == 3 ? fresh * wave : fresh});
  // How far the thing is, or what it has left: only while it is looked at.
  if (d.m.hint_value == 0 || d.in.time != d.m.hint_since) return;
  const bool shut = d.m.hint == RtcwHint::kNoExit || d.m.hint == RtcwHint::kNoExitFar;
  const RtcwRect under{at.x, at.y + at.h + 4, at.w, 8};
  put_fill(d.out, filled(under, float(d.m.hint_value) / kByteFull, false, false),
           d.bar(shut ? RtcwTint{1, 0, 0, kBarSolid} : RtcwTint{0, 0, 1, kBarSolid}));
}

struct ItemDraw {
  Kind kind;
  void (*draw)(const Draw&);
  bool of_the_bar = false;  // what another game's bar shows in its place
};
constexpr std::array kItemDraws = std::to_array<ItemDraw>({
    {Kind::kHealth, draw_health, true},
    {Kind::kArmour, draw_armour, true},
    {Kind::kAmmo, draw_carried, true},
    {Kind::kClip, draw_clip, true},
    {Kind::kWeaponIcon, draw_weapon, true},
    {Kind::kAmmoIcon, draw_ammo_icon, true},
    {Kind::kAmmoIconFlat, draw_ammo_icon, true},
    {Kind::kStamina, draw_stamina},
    {Kind::kHeat, draw_heat, true},
    {Kind::kSteadiness, draw_steadiness},
    {Kind::kHeld, draw_held},
    {Kind::kHint, draw_hint},
    {Kind::kNote, draw_note},
});

}  // namespace

bool rtcw_hud_worn_icon(const RtcwHudInput& in, const RtcwRect& at, RtcwHudOps& out) {
  if (in.worn == nullptr || in.worn->icon.empty()) return false;
  if (!in.on.icons) return true;
  const float side = std::min(at.w, at.h);
  put_picture(out, {at.x + (at.w - side) / 2, at.y + (at.h - side) / 2, side, side}, in.worn->icon,
              {1, 1, 1, in.on.alpha});
  return true;
}

std::string_view rtcw_hint_picture(RtcwHint hint) {
  for (const HintPicture& p : kHintPictures) {
    if (p.hint == hint) return p.name;
  }
  return {};
}

void rtcw_hud_item(const RtcwHudInput& in, const RtcwHudItem& item, RtcwHudOps& out) {
  if (in.player == nullptr || in.memory == nullptr || !in.on.status) return;
  if (!in.tires && item.number == int32_t(RtcwHudItemKind::kStamina)) return;
  for (const ItemDraw& d : kItemDraws) {
    if (int32_t(d.kind) == item.number && !(in.over && d.of_the_bar))
      d.draw({in, item, *in.player, *in.memory, out});
  }
}

float rtcw_hud_value(const RtcwHudInput& in, int32_t number, bool share) {
  if (in.player == nullptr) return -1;
  const gc::RtcwPlayerState& ps = *in.player;
  const int32_t w = ps.weapon;
  switch (Kind(number)) {
    case Kind::kHealth:
      return float(ps.stats[gc::kRtcwStatHealth]);
    case Kind::kArmour:
      return float(ps.stats[gc::kRtcwStatArmor]);
    case Kind::kSteadiness:
      return float(ps.aim_spread);
    case Kind::kStamina:
      return float(ps.sprint_time) / (share ? kStaminaFull : 1);
    case Kind::kAmmo: {
      if (w == gc::kRtcwWeaponNone) return -1;
      // The most is the weapon's whose rounds these are.
      const int32_t most = gc::rtcw_sp_weapon(gc::rtcw_sp_ammo_slot(w)).ammo_most;
      return share ? share_of(carried(ps, w), most) : float(carried(ps, w));
    }
    case Kind::kClip:
      if (w == gc::kRtcwWeaponNone) return -1;
      return share ? share_of(in_clip(ps, w), gc::rtcw_sp_weapon(w).clip_most)
                   : float(in_clip(ps, w));
    default:
      return -1;
  }
}

bool rtcw_hud_shown(const RtcwHudInput& in, uint32_t conditions) {
  if (in.player == nullptr || in.memory == nullptr) return false;
  const RtcwHudMemory& m = *in.memory;
  const auto asks = [conditions](uint32_t c) { return (conditions & c) != 0; };
  // The views an item hides in.
  const bool sniper = m.chosen == gc::kRtcwWeaponSniperrifle;
  const bool snooper = m.chosen == gc::kRtcwWeaponSnooperscope;
  const bool fg = m.chosen == gc::kRtcwWeaponFg42scope;
  if (asks(kRtcwHideBinoculars) && m.binoculars) return false;
  if ((asks(kRtcwHideSniper) && sniper) || (asks(kRtcwHideSnooper) && snooper)) return false;
  if (asks(kRtcwHideFgScope) && fg) return false;
  // Any one of these is enough.
  const bool teams = in.game_type >= 3;
  const int32_t health = in.player->stats[gc::kRtcwStatHealth];
  if ((asks(kRtcwShowTeamGame) && teams) || (asks(kRtcwShowNoTeamGame) && !teams)) return true;
  if ((asks(kRtcwShowHurt) && health < 25) || (asks(kRtcwShowWell) && health > 25)) return true;
  if (asks(kRtcwShowAlone) && in.game_type == 2) return true;
  if (asks(kRtcwShowDuel) && in.game_type == 1) return true;
  // An item that hides in some views shows in the rest, the plain view too unless it hides there.
  return asks(kRtcwHideBinoculars | kRtcwHideSniper | kRtcwHideSnooper | kRtcwHideFgScope) &&
         !asks(kRtcwHideClear);
}

bool rtcw_hud_items_up(const RtcwHudInput& in) {
  return in.player != nullptr && in.on.draw_2d && in.on.status && !in.camera &&
         in.player->stats[gc::kRtcwStatHealth] > 0;
}

}  // namespace shooters_edge::hud
