// Copyright (C) 1997-2001 Id Software, Inc. (GPL-2.0-or-later): the shells' tints.
// Changed for gameengine2: kept as data in this engine's own tables; every routine is ours.
//
// Quake II's effect and render bits read into what the picture draws (q2_look.hpp).
//
// ge:summary Quake II's look bits: see-through, spin, the glow pulse, the shells, the trails
// ge:keywords q2 render-fx shell glow pulse translucent rotate
// ge:skill classic render shooter
// ge:test tests/shooters_edge_q2_look_test.cpp
#include "shooters_edge/q2/defs/q2_look.hpp"

#include <algorithm>
#include <cmath>

#include "core/libm/libm.hpp"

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

void q2_pulse(float rgb[3], double t) {
  const float gain = static_cast<float>(0.1 * core::libm::sin(7 * t));
  for (int c = 0; c < 3; c++) rgb[c] = std::max(rgb[c] * 0.8f, rgb[c] + gain);
}

PowerLook power_look(const PowerIn& in, bool power_shells, bool item_pulse) {
  PowerLook out;
  if (in.q2) {
    out.shell = in.shell && power_shells;
    out.pulse = in.pulse && (in.shell ? out.shell : item_pulse);  // a shell pulses its colour
    for (int c = 0; c < 3; c++) out.shell_rgb[c] = in.shell_rgb[c];
    return out;
  }
  const bool blue = (in.effects & kFirstQuad) != 0, red = (in.effects & kFirstPentagram) != 0;
  if (power_shells && in.player && (blue || red)) {  // a power's pickup glows, never wears one
    out.shell = true;
    out.shell_rgb[0] = red ? 1.0f : 0.0f;
    out.shell_rgb[2] = blue ? 1.0f : 0.0f;
  }
  out.pulse = item_pulse && !out.shell && !in.player && (in.model_flags & kFirstRotates) != 0;
  return out;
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

std::string q2_disguised(std::string_view look) {
  const size_t cut = look.find('/');
  std::string folder(cut == std::string_view::npos || cut == 0 ? std::string_view("male")
                                                               : look.substr(0, cut));
  return folder + "/disguise";
}

}  // namespace ge::classic
