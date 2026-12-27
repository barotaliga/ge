// The powers' colours and the models they lie as.
//
// ge:summary The table of every classic game's power items and the colours of each power
// ge:keywords powerup item_power worn_power kRows tint colours r_powerups
// ge:skill classic shooter
// ge:test tests/shooters_edge_power_looks_test.cpp
#include "shooters_edge/classic/power_looks.hpp"

#include <algorithm>
#include <bit>
#include <iterator>

namespace ge::classic {
namespace {

using ge::shooter::PowerKind;
using ge::shooter::PowerTint;

// Each power keeps the colour its players know it by; what is new is what it does.
constexpr PowerTint kDamage{PowerKind::strength, {0.10f, 0.24f, 1.0f}, {0.62f, 0.86f, 1.0f}};
constexpr PowerTint kAnger{PowerKind::strength, {1.0f, 0.10f, 0.05f}, {1.0f, 0.72f, 0.42f}};
constexpr PowerTint kDouble{PowerKind::strength, {0.42f, 0.12f, 1.0f}, {0.92f, 0.76f, 1.0f}};
constexpr PowerTint kFireDamage{PowerKind::strength, {1.0f, 0.34f, 0.04f}, {1.0f, 0.86f, 0.5f}};
constexpr PowerTint kPact{PowerKind::pact, {1.0f, 0.055f, 0.01f}, {1.0f, 0.42f, 0.08f}};
constexpr PowerTint kWard{PowerKind::ward, {1.0f, 0.16f, 0.06f}, {1.0f, 0.80f, 0.48f}};
constexpr PowerTint kSuit{PowerKind::ward, {1.0f, 0.50f, 0.06f}, {1.0f, 0.88f, 0.60f}};
constexpr PowerTint kVeil{PowerKind::veil, {0.46f, 0.62f, 1.0f}, {0.90f, 0.96f, 1.0f}};
constexpr PowerTint kHaste{PowerKind::haste, {1.0f, 0.13f, 0.01f}, {1.0f, 0.62f, 0.20f}};
constexpr PowerTint kFeed{PowerKind::haste, {1.0f, 0.30f, 0.06f}, {1.0f, 0.82f, 0.50f}};
constexpr PowerTint kScout{PowerKind::haste, {0.18f, 1.0f, 0.34f}, {0.82f, 1.0f, 0.86f}};
constexpr PowerTint kStamina{PowerKind::haste, {1.0f, 0.22f, 0.015f}, {1.0f, 0.66f, 0.22f}};
constexpr PowerTint kMend{PowerKind::mend, {1.0f, 0.035f, 0.045f}, {1.0f, 0.55f, 0.36f}};
constexpr PowerTint kHeal{PowerKind::mend, {0.18f, 1.0f, 0.36f}, {0.86f, 1.0f, 0.80f}};
constexpr PowerTint kFlight{PowerKind::flight, {0.56f, 0.36f, 1.0f}, {0.92f, 0.90f, 1.0f}};
constexpr PowerTint kBreath{PowerKind::film, {0.16f, 0.80f, 1.0f}, {0.86f, 0.98f, 1.0f}};
constexpr PowerTint kWade{PowerKind::film, {0.34f, 1.0f, 0.22f}, {0.92f, 1.0f, 0.78f}};
constexpr PowerTint kGuard{PowerKind::guard, {0.02f, 0.80f, 0.26f}, {0.70f, 1.0f, 0.82f}};
constexpr PowerTint kThorns{PowerKind::guard, {1.0f, 0.22f, 0.34f}, {1.0f, 0.84f, 0.80f}};
constexpr PowerTint kHush{PowerKind::veil, {0.30f, 0.86f, 0.80f}, {0.86f, 1.0f, 0.98f}};
constexpr PowerTint kSight{PowerKind::film, {1.0f, 0.12f, 0.10f}, {1.0f, 0.82f, 0.62f}};

struct Row {
  std::string_view model;
  const PowerTint* power;
};
constexpr Row kRows[] = {
    // Quake, and its mission packs.
    {"progs/quaddama.mdl", &kDamage},
    {"progs/invulner.mdl", &kPact},
    {"progs/invisibl.mdl", &kVeil},
    {"progs/suit.mdl", &kWade},
    {"progs/empathy.mdl", &kThorns},
    {"progs/wetsuit.mdl", &kBreath},
    {"progs/shield.mdl", &kGuard},
    {"progs/beltup.mdl", &kFlight},
    // Quake II, its mission packs and its capture game's techs.
    {"models/items/quaddama/tris.md2", &kDamage},
    {"models/items/invulner/tris.md2", &kWard},
    {"models/items/enviro/tris.md2", &kWade},
    {"models/items/breather/tris.md2", &kBreath},
    {"models/items/silencer/tris.md2", &kHush},
    {"models/items/adrenal/tris.md2", &kMend},
    {"models/items/armor/screen/tris.md2", &kGuard},
    {"models/items/armor/shield/tris.md2", &kGuard},
    {"models/items/quadfire/tris.md2", &kFeed},
    {"models/items/ddamage/tris.md2", &kDouble},
    {"models/items/goggles/tris.md2", &kSight},
    {"models/ctf/resistance/tris.md2", &kGuard},
    {"models/ctf/strength/tris.md2", &kDouble},
    {"models/ctf/haste/tris.md2", &kHaste},
    {"models/ctf/regeneration/tris.md2", &kHeal},
    // Quake III Arena and Team Arena.
    {"models/powerups/instant/quad.md3", &kDamage},
    {"models/powerups/instant/enviro.md3", &kSuit},
    {"models/powerups/instant/haste.md3", &kHaste},
    {"models/powerups/instant/invis.md3", &kVeil},
    {"models/powerups/instant/regen.md3", &kMend},
    {"models/powerups/instant/flight.md3", &kFlight},
    {"models/powerups/scout.md3", &kScout},
    {"models/powerups/guard.md3", &kGuard},
    {"models/powerups/doubler.md3", &kDouble},
    {"models/powerups/ammo.md3", &kFeed},
    {"models/powerups/kamikazi.md3", &kFireDamage},
    // Return to Castle Wolfenstein: its drinks.
    {"models/powerups/instant/stamina_stein.md3", &kStamina},
    {"models/powerups/instant/stamina_brandy1.md3", &kStamina},
    {"models/powerups/instant/stamina_brandy2.md3", &kStamina},
    {"models/powerups/holdable/stamina.md3", &kStamina},
};

}  // namespace

const PowerTint& worn_power(uint32_t which) {
  static constexpr const PowerTint* kWorn[kWornPowers] = {
      &kDamage, &kDouble, &kWard,  &kSuit, &kHaste, &kMend, &kFlight,
      &kVeil,   &kGuard,  &kScout, &kFeed, &kAnger, &kPact, &kStamina};
  return *kWorn[std::min(std::countr_zero(which), kWornPowers - 1)];
}

const PowerTint* item_power(std::string_view model) {
  const Row* row = std::ranges::find(kRows, model, &Row::model);
  return row == std::end(kRows) ? nullptr : row->power;
}

uint32_t q1_worn(uint32_t effects) {
  constexpr uint32_t kQuad = 64u, kPentagram = 128u;
  return ((effects & kQuad) != 0 ? uint32_t(kWornDamage) : 0u) |
         ((effects & kPentagram) != 0 ? uint32_t(kWornPact) : 0u);
}

}  // namespace ge::classic
