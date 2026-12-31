// Copyright (C) 1997-2001 Id Software, Inc. (GPL-2.0-or-later): the shells' tints.
// Changed for gameengine2: kept as data in this engine's own tables; every routine is ours.
//
// Quake II's effect and render bits read into what the picture draws (q2_look.hpp).
//
// ge:summary Quake II's look bits: see-through, spin, the glow pulse, the shells, the trails
// ge:keywords q2 render-fx shell glow pulse translucent rotate
// ge:skill classic render shooter
// ge:test tests/shooters_edge_q2_look_test.cpp
#include "shooters_edge/games/q2/defs/q2_look.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"
#include "shooters_edge/classic/power_looks.hpp"

namespace ge::classic {

namespace {

// A shell bit's tint: the channels it writes (1 red, 2 green, 4 blue) and their values.
struct ShellTint {
  uint32_t bit;
  uint8_t writes;
  float rgb[3];
};

// THE SHELLS' TINTS as the game draws them, mixed from black down the rows, a later row writing
// over an earlier one's channels: so red, green and blue together are white, double damage alone
// is gold and with blue cyan, and green lifts half damage's green channel to full.
constexpr ShellTint kShellTints[] = {
    {kRfShellLiteGreen, 7, {0.56f, 0.93f, 0.56f}},
    {kRfShellHalf, 7, {0.56f, 0.59f, 0.45f}},
    {kRfShellDouble, 3, {0.9f, 0.7f, 0}},
    {kRfShellRed, 1, {1, 0, 0}},
    {kRfShellGreen, 2, {0, 1, 0}},
    {kRfShellBlue, 4, {0, 0, 1}},
};

void shell_colour(uint32_t rf, float rgb[3]) {
  for (int c = 0; c < 3; c++) {
    rgb[c] = 0;
    for (const ShellTint& tint : kShellTints)
      if ((rf & tint.bit) != 0 && (tint.writes >> c & 1) != 0) rgb[c] = tint.rgb[c];
  }
}

}  // namespace

uint32_t q2_bolt_tint(uint32_t effects) {
  if ((effects & (kSqBlaster | kSqHyperblaster)) != 0)
    return (effects & kSqTracker) != 0 ? 0x30ff40 : 0;
  switch (q2_look(effects, 0).missile) {
    case Q2Look::Missile::blue:
      return 0x3068ff;
    case Q2Look::Missile::plasma:
      return 0xff6040;
    default:
      return 0;
  }
}

int q2_texture_frame(uint32_t effects, int frame, double t) {
  const auto ms = static_cast<int64_t>(t * 1000);
  const int half = static_cast<int>(ms * 2 / 1000);
  if ((effects & 0x400u) != 0) return half & 1;
  if ((effects & 0x800u) != 0) return 2 + (half & 1);
  if ((effects & 0x1000u) != 0) return half;
  if ((effects & 0x2000u) != 0) return static_cast<int>(ms / 100);
  return frame;
}

double q2_bob_units(double t) { return 5 * core::libm::sin(t * 1000 / 400); }

uint32_t q2_worn(uint32_t effects) {
  uint32_t worn = 0;
  if ((effects & kSqQuad) != 0) worn |= kWornDamage;
  if ((effects & kSqDoubleDamage) != 0) worn |= kWornDouble;
  if ((effects & kSqInvulnerable) != 0) worn |= kWornWard;
  if ((effects & (kSqHalfDamage | kSqPowerScreen)) != 0) worn |= kWornGuard;
  return worn;
}

Q2Look q2_look(uint32_t effects, uint32_t render_fx) {
  Q2Look look;
  look.bleeds = (effects & kSqGib) != 0;
  // A green gib's trail, when no branch before it (the missiles, the gib, the flies, the trap,
  // the flags, the tag, the tracker's) takes the entity.
  constexpr uint32_t kBefore = kSqRocket | kSqBlaster | kSqHyperblaster | kSqGib | kSqGrenade |
                               kSqFlies | kSqBfg | kSqTrap | kSqFlag1 | kSqFlag2 | kSqTagTrail |
                               kSqTrackerTrail | kSqTracker;
  if ((effects & kSqGreenGib) != 0 && (effects & kBefore) == 0)
    look.bleeds = look.green_blood = true;
  look.flies = (effects & kSqFlies) != 0;
  look.power_screen = (effects & kSqPowerScreen) != 0;
  // The powers the client turns into shells.
  uint32_t rf = render_fx;
  if ((effects & kSqQuad) != 0) rf |= kRfShellBlue;
  if ((effects & kSqInvulnerable) != 0) rf |= kRfShellRed;
  if ((effects & kSqDoubleDamage) != 0) rf |= kRfShellDouble;
  if ((effects & kSqHalfDamage) != 0) rf |= kRfShellHalf;
  const uint32_t shells = kRfShellRed | kRfShellGreen | kRfShellBlue | kRfShellDouble |
                          kRfShellHalf | kRfShellLiteGreen;
  const bool powered =
      (effects & (kSqQuad | kSqInvulnerable | kSqDoubleDamage | kSqHalfDamage)) != 0;
  look.turns = (effects & kSqRotate) != 0;
  look.bobs = (effects & kSqBob) != 0;
  look.full_bright = (render_fx & kRfFullBright) != 0;
  look.min_light = (render_fx & kRfMinLight) != 0;
  look.no_shadow = (render_fx & kRfNoShadow) != 0;
  look.disguise = (render_fx & kRfUseDisguise) != 0;
  look.spinning = !look.turns && (effects & kSqSpinningLights) != 0;
  if (((effects & kSqColourShell) != 0 || powered) && (rf & shells) != 0) {
    look.shell = true;
    shell_colour(rf, look.shell_rgb);
    look.pulse = (rf & kRfGlow) != 0;  // on the shell's colour; the plain copy keeps none
    return look;                       // the copy under it drawn plain
  }
  if ((rf & kRfBeam) != 0)
    look.alpha = 0.3f;
  else if (rf == kRfTranslucent)
    look.alpha = 0.7f;
  if ((effects & kSqBfg) != 0) look.alpha = 0.3f;
  if ((effects & kSqPlasma) != 0) look.alpha = 0.6f;
  if ((effects & kSqSphereTrans) != 0) look.alpha = (effects & kSqTrackerTrail) != 0 ? 0.6f : 0.3f;
  look.pulse = (rf & kRfGlow) != 0;
  // Its trail, the first of these it carries.
  if ((effects & kSqRocket) != 0)
    look.missile = Q2Look::Missile::rocket;
  else if ((effects & (kSqBlaster | kSqHyperblaster)) != 0)
    look.missile = Q2Look::Missile::bolt;
  else if ((effects & kSqGrenade) != 0)
    look.missile = Q2Look::Missile::grenade;
  else if ((effects & kSqBfg) != 0)
    look.missile = Q2Look::Missile::bfg;
  else if ((effects & (kSqGib | kSqFlies)) != 0) {
    // their own branches: no trail of these
  } else if ((effects & kSqTrap) != 0)
    look.missile = Q2Look::Missile::trap;
  else if ((effects & kSqFlag1) != 0)
    look.missile = Q2Look::Missile::flag1;
  else if ((effects & kSqFlag2) != 0)
    look.missile = Q2Look::Missile::flag2;
  else if ((effects & kSqTagTrail) != 0)
    look.missile = Q2Look::Missile::tag;
  else if ((effects & kSqTrackerTrail) != 0)
    look.missile = (effects & kSqTracker) != 0 ? Q2Look::Missile::tracker_dark
                                               : Q2Look::Missile::tracker_shell;
  else if ((effects & kSqTracker) != 0)
    look.missile = Q2Look::Missile::tracker;
  else if ((effects & kSqGreenGib) == 0) {
    if ((effects & kSqIonRipper) != 0)
      look.missile = Q2Look::Missile::ion;
    else if ((effects & kSqBlueHyperblaster) != 0)
      look.missile = Q2Look::Missile::blue;
    else if ((effects & kSqPlasma) != 0)
      look.missile = Q2Look::Missile::plasma;
  }
  return look;
}

bool q2_infra_red(int rdflags, uint32_t render_fx, bool shell, bool full_bright) {
  return (rdflags & kQ2RdIrGoggles) != 0 && (render_fx & kRfIrVisible) != 0 && !shell &&
         !full_bright;
}

std::string q2_picture_path(std::string_view name) {
  if (!name.empty() && (name[0] == '/' || name[0] == '\\')) return std::string(name.substr(1));
  return "pics/" + std::string(name) + ".pcx";
}

std::string q2_custom_skin(uint32_t render_fx, int skin, std::span<const std::string> images) {
  if ((render_fx & kRfCustomSkin) == 0 || skin <= 0 || size_t(skin) >= images.size() ||
      images[size_t(skin)].empty())
    return {};
  return q2_picture_path(images[size_t(skin)]);
}

std::string q2_plain_look(std::string_view look) {
  const auto plain = [](std::string_view s) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) {
      return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
             c == '_' || c == '-';
    });
  };
  const std::string_view kUsual = "male/grunt";
  const size_t slash = look.find_first_of("/\\");
  if (slash == std::string_view::npos) return std::string(kUsual);
  const std::string_view skin = look.substr(slash + 1);
  const std::string_view figure = slash == 0 ? std::string_view("male") : look.substr(0, slash);
  if (!plain(skin)) return std::string(figure == "female" ? "female/athena" : kUsual);
  if (!plain(figure)) return std::string(kUsual);
  return std::string(figure) + "/" + std::string(skin);
}

std::string q2_disguised(std::string_view look) {
  const size_t cut = look.find('/');
  std::string folder(cut == std::string_view::npos || cut == 0 ? std::string_view("male")
                                                               : look.substr(0, cut));
  return folder + "/disguise";
}

}  // namespace ge::classic
