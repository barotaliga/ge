// ge:summary The multiplayer HUD's items by number: brass digits, lives, icons, the charge bar
// ge:keywords rtcw multiplayer rtcw_match_item rtcw_match_value digits lives helmet slash
// ge:keywords recharge-bar class-charge weapon-icon
// ge:skill ui shooter
// ge:test tests/rtcw_match_hud_test.cpp
#include <algorithm>
#include <array>
#include <cmath>

#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_hud_board.hpp"
#include "shooters_edge/games/rtcw/hud/rtcw_match_hud.hpp"

namespace shooters_edge::hud {

namespace gc = ge::classic;

namespace {

using Kind = RtcwHudItemKind;
constexpr int32_t kCharge = 82;  // the campaign's note stands under this number
constexpr size_t kKeptSide = 3, kKeptLives = 9;

template <class... W>
constexpr uint64_t weapons(W... w) {
  return ((uint64_t{1} << uint32_t(w)) | ...);
}
bool among(uint64_t set, int32_t weapon) {
  return weapon >= 0 && weapon < gc::kRtcwMpWeaponCount && (set >> uint32_t(weapon) & 1U) != 0;
}

constexpr uint64_t kNoIcon =
    weapons(gc::kRtcwMpWeaponNone, gc::kRtcwMpWeaponKnife, gc::kRtcwMpWeaponKnife2);
constexpr uint64_t kWideIcon =
    weapons(gc::kRtcwMpWeaponMp40, gc::kRtcwMpWeaponMauser, gc::kRtcwMpWeaponFg42,
            gc::kRtcwMpWeaponPanzerfaust, gc::kRtcwMpWeaponVenom, gc::kRtcwMpWeaponFlamethrower,
            gc::kRtcwMpWeaponTesla, gc::kRtcwMpWeaponSpeargun, gc::kRtcwMpWeaponThompson,
            gc::kRtcwMpWeaponGarand, gc::kRtcwMpWeaponBar, gc::kRtcwMpWeaponRocketLauncher,
            gc::kRtcwMpWeaponSniperrifle, gc::kRtcwMpWeaponSnooperscope, gc::kRtcwMpWeaponFg42scope,
            gc::kRtcwMpWeaponBar2, gc::kRtcwMpWeaponSten);
constexpr uint64_t kUncounted = kNoIcon | weapons(gc::kRtcwMpWeaponMedkit, gc::kRtcwMpWeaponPliers,
                                                  gc::kRtcwMpWeaponSmokeGrenade,
                                                  gc::kRtcwMpWeaponAmmo, gc::kRtcwMpWeaponDynamite);
// All they have is in the clip.
constexpr uint64_t kClipOnly =
    weapons(gc::kRtcwMpWeaponMedicSyringe, gc::kRtcwMpWeaponGrenadeLauncher,
            gc::kRtcwMpWeaponGrenadePineapple, gc::kRtcwMpWeaponDynamite2, gc::kRtcwMpWeaponTesla,
            gc::kRtcwMpWeaponFlamethrower);
// What the class's charge is spent on.
constexpr uint64_t kCharged =
    weapons(gc::kRtcwMpWeaponPanzerfaust, gc::kRtcwMpWeaponDynamite, gc::kRtcwMpWeaponMedkit,
            gc::kRtcwMpWeaponSmokeGrenade, gc::kRtcwMpWeaponPliers, gc::kRtcwMpWeaponAmmo);

struct Digit {
  float w = 20, h = 32;
};

std::string digits_of(int32_t n) { return std::to_string(std::clamp(n, -99, 999)); }

// `n` in brass digits from `x` on; how wide they stand is told back.
float put_digits(RtcwHudOps& out, float x, float y, float scale, int32_t n, const RtcwTint& tint) {
  constexpr std::string_view kNames[] = {"zero", "one", "two",   "three", "four",
                                         "five", "six", "seven", "eight", "nine"};
  constexpr Digit kDigit;
  float at = x;
  for (const char c : digits_of(n)) {
    const std::string_view name = c == '-' ? "minus" : kNames[size_t(c - '0')];
    put_picture(out, {at, y, kDigit.w * scale, kDigit.h * scale},
                std::string("gfx/2d/numbers/").append(name).append("_32b"), tint);
    at += kDigit.w * scale;
  }
  return at - x;
}
float wide(int32_t n, float scale) { return float(digits_of(n).size()) * Digit{}.w * scale; }

const RtcwMate* mate_of(const RtcwHudInput& in, int32_t client) {
  for (const RtcwMate& m : in.match->told->mates)
    if (m.client == client) return &m;
  return nullptr;
}

int32_t health_of(const RtcwHudInput& in) {
  const gc::RtcwPlayerState& ps = *in.player;
  if ((ps.move_flags & gc::kRtcwFlagFollow) != 0)
    if (const RtcwMate* m = mate_of(in, ps.client)) return std::max(m->health, 0);
  return std::max(ps.stats[gc::kRtcwStatHealth], 0);
}

int32_t carried(const gc::RtcwPlayerState& ps) {
  return ps.ammo[gc::rtcw_mp_weapon(ps.weapon).ammo_of];
}
int32_t in_clip(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return ps.ammo_clip[gc::rtcw_mp_weapon(weapon).clip_of];
}
// What stands before the slash: -1 for nothing.
int32_t clip_shown(const gc::RtcwPlayerState& ps) {
  if (among(kUncounted, ps.weapon)) return -1;
  return ps.weapon == gc::kRtcwMpWeaponAkimbo ? in_clip(ps, gc::kRtcwMpWeaponColt)
                                              : in_clip(ps, ps.weapon);
}
int32_t carried_shown(const gc::RtcwPlayerState& ps) {
  return among(kUncounted | kClipOnly, ps.weapon) ? -1 : carried(ps);
}

void draw_health(const RtcwHudInput& in, const RtcwHudItem& item, RtcwHudOps& out) {
  constexpr RtcwRect kHelmet{92, -2, 64, 32};
  constexpr float kLives = 144;
  constexpr RtcwRect kShield{6, -44, 36, 36};
  const gc::RtcwPlayerState& ps = *in.player;
  const RtcwTint tint = faded(item.tint, in.on.alpha);
  const float x = item.at.x, y = item.at.y;
  if (!in.over) put_digits(out, x, y, item.scale, health_of(in), tint);
  if (const int32_t lives = ps.persistant[kKeptLives]; lives >= 0) {
    put_picture(out, {x + kHelmet.x, y + kHelmet.y, kHelmet.w, kHelmet.h},
                ps.persistant[kKeptSide] == kRtcwAllies ? "AlliedHelmet" : "AxisHelmet",
                {1, 1, 1, tint.a});
    put_digits(out, x + kLives, y, item.scale, lives, tint);
  }
  const RtcwMate* own = mate_of(in, ps.client);
  if (own != nullptr && (uint32_t(own->powers) >> uint32_t(gc::kRtcwPowerInvulnerable) & 1U) != 0)
    put_picture(out, {x + kShield.x, y + kShield.y, kShield.w, kShield.h}, "sprites/shield", tint);
}

constexpr float kGap = 2;  // digits held to their right end stop this far before it

// What is carried ends at the item's left edge; the slash stands before it, the clip before that.
void draw_carried(const RtcwHudInput& in, const RtcwHudItem& item, RtcwHudOps& out) {
  const int32_t n = in.worn != nullptr ? -1 : carried_shown(*in.player);
  if (n < 0) return;
  constexpr float kSlashWide = 16, kSlashHigh = 28;
  const RtcwTint tint = faded(item.tint, in.on.alpha);
  const float x = item.at.x - wide(n, item.scale);
  put_digits(out, x - kGap, item.at.y, item.scale, n, tint);
  put_picture(out, {x - kSlashWide, item.at.y, kSlashWide, kSlashHigh}, "gfx/2d/numbers/slash",
              tint);
}
void draw_clip(const RtcwHudInput& in, const RtcwHudItem& item, RtcwHudOps& out) {
  const bool worn = in.worn != nullptr;  // its one count stands at the end, no slash after it
  const int32_t n = worn ? in.worn->rounds : clip_shown(*in.player);
  const int32_t beside = worn ? -1 : carried_shown(*in.player);
  if (n < 0) return;
  const float right = item.at.x - (beside < 0 ? 0 : wide(beside, item.scale));
  put_digits(out, right - kGap - wide(n, item.scale), item.at.y, item.scale, n,
             faded(item.tint, in.on.alpha));
}

void draw_weapon(const RtcwHudInput& in, const RtcwHudItem& item, RtcwHudOps& out) {
  const gc::RtcwPlayerState& ps = *in.player;
  if (rtcw_hud_worn_icon(in, item.at, out)) return;
  if (!in.on.icons || among(kNoIcon, ps.weapon)) return;
  const int32_t row = gc::rtcw_mp_find_weapon_item(ps.weapon);
  if (row <= 0) return;
  RtcwRect at = item.at;
  if (!among(kWideIcon, ps.weapon)) {
    at.x += at.w / 4 * float(std::clamp(item.align, 0, 2));
    at.w /= 2;
  }
  const float swell = float(std::max(ps.grenade_time_left, 0) % 1000) / 100;
  at = {at.x - swell / 2, at.y - swell / 2, at.w + swell, at.h + swell};
  put_picture(out, at, gc::rtcw_mp_items()[size_t(row)].icon, {1, 1, 1, in.on.alpha});
}

// The part of `at` a bar's frame leaves open.
RtcwRect within_frame(const RtcwRect& at, float share) {
  return {at.x, at.y + 6, at.w, at.h * share};
}

void draw_stamina(const RtcwHudInput& in, const RtcwHudItem& item, RtcwHudOps& out) {
  RtcwHudItem inner = item;
  inner.at = within_frame(item.at, 0.82F);
  rtcw_hud_item(in, inner, out);
}

void draw_charge(const RtcwHudInput& in, const RtcwHudItem& item, RtcwHudOps& out) {
  constexpr float kEdge = 2, kIdle = 0.4F;
  const gc::RtcwPlayerState& ps = *in.player;
  const auto play_as = size_t(std::clamp(ps.stats[gc::kRtcwStatPlayerClass], 0, 3));
  const int32_t whole = in.match->told->texts->charge_ms[play_as];
  const float full =
      whole > 0 ? std::clamp(float(in.time - ps.class_weapon_time) / float(whole), 0.0F, 1.0F) : 1;
  const bool idle = !among(kCharged, ps.weapon) && !in.memory->binoculars;
  const float solid = in.on.alpha * (idle ? kIdle : 1);
  const RtcwRect at = within_frame(item.at, 0.84F);
  put_fill(out, at, faded({1, 1, 1, 0.25F}, solid));
  RtcwRect bar{at.x + kEdge, at.y + kEdge, at.w - 2 * kEdge, at.h - 2 * kEdge};
  bar.y += bar.h * (1 - full);
  bar.h *= full;
  put_fill(out, bar, faded({1, full, full, 0.25F + full * 0.5F}, solid));
}

struct ItemDraw {
  int32_t number;
  void (*draw)(const RtcwHudInput&, const RtcwHudItem&, RtcwHudOps&);
  bool of_the_bar = false;  // what another game's bar shows in its place
};
constexpr std::array kItemDraws = std::to_array<ItemDraw>({
    {int32_t(Kind::kHealth), draw_health},
    {int32_t(Kind::kAmmo), draw_carried, true},
    {int32_t(Kind::kClip), draw_clip, true},
    {int32_t(Kind::kWeaponIcon), draw_weapon, true},
    {int32_t(Kind::kStamina), draw_stamina},
    {int32_t(Kind::kHeat), rtcw_hud_item},
    {int32_t(Kind::kSteadiness), rtcw_hud_item},
    {int32_t(Kind::kHint), rtcw_hud_item},
    {kCharge, draw_charge},
});

}  // namespace

void rtcw_match_item(const RtcwHudInput& in, const RtcwHudItem& item, RtcwHudOps& out) {
  if (!in.on.status) return;
  for (const ItemDraw& d : kItemDraws)
    if (d.number == item.number && !(in.over && d.of_the_bar)) d.draw(in, item, out);
}

float rtcw_match_value(const RtcwHudInput& in, int32_t number, bool share) {
  const gc::RtcwPlayerState& ps = *in.player;
  const gc::RtcwMpWeaponRow& row = gc::rtcw_mp_weapon(ps.weapon);
  const auto of = [share](int32_t have, int32_t most) {
    if (!share) return float(have);
    return most > 0 ? float(have) / float(most) : 0;
  };
  if (number == int32_t(Kind::kHealth)) return float(health_of(in));
  if (number == int32_t(Kind::kAmmo)) return of(carried(ps), row.ammo_most);
  if (number == int32_t(Kind::kClip)) return of(in_clip(ps, ps.weapon), row.clip_most);
  return rtcw_hud_value(in, number, share);
}

}  // namespace shooters_edge::hud
