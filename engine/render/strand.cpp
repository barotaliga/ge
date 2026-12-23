// The trails' looks, and where a node's gas goes.
//
// ge:summary The trails' looks as numbers (rocket, grenade, plasma, nail...) and the gas's motion
// ge:keywords render strand looks table strand_looks strand_place strand_width wander rise kick
// ge:skill render
// ge:test tests/render_strand_test.cpp
#include "render/strand.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace ge::render {

namespace {

constexpr std::array<StrandLook, 13> kLooks{{
    // A solid motor's: thick smoke, near the grey of the blast it ends in, thrown back out of a
    // short flame, torn up at once.
    {.id = "strand.rocket",
     .spacing_m = 0.4f,
     .life_s = 1.7f,
     .width_m = 0.05f,
     .spread_m = 0.25f,
     .thick = 3.6f,
     .keep = 0.1f,
     .rise_mps = 0.35f,
     .wander_m = 0.16f,
     .kick_mps = 3.0f,
     .broken = 1.0f,
     .albedo = {0.45f, 0.42f, 0.38f},
     .glow = {1.0f, 0.62f, 0.26f},
     .glow_keys = 12,
     .glow_s = 0.016f,
     .glow_m = 0.03f,
     .burns = true,
     .bubbles = 3},
    // A fuse's: a thin dark thread that curls.
    {.id = "strand.grenade",
     .spacing_m = 0.22f,
     .life_s = 1.3f,
     .width_m = 0.018f,
     .spread_m = 0.1f,
     .thick = 2.0f,
     .keep = 0.1f,
     .rise_mps = 0.4f,
     .wander_m = 0.2f,
     .broken = 0.8f,
     .albedo = {0.4f, 0.39f, 0.38f},
     .glow = {1.0f, 0.5f, 0.18f},
     .glow_keys = 3,
     .glow_s = 0.018f,
     .glow_m = 0.008f,
     .burns = true,
     .bubbles = 2},
    // Air a ball of plasma lit on its way through: no smoke, a thread that thins.
    {.id = "strand.plasma",
     .spacing_m = 0.5f,
     .life_s = 0.15f,
     .width_m = 0.034f,
     .spread_m = 0.02f,
     .thick = 0,
     .rise_mps = 0,
     .wander_m = 0.12f,
     .broken = 0.55f,
     .glow = {0.22f, 0.5f, 1.0f},
     .glow_keys = 2.4f,
     .glow_s = 0.028f,
     .glow_m = 0.024f,
     .bubbles = 1},
    {.id = "strand.bolt",
     .spacing_m = 0.5f,
     .life_s = 0.24f,
     .width_m = 0.025f,
     .spread_m = 0.02f,
     .thick = 0,
     .rise_mps = 0,
     .wander_m = 0.1f,
     .broken = 0.5f,
     .glow = {1.0f, 0.38f, 0.05f},
     .glow_keys = 3.0f,
     .glow_s = 0.04f,
     .glow_m = 0.018f,
     .bubbles = 1},
    // A nail's: a hair of vapour, there only against the dark.
    {.id = "strand.nail",
     .spacing_m = 0.9f,
     .life_s = 0.16f,
     .width_m = 0.0025f,
     .spread_m = 0.008f,
     .thick = 0.12f,
     .keep = 0,
     .rise_mps = 0,
     .wander_m = 0.05f,
     .broken = 0.4f,
     .albedo = {0.8f, 0.82f, 0.85f},
     .glow = {1.0f, 0.55f, 0.2f},
     .glow_keys = 0.7f,
     .glow_s = 0.02f,
     .glow_m = 0.006f,
     .burns = true,
     .bubbles = 1},
    // A pellet's or a bullet's way: laid whole in one go.
    {.id = "strand.pellet",
     .spacing_m = 2.5f,
     .life_s = 0.22f,
     .width_m = 0.006f,
     .spread_m = 0.025f,
     .thick = 0.16f,
     .keep = 0,
     .rise_mps = 0,
     .wander_m = 0.06f,
     .broken = 0.6f,
     .albedo = {0.8f, 0.8f, 0.8f},
     .bubbles = 3},
    // The column a slug at several km/s leaves: white hot, then a cold thread unravelling.
    {.id = "strand.rail",
     .spacing_m = 1.2f,
     .life_s = 1.5f,
     .width_m = 0.02f,
     .spread_m = 0.055f,
     .thick = 1.5f,
     .keep = 0.05f,
     .rise_mps = 0.12f,
     .wander_m = 0.13f,
     .broken = 0.85f,
     .albedo = {0.72f, 0.76f, 0.82f},
     .glow = {0.35f, 0.6f, 1.0f},
     .glow_keys = 9,
     .glow_s = 0.09f,
     .glow_m = 0.01f,
     .coil_m = 0.1f,
     .coil_turn_m = 0.45f,
     .bubbles = 5},
    // Lava or a burning lump thrown: soot over a red thread.
    {.id = "strand.ember",
     .spacing_m = 0.35f,
     .life_s = 1.4f,
     .width_m = 0.05f,
     .spread_m = 0.2f,
     .thick = 2.6f,
     .keep = 0.1f,
     .rise_mps = 0.6f,
     .wander_m = 0.2f,
     .broken = 1.0f,
     .albedo = {0.16f, 0.14f, 0.13f},
     .glow = {1.0f, 0.42f, 0.1f},
     .glow_keys = 4,
     .glow_s = 0.05f,
     .glow_m = 0.03f,
     .burns = true,
     .bubbles = 3},
    // What a hot barrel breathes once the firing stops: a haze that opens as it climbs, gone from
    // a gun on the move.
    {.id = "strand.wisp",
     .life_s = 0.8f,
     .width_m = 0.007f,
     .spread_m = 0.065f,
     .thick = 0.4f,
     .keep = 0,
     .rise_mps = 0.45f,
     .wander_m = 0.09f,
     .broken = 1.0f,
     .albedo = {0.75f, 0.76f, 0.8f},
     .bubbles = 1,
     .every_s = 0.045f,
     .stir_mps = 0.35f},
    // Spat acid's: a sour mist it leaves, lit from within at its root.
    {.id = "strand.venom",
     .spacing_m = 0.3f,
     .life_s = 0.7f,
     .width_m = 0.03f,
     .spread_m = 0.11f,
     .thick = 0.3f,
     .keep = 0.05f,
     .rise_mps = 0.1f,
     .wander_m = 0.12f,
     .broken = 0.9f,
     .albedo = {0.5f, 0.62f, 0.26f},
     .glow = {0.3f, 0.85f, 0.05f},
     .glow_keys = 0.6f,
     .glow_s = 0.035f,
     .glow_m = 0.02f,
     .bubbles = 3},
    // A dark pod's: smoke that drinks the light, a violet thread burning in it.
    {.id = "strand.void",
     .spacing_m = 0.3f,
     .life_s = 1.1f,
     .width_m = 0.05f,
     .spread_m = 0.13f,
     .thick = 3.0f,
     .keep = 0.1f,
     .rise_mps = 0.05f,
     .wander_m = 0.22f,
     .broken = 1.0f,
     .albedo = {0.09f, 0.045f, 0.12f},
     .glow = {0.6f, 0.14f, 1.0f},
     .glow_keys = 3.2f,
     .glow_s = 0.16f,
     .glow_m = 0.02f,
     .bubbles = 2},
    // A bolt of thrown fire's: flame torn off it, hardly any smoke.
    {.id = "strand.fire",
     .spacing_m = 0.3f,
     .life_s = 0.55f,
     .width_m = 0.045f,
     .spread_m = 0.1f,
     .thick = 0.5f,
     .keep = 0.05f,
     .rise_mps = 0.6f,
     .wander_m = 0.16f,
     .broken = 1.0f,
     .albedo = {0.3f, 0.27f, 0.25f},
     .glow = {1.0f, 0.34f, 0.02f},
     .glow_keys = 1.5f,
     .glow_s = 0.06f,
     .glow_m = 0.035f,
     .burns = true,
     .bubbles = 2},
    // A burning fuse's: sparks spat from its end, and a hair of pale smoke that climbs from it
    // whether what it burns on flies or lies.
    {.id = "strand.fuse",
     .spacing_m = 0.16f,
     .life_s = 0.95f,
     .width_m = 0.005f,
     .spread_m = 0.04f,
     .thick = 0.7f,
     .keep = 0.05f,
     .rise_mps = 0.42f,
     .wander_m = 0.11f,
     .broken = 0.8f,
     .albedo = {0.62f, 0.61f, 0.6f},
     .glow = {1.0f, 0.62f, 0.22f},
     .glow_keys = 5,
     .glow_s = 0.022f,
     .glow_m = 0.006f,
     .burns = true,
     .bubbles = 3,
     .fizz = 12,
     .rest_s = 0.12f},
}};

constexpr float kStop = 0.09f;  // s: what the air takes to stop a thrown gas
constexpr float kLift = 0.3f;   // s: what hot gas takes to come to its rise

}  // namespace

std::span<const StrandLook> strand_looks() { return kLooks; }

const StrandLook* strand_look(std::string_view id) {
  for (const StrandLook& l : kLooks) {
    if (l.id == id) return &l;
  }
  return nullptr;
}

float strand_stirred(const StrandLook& look, const float drift[3]) {
  if (look.stir_mps <= 0) return 1;
  const float v2 = drift[0] * drift[0] + drift[1] * drift[1] + drift[2] * drift[2];
  const float held = 1 / (1 + v2 / (look.stir_mps * look.stir_mps));
  return held * held;
}

float strand_width(const StrandLook& look, float age) {
  return std::sqrt(look.width_m * look.width_m +
                   look.spread_m * look.spread_m * std::max(age, 0.0f));
}

void strand_place(const StrandLook& look, const GpuStrandNode& n, float age, float out[3]) {
  const float thrown = kStop * (1 - std::exp(-age / kStop));
  const float lift = look.rise_mps * (age - kLift * (1 - std::exp(-age / kLift)));
  // The eddies: two waves along the strand, turning slowly, wider as it ages.
  const float s = static_cast<float>(n.seed & 1023u) * 0.37f;
  const float a = n.along * 2.1f, b = n.along * 5.3f;
  const float w = look.wander_m * std::pow(age, 1.2f);
  const float eddy[3] = {
      std::sin(a + s + age * 1.1f) + 0.5f * std::sin(b + s * 1.7f - age * 2.3f),
      0.6f * std::sin(a * 1.3f + s * 2.3f) + 0.4f * std::sin(b * 0.8f + s),
      std::cos(a * 0.9f + s * 1.3f - age) + 0.5f * std::cos(b * 1.1f + s * 0.6f)};
  for (int k = 0; k < 3; ++k) out[k] = n.at[k] + n.drift[k] * thrown + w * eddy[k];
  out[1] += lift;
}

}  // namespace ge::render
