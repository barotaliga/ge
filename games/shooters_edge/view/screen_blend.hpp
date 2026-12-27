// THE SCREEN'S BLEND: what lies over the whole view, as one colour and its share. Numbers only, so
// a lab without the GPU tints its picture as the game does (app/look.hpp applies it on the GPU).
//
// ge:summary The colour the picture is mixed toward: the medium round the eye, the hurt's flash, an
// ge:summary item taken, the powers held; no GPU
// ge:keywords screen-blend screen_blend tint damage-flash bonus-flash powerup-tint take_powers
// ge:keywords fade_hurt take_hurt take_classic_hurt fade_bonus blend-shares underwater-tint
// ge:skill render shooter
// ge:test tests/shooters_edge_effects_test.cpp
#pragma once

#include <cstdint>

namespace shooters_edge::effects {

// What surrounds the eye, how hurt the player is now, the powers held.
enum class Medium : uint8_t { air, water, slime, lava };
// THE CLASSIC TINTS (a single-player program's, as the original's client shows them): one
// powerup at a time, the first held of quad, suit, ring, pentagram.
enum class Powerup : uint8_t { none, quad, suit, ring, pent };
struct Screen {
  double hurt = 0;    // the hurt's flash now: a hit's damage, falling by kHurtFade a second
  double armour = 0;  // the same for what the armour took of it: a duller amber under the red
  double bonus = 0;   // an item taken: the gold flash's strength now, kBonusFlash falling to 0
  Medium medium = Medium::air;
  bool power = false, shield = false, suit = false, stealth = false;
  // The classic tints in place of the layers above: `hurt` is the damage tint's strength (of
  // 255) in `hurt_rgb` (0..255), `bonus` the pickup flash as above, `powerup` the one power's
  // tint. Combined contents, damage, bonus, powerup, each over the last.
  bool classic = false;
  Powerup powerup = Powerup::none;
  double hurt_rgb[3] = {255, 0, 0};
  // The tint over the view in open air (`v_cshift`, a mod's own): its colour (0..255) and its
  // strength (of 255); 0 none, the default.
  double air = 0;
  double air_rgb[3] = {130, 80, 50};
};
// THE POWERS HELD, from the player's item bits (the items stat the server sends: ring, pentagram,
// suit, quad), never from the glow bits on his own figure, which a server may set for other
// reasons (a match's prewar): the classic tint (`powerup`, the first held of quad, suit, ring,
// pentagram) and ours (`power`, `shield`, `suit`, `stealth`).
inline constexpr int kItemRing = 524288, kItemPent = 1048576, kItemSuit = 2097152,
                     kItemQuad = 4194304;
void take_powers(Screen& s, int items);
// The classic damage tint: a blow of `armour` and `blood` points adds 3 x its count (half of
// each, at least kHurtCountMin) to `strength`, kept at most kClassicHurtMost, and takes the
// blow's colour into `rgb`: (200, 100, 100) when the armour took more than the blood, (220, 50,
// 50) when it took some, else (255, 0, 0). The strength falls by kHurtFade a second.
inline constexpr double kHurtCountMin = 10, kClassicHurtMost = 150;
void take_classic_hurt(double& strength, double rgb[3], double armour, double blood);
inline constexpr double kHurtFade = 150;  // damage a second the flash fades by
// An item taken flashes the view gold: this strong at once (of 255, the share it lays over the
// picture), falling by kBonusFade a second, so it is gone in half a second.
inline constexpr double kBonusFlash = 50;
inline constexpr double kBonusFade = 100;
// The pickup flash after `dt` s more, and lit again by `taken` items since the last frame.
double fade_bonus(double bonus, double dt, int64_t taken);
// The hurt's flash after `dt` s more (the next frame's `hurt`), and a hit of `damage` on it.
double fade_hurt(double hurt, double dt);
double take_hurt(double hurt, double damage);
// How much of each layer the player lets through (the v_ cvars, app/look.hpp): the medium round
// the eye, the hurt's flash and the armour's, and each power's tint; 0..1 each, 1 the full.
struct BlendShares {
  double content = 1, damage = 1, quad = 1, pent = 1, suit = 1, ring = 1, bonus = 1;
};
// The one colour (sRGB-encoded) and share the post pass mixes the picture toward, each layer at
// its share of `k`.
void screen_blend(const Screen& s, double rgba[4], const BlendShares& k = {});

}  // namespace shooters_edge::effects
